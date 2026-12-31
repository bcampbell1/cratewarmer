#include "dsp/modules/pitch/PitchTuneModule.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cratewarmer::dsp
{
namespace
{
int nextPow2(int v) noexcept
{
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}

inline double wrapPhasePi(double x) noexcept
{
    constexpr double kPi = std::numbers::pi;
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    x = std::fmod(x + kPi, kTwoPi);
    if (x < 0.0)
        x += kTwoPi;
    return x - kPi;
}

constexpr std::array<double, 12> kMajorProfile{
    6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88
};
constexpr std::array<double, 12> kMinorProfile{
    6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17
};
} // namespace

template <size_t N>
void PitchTuneModule::fftInPlace(std::array<std::complex<double>, N>& data, bool inverse) noexcept
{
    constexpr int n = static_cast<int>(N);
    int j = 0;
    for (int i = 1; i < n; ++i)
    {
        int bit = n >> 1;
        while (j & bit)
        {
            j ^= bit;
            bit >>= 1;
        }
        j ^= bit;
        if (i < j)
            std::swap(data[static_cast<size_t>(i)], data[static_cast<size_t>(j)]);
    }

    const double sign = inverse ? 1.0 : -1.0;
    for (int len = 2; len <= n; len <<= 1)
    {
        const double ang = sign * 2.0 * std::numbers::pi / static_cast<double>(len);
        const std::complex<double> wLen(std::cos(ang), std::sin(ang));
        const int half = len >> 1;
        for (int i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0, 0.0);
            for (int k = 0; k < half; ++k)
            {
                const auto u = data[static_cast<size_t>(i + k)];
                const auto v = data[static_cast<size_t>(i + k + half)] * w;
                data[static_cast<size_t>(i + k)] = u + v;
                data[static_cast<size_t>(i + k + half)] = u - v;
                w *= wLen;
            }
        }
    }

    if (inverse)
    {
        const double invN = 1.0 / static_cast<double>(N);
        for (auto& c : data)
            c *= invN;
    }
}

void PitchTuneModule::prepare(double sampleRate)
{
    sampleRate_ = std::max(8000.0, sampleRate);

    // ~48 ms WSOLA grain window -> ~24 ms nominal latency (even integer, deep bass splice immunity)
    grainWindowLen_ = std::max(512, (static_cast<int>(std::lround(sampleRate_ * 0.048)) / 2) * 2);
    wsolaSearchRad_ = std::clamp(static_cast<int>(std::lround(sampleRate_ * 0.0040)), 48, 360);
    const int maxTuneSearch = std::clamp(static_cast<int>(std::lround(sampleRate_ / 62.0)), 256, 1024);
    const int bufSize = nextPow2(grainWindowLen_ * 2 + maxTuneSearch * 3 + 256);
    grainMask_ = bufSize - 1;

    for (size_t ch = 0; ch < static_cast<size_t>(kMaxChannels); ++ch)
    {
        grainBuf_[ch].assign(static_cast<size_t>(bufSize), 0.0f);
        formantLowBell_[ch].prepare(sampleRate_);
        formantHighBell_[ch].prepare(sampleRate_);
    }
    grainMonoBuf_.assign(static_cast<size_t>(bufSize), 0.0f);

    // sqrt(Hann) analysis/synthesis window satisfies exact COLA at 75% overlap (sum w^2 = 1.5)
    for (int i = 0; i < kFftSize; ++i)
    {
        const double h = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(kFftSize)));
        hannWin_[static_cast<size_t>(i)] = std::sqrt(std::max(0.0, h));
    }
    for (int i = 0; i < kChromaFftSize; ++i)
    {
        chromaWin_[static_cast<size_t>(i)] =
            0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(kChromaFftSize)));
    }

    activeSmooth_.prepare(sampleRate_, 0.014);
    modeFadeSmooth_.prepare(sampleRate_, 0.008);
    grainWetSmooth_.prepare(sampleRate_, 0.028);
    semiSmooth_.prepare(sampleRate_, 0.025);
    centsSmooth_.prepare(sampleRate_, 0.025);
    formantSmooth_.prepare(sampleRate_, 0.028);

    reset();
}

void PitchTuneModule::reset() noexcept
{
    for (size_t ch = 0; ch < static_cast<size_t>(kMaxChannels); ++ch)
    {
        std::fill(grainBuf_[ch].begin(), grainBuf_[ch].end(), 0.0f);
        formantLowBell_[ch].reset();
        formantHighBell_[ch].reset();
        stftInRing_[ch].fill(0.0f);
        stftOutRing_[ch].fill(0.0f);
        lastAnaPhase_[ch].fill(0.0);
        sumSynPhase_[ch].fill(0.0);
    }
    std::fill(grainMonoBuf_.begin(), grainMonoBuf_.end(), 0.0f);

    grainWritePos_ = 0;
    grainPhase_ = 0.0;
    wsolaOffsetA_ = 0.0;
    wsolaOffsetB_ = 0.0;
    formantFilterCounter_ = 0;

    stftInWrite_ = 0;
    stftOutRead_ = 0;
    stftOutWrite_ = kFftSize;
    stftHopCounter_ = 0;

    yinRing_.fill(0.0f);
    yinDiff_.fill(0.0);
    yinWrite_ = 0;
    yinHopCounter_ = 0;
    yinLpState_ = 0.0;
    yinHpState_ = 0.0;
    yinMidiHist_.fill(0.0);
    yinHistCount_ = 0;
    lastSnappedMidi_ = -1;
    unvoicedFrames_ = 0;
    detectedF0Hz_ = 0.0;
    targetTuneShiftSt_ = 0.0;
    currentTuneShiftSt_ = 0.0;
    grainWetSmooth_.setCurrentAndTargetValue(1.0f);

    chromaRing_.fill(0.0f);
    chromaWrite_ = 0;
    chromaDecimCounter_ = 0;
    chromaLpState_ = 0.0;
    chromaSmooth_.fill(0.0);
    chromaHopCounter_ = 0;

    detectedKey_.store(-1, std::memory_order_relaxed);
    detectedMinor_.store(true, std::memory_order_relaxed);
    tuneInMidi_.store(-1, std::memory_order_relaxed);
    tuneOutMidi_.store(-1, std::memory_order_relaxed);
    tuneCentsErr_.store(0.0f, std::memory_order_relaxed);

    activeMode_ = params_.mode;
    pendingMode_ = params_.mode;
    modeTransitionActive_ = false;

    activeSmooth_.setCurrentAndTargetValue(params_.enabled ? 1.0f : 0.0f);
    modeFadeSmooth_.setCurrentAndTargetValue(1.0f);
    semiSmooth_.setCurrentAndTargetValue(clampValue(params_.semitones, -12.0f, 12.0f));
    centsSmooth_.setCurrentAndTargetValue(clampValue(params_.cents, -50.0f, 50.0f));
    formantSmooth_.setCurrentAndTargetValue(clampValue(params_.formant, -12.0f, 12.0f));
}

void PitchTuneModule::setParams(const PitchTuneParams& params) noexcept
{
    const bool wasEnabled = params_.enabled;
    params_ = params;

    activeSmooth_.setTargetValue(params_.enabled ? 1.0f : 0.0f);
    semiSmooth_.setTargetValue(clampValue(params_.semitones, -12.0f, 12.0f));
    centsSmooth_.setTargetValue(clampValue(params_.cents, -50.0f, 50.0f));
    formantSmooth_.setTargetValue(clampValue(params_.formant, -12.0f, 12.0f));

    if (!wasEnabled && params_.enabled)
    {
        // Turning ON from bypassed state: align mode immediately while activeSmooth_ crossfades 0->1 click-free.
        activeMode_ = params_.mode;
        pendingMode_ = params_.mode;
        modeTransitionActive_ = false;
        modeFadeSmooth_.setCurrentAndTargetValue(1.0f);
    }
    else if (params_.enabled && params_.mode != activeMode_)
    {
        // Click-free mode transition: fade out -> swap mode cleanly at zero gain -> fade back in!
        pendingMode_ = params_.mode;
        if (!modeTransitionActive_)
        {
            modeTransitionActive_ = true;
            modeFadeSmooth_.setTargetValue(0.0f);
        }
    }
}

int PitchTuneModule::getLatencySamples() const noexcept
{
    if (!params_.enabled)
        return 0;
    if (params_.mode == PitchMode::Clean)
        return kFftSize;
    return grainWindowLen_ / 2 + std::max(wsolaSearchRad_, 788);
}

int PitchTuneModule::snapMidiToScale(double midiNote, int rootKey, PitchScale scale) noexcept
{
    static constexpr std::array<int, 12> kChromMask{ 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    static constexpr std::array<int, 12> kMajMask  { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };
    static constexpr std::array<int, 12> kMinMask  { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 };
    static constexpr std::array<int, 12> kPentMask { 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0 };

    const auto& mask = (scale == PitchScale::Major)   ? kMajMask
                     : (scale == PitchScale::Minor)   ? kMinMask
                     : (scale == PitchScale::PentMin) ? kPentMask
                                                      : kChromMask;

    const int root = ((rootKey % 12) + 12) % 12;
    const int baseMidi = static_cast<int>(std::lround(midiNote));
    int bestMidi = baseMidi;
    double bestDist = 100.0;

    for (int offset = -4; offset <= 4; ++offset)
    {
        const int cand = baseMidi + offset;
        const int relPc = (((cand - root) % 12) + 12) % 12;
        if (mask[static_cast<size_t>(relPc)] == 0)
            continue;
        const double d = std::abs(static_cast<double>(cand) - midiNote);
        if (d < bestDist)
        {
            bestDist = d;
            bestMidi = cand;
        }
    }
    return bestMidi;
}

double PitchTuneModule::readGrainCubic(size_t ch, double delaySamples) const noexcept
{
    const auto& buf = grainBuf_[ch];
    if (buf.empty())
        return 0.0;

    const double clamped = std::clamp(delaySamples, 2.0, static_cast<double>(grainMask_ - 3));
    const double readPos = static_cast<double>(grainWritePos_) - clamped;
    const int idx1 = static_cast<int>(std::floor(readPos));
    const double frac = readPos - static_cast<double>(idx1);

    const auto at = [&](int i) noexcept -> double {
        return static_cast<double>(buf[static_cast<size_t>(i & grainMask_)]);
    };

    const double y0 = at(idx1 - 1);
    const double y1 = at(idx1);
    const double y2 = at(idx1 + 1);
    const double y3 = at(idx1 + 2);

    const double c0 = y1;
    const double c1 = 0.5 * (y2 - y0);
    const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

double PitchTuneModule::findBestWsolaOffset(double baseDelay, double refDelay, int searchRad) const noexcept
{
    if (grainMonoBuf_.empty())
        return 0.0;

    // Cross-correlate a mono snippet around the incoming splice against the active reference head
    // so grain boundaries lock onto matching waveform cycles (PSOLA-grade alignment in Tune mode!).
    constexpr int kTemplateLen = 64;
    constexpr int kTemplateStep = 2;
    const int rad = std::max(32, searchRad);
    const int searchStep = (rad > 280) ? 4 : 2;
    const int refBaseIdx = grainWritePos_ - static_cast<int>(std::lround(refDelay));
    const int candBaseIdx = grainWritePos_ - static_cast<int>(std::lround(baseDelay));

    double bestScore = -1.0e18;
    int bestOff = 0;

    for (int off = -rad; off <= rad; off += searchStep)
    {
        const double testDelay = baseDelay - static_cast<double>(off);
        if (testDelay < 6.0 || testDelay > static_cast<double>(grainMask_ - kTemplateLen - 8))
            continue;

        double corr = 0.0;
        double energy = 1.0e-7;
        for (int n = 0; n < kTemplateLen; n += kTemplateStep)
        {
            const double r = static_cast<double>(grainMonoBuf_[static_cast<size_t>((refBaseIdx + n) & grainMask_)]);
            const double c = static_cast<double>(grainMonoBuf_[static_cast<size_t>((candBaseIdx + off + n) & grainMask_)]);
            corr += r * c;
            energy += c * c;
        }
        const double score = corr / std::sqrt(energy);
        if (score > bestScore)
        {
            bestScore = score;
            bestOff = off;
        }
    }
    return static_cast<double>(-bestOff);
}

void PitchTuneModule::updateChromaFromSpectrum(const std::array<double, kChromaFftSize / 2 + 1>& mag,
                                               double analysisRate) noexcept
{
    std::array<double, 12> frameChroma{};
    double frameEnergy = 0.0;

    const double binHz = analysisRate / static_cast<double>(kChromaFftSize);
    const int minBin = std::max(2, static_cast<int>(std::ceil(65.0 / binHz)));
    const int maxBin = std::min(kChromaFftSize / 2 - 1, static_cast<int>(std::floor(2400.0 / binHz)));

    for (int k = minBin; k <= maxBin; ++k)
    {
        const double m0 = mag[static_cast<size_t>(k - 1)];
        const double m1 = mag[static_cast<size_t>(k)];
        const double m2 = mag[static_cast<size_t>(k + 1)];
        if (m1 < 1.0e-5 || m1 < m0 || m1 < m2)
            continue;

        const double l0 = std::log(std::max(1.0e-9, m0));
        const double l1 = std::log(std::max(1.0e-9, m1));
        const double l2 = std::log(std::max(1.0e-9, m2));
        const double denom = l0 - 2.0 * l1 + l2;
        const double delta = (std::abs(denom) > 1.0e-12) ? std::clamp(0.5 * (l0 - l2) / denom, -0.5, 0.5) : 0.0;

        const double hz = (static_cast<double>(k) + delta) * binHz;
        if (hz < 55.0)
            continue;

        const double e = m1 * m1;
        const double midi = 69.0 + 12.0 * std::log2(hz / 440.0);
        const int pc = ((static_cast<int>(std::lround(midi)) % 12) + 12) % 12;
        frameChroma[static_cast<size_t>(pc)] += e;
        frameEnergy += e;
    }

    if (frameEnergy < 1.0e-6)
    {
        for (double& c : chromaSmooth_)
            c *= 0.96;
        double sum = 0.0;
        for (double c : chromaSmooth_) sum += c;
        if (sum < 1.0e-5)
            detectedKey_.store(-1, std::memory_order_relaxed);
        return;
    }

    for (size_t pc = 0; pc < 12; ++pc)
    {
        const double norm = frameChroma[pc] / frameEnergy;
        chromaSmooth_[pc] = chromaSmooth_[pc] * 0.88 + norm * 0.12;
    }

    double chromaMean = 0.0;
    for (double c : chromaSmooth_) chromaMean += c;
    chromaMean /= 12.0;

    auto correlate = [&](const std::array<double, 12>& prof, int root) noexcept -> double {
        double pMean = 0.0;
        for (double v : prof) pMean += v;
        pMean /= 12.0;

        double num = 0.0, denA = 0.0, denB = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const double a = chromaSmooth_[static_cast<size_t>((i + root) % 12)] - chromaMean;
            const double b = prof[static_cast<size_t>(i)] - pMean;
            num += a * b;
            denA += a * a;
            denB += b * b;
        }
        const double den = std::sqrt(denA * denB);
        return (den > 1.0e-12) ? (num / den) : -1.0;
    };

    int bestRoot = 0;
    bool bestMinor = false;
    double bestCorr = -2.0;
    for (int r = 0; r < 12; ++r)
    {
        const double cMaj = correlate(kMajorProfile, r);
        if (cMaj > bestCorr)
        {
            bestCorr = cMaj;
            bestRoot = r;
            bestMinor = false;
        }
        const double cMin = correlate(kMinorProfile, r);
        if (cMin > bestCorr)
        {
            bestCorr = cMin;
            bestRoot = r;
            bestMinor = true;
        }
    }

    if (bestCorr > 0.25)
    {
        detectedKey_.store(bestRoot, std::memory_order_relaxed);
        detectedMinor_.store(bestMinor, std::memory_order_relaxed);
    }
}

void PitchTuneModule::runPeriodicChroma() noexcept
{
    for (int i = 0; i < kChromaFftSize; ++i)
    {
        const int idx = (chromaWrite_ + i) & (kChromaFftSize - 1);
        chromaFftWork_[static_cast<size_t>(i)] = {
            static_cast<double>(chromaRing_[static_cast<size_t>(idx)]) * chromaWin_[static_cast<size_t>(i)],
            0.0
        };
    }
    fftInPlace(chromaFftWork_, false);

    std::array<double, kChromaFftSize / 2 + 1> mag{};
    for (int k = 0; k <= kChromaFftSize / 2; ++k)
        mag[static_cast<size_t>(k)] = std::abs(chromaFftWork_[static_cast<size_t>(k)]);
    updateChromaFromSpectrum(mag, sampleRate_ * 0.25);
}

void PitchTuneModule::runYinDetector() noexcept
{
    constexpr int halfW = kYinSize / 2;

    double rmsSq = 0.0;
    for (int i = 0; i < kYinSize; ++i)
    {
        const double s = static_cast<double>(yinRing_[static_cast<size_t>(i)]);
        rmsSq += s * s;
    }
    const double rms = std::sqrt(rmsSq / static_cast<double>(kYinSize));
    const double userOffset = static_cast<double>(params_.semitones) + static_cast<double>(params_.cents) * 0.01;
    if (rms < 0.006)
    {
        // Hold briefly through micro-pauses/breaths before relaxing gently to userOffset (zero sudden snap!)
        if (++unvoicedFrames_ > 8)
        {
            targetTuneShiftSt_ = userOffset;
            lastSnappedMidi_ = -1;
            yinHistCount_ = 0;
            tuneInMidi_.store(-1, std::memory_order_relaxed);
            tuneOutMidi_.store(-1, std::memory_order_relaxed);
            tuneCentsErr_.store(0.0f, std::memory_order_relaxed);
        }
        return;
    }

    const int minTau = std::max(8, static_cast<int>(std::floor(sampleRate_ / 1100.0)));
    const int maxTau = std::min(halfW - 2, static_cast<int>(std::ceil(sampleRate_ / 65.0)));

    yinDiff_.fill(0.0);
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        double sum = 0.0;
        for (int j = 0; j < halfW; ++j)
        {
            const int i0 = (yinWrite_ + j) & (kYinSize - 1);
            const int i1 = (yinWrite_ + j + tau) & (kYinSize - 1);
            const double d = static_cast<double>(yinRing_[static_cast<size_t>(i0)])
                           - static_cast<double>(yinRing_[static_cast<size_t>(i1)]);
            sum += d * d;
        }
        yinDiff_[static_cast<size_t>(tau)] = sum;
    }

    double runningSum = 0.0;
    yinDiff_[0] = 1.0;
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        runningSum += yinDiff_[static_cast<size_t>(tau)];
        yinDiff_[static_cast<size_t>(tau)] = (runningSum > 1.0e-12)
            ? (yinDiff_[static_cast<size_t>(tau)] * static_cast<double>(tau) / runningSum)
            : 1.0;
    }

    // Strict voiced confidence threshold (0.14 primary, 0.21 fallback) rejects unvoiced sibilants & drum transients!
    int bestTau = -1;
    double bestVal = 1.0;
    for (int tau = minTau; tau < maxTau; ++tau)
    {
        const double v = yinDiff_[static_cast<size_t>(tau)];
        if (v < 0.14)
        {
            while (tau + 1 < maxTau && yinDiff_[static_cast<size_t>(tau + 1)] < yinDiff_[static_cast<size_t>(tau)])
                ++tau;
            bestTau = tau;
            bestVal = yinDiff_[static_cast<size_t>(tau)];
            break;
        }
        if (v < bestVal)
        {
            bestVal = v;
            bestTau = tau;
        }
    }

    if (bestTau < minTau || bestVal > 0.21)
    {
        ++unvoicedFrames_;
        return;
    }
    unvoicedFrames_ = 0;

    double refinedTau = static_cast<double>(bestTau);
    if (bestTau > minTau && bestTau < maxTau)
    {
        const double y0 = yinDiff_[static_cast<size_t>(bestTau - 1)];
        const double y1 = yinDiff_[static_cast<size_t>(bestTau)];
        const double y2 = yinDiff_[static_cast<size_t>(bestTau + 1)];
        const double denom = 2.0 * (y0 - 2.0 * y1 + y2);
        if (std::abs(denom) > 1.0e-12)
            refinedTau += std::clamp((y0 - y2) / denom, -0.5, 0.5);
    }

    const double f0 = sampleRate_ / std::max(1.0, refinedTau);
    if (f0 < 60.0 || f0 > 1200.0)
        return;

    const double rawMidi = 69.0 + 12.0 * std::log2(f0 / 440.0);

    // 3-frame median filter kills single-frame octave/consonant spikes before retuning!
    yinMidiHist_[2] = yinMidiHist_[1];
    yinMidiHist_[1] = yinMidiHist_[0];
    yinMidiHist_[0] = rawMidi;
    if (yinHistCount_ < 3)
        ++yinHistCount_;

    double midiIn = rawMidi;
    if (yinHistCount_ == 3)
    {
        std::array<double, 3> sorted = yinMidiHist_;
        std::sort(sorted.begin(), sorted.end());
        midiIn = sorted[1];
    }

    detectedF0Hz_ = 440.0 * std::pow(2.0, (midiIn - 69.0) / 12.0);
    int targetMidi = snapMidiToScale(midiIn, params_.key, params_.scale);

    // +/-18 cent hysteresis around scale-note boundaries prevents rapid chattering at retune = 100%!
    if (lastSnappedMidi_ >= 0 && targetMidi != lastSnappedMidi_)
    {
        const double distOld = std::abs(static_cast<double>(lastSnappedMidi_) - midiIn);
        const double distNew = std::abs(static_cast<double>(targetMidi) - midiIn);
        if (distOld < distNew + 0.18)
            targetMidi = lastSnappedMidi_;
    }
    lastSnappedMidi_ = targetMidi;

    const double errSt = std::clamp(static_cast<double>(targetMidi) - midiIn, -2.5, 2.5);
    targetTuneShiftSt_ = std::clamp(errSt + userOffset, -12.0, 12.0);

    tuneInMidi_.store(static_cast<int>(std::lround(midiIn)), std::memory_order_relaxed);
    tuneOutMidi_.store(targetMidi + static_cast<int>(std::lround(params_.semitones)), std::memory_order_relaxed);
    tuneCentsErr_.store(static_cast<float>(std::clamp(-errSt * 100.0, -50.0, 50.0)), std::memory_order_relaxed);
}

void PitchTuneModule::processGrainFrame(std::array<float, 2>& frame,
                                        int numChannels,
                                        double ratio,
                                        double formantSt) noexcept
{
    const int channels = std::min(numChannels, kMaxChannels);
    const double winLen = static_cast<double>(grainWindowLen_);

    // Keep baseMargin strictly constant so delayA/delayB NEVER jump when detectedF0Hz_ changes!
    // Only searchRad (used at Hann zero-crossings!) adapts to the detected pitch period.
    int searchRad = wsolaSearchRad_;
    if (activeMode_ == PitchMode::Tune && detectedF0Hz_ >= 65.0)
    {
        const int periodSamples = static_cast<int>(std::ceil(sampleRate_ / detectedF0Hz_));
        searchRad = std::clamp(static_cast<int>(std::lround(static_cast<double>(periodSamples) * 1.15)),
                               wsolaSearchRad_, 780);
    }
    const double baseMargin = static_cast<double>(std::max(wsolaSearchRad_, 788));

    const double prevPhase = grainPhase_;
    const double delta = (1.0 - ratio) / winLen;
    grainPhase_ += delta;

    bool wrappedA = false;
    bool wrappedB = false;
    if (grainPhase_ >= 1.0)
    {
        grainPhase_ -= 1.0;
        wrappedA = true;
    }
    else if (grainPhase_ < 0.0)
    {
        grainPhase_ += 1.0;
        wrappedA = true;
    }

    const double prevB = (prevPhase + 0.5 >= 1.0) ? (prevPhase - 0.5) : (prevPhase + 0.5);
    const double pA = grainPhase_;
    const double pB = (pA + 0.5 >= 1.0) ? (pA - 0.5) : (pA + 0.5);
    if ((delta > 0.0 && pB < prevB) || (delta < 0.0 && pB > prevB))
        wrappedB = true;

    // Only update WSOLA offset when that head's Hann window is at 0.0 -> 100% click-free!
    if (wrappedA)
    {
        const double delayA0 = baseMargin + pA * winLen;
        const double delayBRef = baseMargin + pB * winLen + wsolaOffsetB_;
        wsolaOffsetA_ = findBestWsolaOffset(delayA0, delayBRef, searchRad);
    }
    if (wrappedB)
    {
        const double delayB0 = baseMargin + pB * winLen;
        const double delayARef = baseMargin + pA * winLen + wsolaOffsetA_;
        wsolaOffsetB_ = findBestWsolaOffset(delayB0, delayARef, searchRad);
    }

    const double wA = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * pA));
    const double wB = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * pB));
    const double delayA = baseMargin + pA * winLen + wsolaOffsetA_;
    const double delayB = baseMargin + pB * winLen + wsolaOffsetB_;

    // Gentle formant-tilt filter pair for vocal character in Grain & Tune modes
    const bool useFormant = std::abs(formantSt) > 0.05;
    if (useFormant && (formantFilterCounter_++ & 15) == 0)
    {
        const double fNorm = std::clamp(formantSt / 12.0, -1.0, 1.0);
        const double lowDb = -fNorm * 5.0;
        const double highDb = fNorm * 5.5;
        const double hiHz = std::clamp(1800.0 * std::pow(2.0, fNorm * 0.65), 750.0, 4800.0);
        for (int ch = 0; ch < channels; ++ch)
        {
            formantLowBell_[static_cast<size_t>(ch)].setPeakingEQ(420.0, 0.85, lowDb);
            formantHighBell_[static_cast<size_t>(ch)].setPeakingEQ(hiHz, 0.90, highDb);
        }
    }

    // In Tune mode, stay continuously on the WSOLA heads (never rapidly crossfading to a 24ms-offset static tap
    // when crossing 0 st!). In Grain mode, smooth grainWet slowly over 28 ms.
    const double semiDist = std::abs(12.0 * std::log2(std::max(0.25, ratio)));
    const float targetGrainWet = (activeMode_ == PitchMode::Tune)
                               ? 1.0f
                               : static_cast<float>(std::clamp(semiDist / 0.12, 0.0, 1.0));
    grainWetSmooth_.setTargetValue(targetGrainWet);
    const double grainWet = static_cast<double>(grainWetSmooth_.getNextValue());
    const int centerDelay = static_cast<int>(std::lround(baseMargin)) + grainWindowLen_ / 2;
    const int centerTap = (grainWritePos_ - centerDelay) & grainMask_;

    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        const double cleanTap = static_cast<double>(grainBuf_[idx][static_cast<size_t>(centerTap)]);
        double out = cleanTap;
        if (grainWet > 1.0e-4)
        {
            const double sA = readGrainCubic(idx, delayA);
            const double sB = readGrainCubic(idx, delayB);
            const double grained = sA * wA + sB * wB;
            out = cleanTap + grainWet * (grained - cleanTap);
        }
        if (useFormant)
            out = formantHighBell_[idx].process(formantLowBell_[idx].process(out));
        frame[idx] = sanitizeSample(static_cast<float>(out));
    }
}

void PitchTuneModule::runSpectralHop(int numChannels, double ratio, double formantSt) noexcept
{
    constexpr int halfBins = kFftSize / 2;
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    constexpr double kExpectedAdv = kTwoPi * static_cast<double>(kHopSize) / static_cast<double>(kFftSize);
    constexpr double kColaNorm = 1.0 / 1.5;

    const double formantRatio = std::pow(2.0, std::clamp(formantSt, -12.0, 12.0) / 12.0);
    const bool nearUnity = std::abs(ratio - 1.0) < 1.0e-4 && std::abs(formantSt) < 0.02;
    const int channels = std::min(numChannels, kMaxChannels);

    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);

        // 1. Copy windowed frame with zero-phase FFT-shift (centered at bin 0 so adjacent
        //    main-lobe bins are IN PHASE instead of alternating 180 deg — essential for IPL & down-shifts!).
        for (int i = 0; i < kFftSize; ++i)
        {
            const int rIdx = (stftInWrite_ + i) & (kFftSize - 1);
            const int shiftedIdx = (i + halfBins) & (kFftSize - 1);
            fftWork_[static_cast<size_t>(shiftedIdx)] = {
                static_cast<double>(stftInRing_[idx][static_cast<size_t>(rIdx)]) * hannWin_[static_cast<size_t>(i)],
                0.0
            };
        }

        fftInPlace(fftWork_, false);

        // 2. Analysis: extract magnitude, phase, and instantaneous bin frequency
        for (int k = 0; k <= halfBins; ++k)
        {
            const auto c = fftWork_[static_cast<size_t>(k)];
            const double mag = std::abs(c);
            const double phase = std::arg(c);
            anaMag_[static_cast<size_t>(k)] = mag;
            anaPhase_[static_cast<size_t>(k)] = phase;

            const double dPhase = wrapPhasePi(phase - lastAnaPhase_[idx][static_cast<size_t>(k)]
                                              - static_cast<double>(k) * kExpectedAdv);
            lastAnaPhase_[idx][static_cast<size_t>(k)] = phase;
            anaFreq_[static_cast<size_t>(k)] = static_cast<double>(k) + (dPhase / kExpectedAdv);
        }

        if (nearUnity)
        {
            // Keep synthesis phase continuously locked to analysis phase so leaving 0 st is 100% click-free!
            for (int k = 0; k <= halfBins; ++k)
                sumSynPhase_[idx][static_cast<size_t>(k)] = anaPhase_[static_cast<size_t>(k)];
        }
        else
        {
            // 3. Smooth spectral envelope (+/- 9 bins at 2048-pt) for formant preservation/shift
            constexpr int envRad = 9;
            for (int k = 0; k <= halfBins; ++k)
            {
                double sum = 0.0;
                int cnt = 0;
                const int lo = std::max(0, k - envRad);
                const int hi = std::min(halfBins, k + envRad);
                for (int b = lo; b <= hi; ++b)
                {
                    sum += anaMag_[static_cast<size_t>(b)];
                    ++cnt;
                }
                specEnv_[static_cast<size_t>(k)] = std::max(1.0e-6, sum / static_cast<double>(cnt));
            }

            // 4. Identify local spectral peaks & assign each bin to its nearest peak (Identity Phase Locking!)
            int lastPeak = 1;
            for (int k = 1; k < halfBins; ++k)
            {
                const double m = anaMag_[static_cast<size_t>(k)];
                if (m >= anaMag_[static_cast<size_t>(k - 1)] && m >= anaMag_[static_cast<size_t>(k + 1)])
                    lastPeak = k;
                peakBin_[static_cast<size_t>(k)] = lastPeak;
            }
            // Refine backward pass so bins between two peaks attach to the closer peak
            int nextPeak = halfBins - 1;
            for (int k = halfBins - 1; k >= 1; --k)
            {
                const double m = anaMag_[static_cast<size_t>(k)];
                if (m >= anaMag_[static_cast<size_t>(k - 1)] && m >= anaMag_[static_cast<size_t>(k + 1)])
                    nextPeak = k;
                if (std::abs(nextPeak - k) < std::abs(k - peakBin_[static_cast<size_t>(k)]))
                    peakBin_[static_cast<size_t>(k)] = nextPeak;
            }

            // 5. Propagate synthesis phase at peaks & accumulate complex bins with linear interpolation
            synAccum_.fill({ 0.0, 0.0 });
            for (int k = 1; k < halfBins; ++k)
            {
                const int pk = peakBin_[static_cast<size_t>(k)];
                if (pk == k)
                {
                    const double peakFreqShift = anaFreq_[static_cast<size_t>(k)] * ratio;
                    sumSynPhase_[idx][static_cast<size_t>(k)] =
                        wrapPhasePi(sumSynPhase_[idx][static_cast<size_t>(k)] + peakFreqShift * kExpectedAdv);
                }
            }

            for (int k = 1; k < halfBins; ++k)
            {
                const double dstExact = static_cast<double>(k) * ratio;
                const int dst0 = static_cast<int>(std::floor(dstExact));
                if (dst0 <= 0 || dst0 >= halfBins - 1)
                    continue;
                const double frac = dstExact - static_cast<double>(dst0);

                const double srcEnv = specEnv_[static_cast<size_t>(k)];
                const double envPos = std::clamp(dstExact / formantRatio, 0.0, static_cast<double>(halfBins - 1));
                const int e0 = static_cast<int>(std::floor(envPos));
                const double ef = envPos - static_cast<double>(e0);
                const double targetEnv = specEnv_[static_cast<size_t>(e0)] * (1.0 - ef)
                                       + specEnv_[static_cast<size_t>(e0 + 1)] * ef;
                const double envGain = std::clamp(targetEnv / srcEnv, 0.18, 4.0);

                const double magShifted = anaMag_[static_cast<size_t>(k)] * envGain;
                const int pk = peakBin_[static_cast<size_t>(k)];
                // Identity Phase Locking: bin locks rigidly to its parent spectral peak's phase!
                const double lockedPhase = wrapPhasePi(sumSynPhase_[idx][static_cast<size_t>(pk)]
                                                       + (anaPhase_[static_cast<size_t>(k)] - anaPhase_[static_cast<size_t>(pk)]));

                const std::complex<double> phasor(std::cos(lockedPhase), std::sin(lockedPhase));
                synAccum_[static_cast<size_t>(dst0)] += phasor * (magShifted * (1.0 - frac));
                synAccum_[static_cast<size_t>(dst0 + 1)] += phasor * (magShifted * frac);
            }

            // 6. Write Hermitian-symmetric spectrum back to FFT buffer
            fftWork_[0] = { anaMag_[0], 0.0 };
            fftWork_[static_cast<size_t>(halfBins)] = { 0.0, 0.0 };
            for (int k = 1; k < halfBins; ++k)
            {
                const auto val = synAccum_[static_cast<size_t>(k)];
                fftWork_[static_cast<size_t>(k)] = val;
                fftWork_[static_cast<size_t>(kFftSize - k)] = std::conj(val);
            }
        }

        // 7. Inverse FFT + undo zero-phase FFT-shift + sqrt(Hann) COLA overlap-add
        fftInPlace(fftWork_, true);
        constexpr int outMask = kFftSize * 2 - 1;
        for (int i = 0; i < kFftSize; ++i)
        {
            const int wIdx = (stftOutWrite_ + i) & outMask;
            const int shiftedIdx = (i + halfBins) & (kFftSize - 1);
            const double val = fftWork_[static_cast<size_t>(shiftedIdx)].real() * hannWin_[static_cast<size_t>(i)] * kColaNorm;
            stftOutRing_[idx][static_cast<size_t>(wIdx)] += static_cast<float>(val);
        }
    }

    stftOutWrite_ = (stftOutWrite_ + kHopSize) & (kFftSize * 2 - 1);
}

void PitchTuneModule::processSpectralFrame(std::array<float, 2>& frame,
                                           int numChannels,
                                           double ratio,
                                           double formantSt) noexcept
{
    const int channels = std::min(numChannels, kMaxChannels);
    for (int ch = 0; ch < channels; ++ch)
        stftInRing_[static_cast<size_t>(ch)][static_cast<size_t>(stftInWrite_)] = sanitizeSample(frame[static_cast<size_t>(ch)]);

    stftInWrite_ = (stftInWrite_ + 1) & (kFftSize - 1);

    if (++stftHopCounter_ >= kHopSize)
    {
        stftHopCounter_ = 0;
        runSpectralHop(channels, ratio, formantSt);
    }

    constexpr int outMask = kFftSize * 2 - 1;
    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        const float out = sanitizeSample(stftOutRing_[idx][static_cast<size_t>(stftOutRead_)]);
        stftOutRing_[idx][static_cast<size_t>(stftOutRead_)] = 0.0f;
        frame[idx] = out;
    }
    stftOutRead_ = (stftOutRead_ + 1) & outMask;
}

void PitchTuneModule::processFrame(std::array<float, 2>& frame, int numChannels) noexcept
{
    if (numChannels <= 0)
        return;

    const int channels = std::min(numChannels, kMaxChannels);
    const std::array<float, 2> dry{ sanitizeSample(frame[0]), sanitizeSample(frame[1]) };

    // Always keep the tiny grain ring buffer warm (2 float writes/sample -> ~0% CPU,
    // guarantees ZERO empty-buffer pop the instant the user turns Pitch ON!).
    for (int ch = 0; ch < channels; ++ch)
        grainBuf_[static_cast<size_t>(ch)][static_cast<size_t>(grainWritePos_)] = dry[static_cast<size_t>(ch)];
    const float monoIn = (channels >= 2) ? 0.5f * (dry[0] + dry[1]) : dry[0];
    grainMonoBuf_[static_cast<size_t>(grainWritePos_)] = monoIn;
    grainWritePos_ = (grainWritePos_ + 1) & grainMask_;

    const float active = activeSmooth_.getNextValue();
    const float modeFade = modeFadeSmooth_.getNextValue();

    // True 0% DSP CPU & bit-exact pass-through when disabled and fade-out finished!
    if (!params_.enabled && active <= 1.0e-5f)
        return;

    // Complete click-free mode switch right at zero gain!
    if (modeTransitionActive_ && modeFade <= 0.01f)
    {
        activeMode_ = pendingMode_;
        modeTransitionActive_ = false;
        for (size_t ch = 0; ch < static_cast<size_t>(kMaxChannels); ++ch)
        {
            stftOutRing_[ch].fill(0.0f);
            lastAnaPhase_[ch].fill(0.0);
            sumSynPhase_[ch].fill(0.0);
        }
        stftOutRead_ = 0;
        stftOutWrite_ = kFftSize;
        stftHopCounter_ = 0;
        currentTuneShiftSt_ = 0.0;
        targetTuneShiftSt_ = 0.0;
        modeFadeSmooth_.setTargetValue(1.0f);
    }

    const float semi = semiSmooth_.getNextValue();
    const float cents = centsSmooth_.getNextValue();
    const float formant = formantSmooth_.getNextValue();

    // Band-limit the YIN analysis tap (~55 Hz .. ~1.1 kHz) so sibilance, hi-hats, and DC never glitch pitch tracking!
    const double yinLpAlpha = std::clamp(2.0 * std::numbers::pi * 1150.0 / sampleRate_, 0.02, 0.45);
    const double yinHpAlpha = std::clamp(2.0 * std::numbers::pi * 55.0 / sampleRate_, 0.001, 0.05);
    yinHpState_ += yinHpAlpha * (static_cast<double>(monoIn) - yinHpState_);
    const double yinHpOut = static_cast<double>(monoIn) - yinHpState_;
    yinLpState_ += yinLpAlpha * (yinHpOut - yinLpState_);
    yinRing_[static_cast<size_t>(yinWrite_)] = static_cast<float>(yinLpState_);
    yinWrite_ = (yinWrite_ + 1) & (kYinSize - 1);

    chromaLpState_ += 0.35 * (static_cast<double>(monoIn) - chromaLpState_);
    if (++chromaDecimCounter_ >= 4)
    {
        chromaDecimCounter_ = 0;
        chromaRing_[static_cast<size_t>(chromaWrite_)] = static_cast<float>(chromaLpState_);
        chromaWrite_ = (chromaWrite_ + 1) & (kChromaFftSize - 1);
    }

    if (++chromaHopCounter_ >= 2048)
    {
        chromaHopCounter_ = 0;
        runPeriodicChroma();
    }

    std::array<float, 2> wet = dry;
    if (activeMode_ == PitchMode::Clean)
    {
        const double totalSt = static_cast<double>(semi) + static_cast<double>(cents) * 0.01;
        const double ratio = std::pow(2.0, std::clamp(totalSt, -12.5, 12.5) / 12.0);
        processSpectralFrame(wet, channels, ratio, static_cast<double>(formant));
    }
    else
    {
        double activeRatio = 1.0;
        if (activeMode_ == PitchMode::Tune)
        {
            if (++yinHopCounter_ >= 256)
            {
                yinHopCounter_ = 0;
                runYinDetector();
            }
            // Retune speed: 1.0 -> 9 ms crisp hard snap (still instant to ear, zero derivative pop!), 0.0 -> 95 ms smooth glide
            const double retuneMs = 95.0 - static_cast<double>(clampValue(params_.retune, 0.0f, 1.0f)) * 86.0;
            const double alpha = 1.0 - std::exp(-1.0 / (sampleRate_ * retuneMs * 0.001));
            currentTuneShiftSt_ += alpha * (targetTuneShiftSt_ - currentTuneShiftSt_);
            activeRatio = std::pow(2.0, std::clamp(currentTuneShiftSt_, -12.5, 12.5) / 12.0);
        }
        else
        {
            const double totalSt = static_cast<double>(semi) + static_cast<double>(cents) * 0.01;
            activeRatio = std::pow(2.0, std::clamp(totalSt, -12.5, 12.5) / 12.0);
        }
        processGrainFrame(wet, channels, activeRatio, static_cast<double>(formant));
    }

    const float wetMix = active * modeFade;
    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        frame[idx] = sanitizeSample(dry[idx] + wetMix * (wet[idx] - dry[idx]));
    }
}
} // namespace cratewarmer::dsp
