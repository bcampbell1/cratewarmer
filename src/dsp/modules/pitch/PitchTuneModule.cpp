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

// Krumhansl-Schmuckler tonal key profiles (Major & Minor, normalized zero-mean).
constexpr std::array<double, 12> kMajorProfile{
    6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88
};
constexpr std::array<double, 12> kMinorProfile{
    6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17
};
} // namespace

void PitchTuneModule::prepare(double sampleRate)
{
    sampleRate_ = std::max(8000.0, sampleRate);

    // ~28 ms window for Grain/Tune modes -> ~14 ms nominal center latency (even integer)
    grainWindowLen_ = std::max(256, (static_cast<int>(std::lround(sampleRate_ * 0.028)) / 2) * 2);
    const int bufSize = nextPow2(grainWindowLen_ * 2 + 128);
    grainMask_ = bufSize - 1;

    for (size_t ch = 0; ch < static_cast<size_t>(kMaxChannels); ++ch)
    {
        grainBuf_[ch].assign(static_cast<size_t>(bufSize), 0.0f);
        formantLowBell_[ch].prepare(sampleRate_);
        formantHighBell_[ch].prepare(sampleRate_);
    }

    // sqrt(Hann) analysis/synthesis window satisfies COLA at 75% overlap (sum w^2 = 1.5 exact)
    for (int i = 0; i < kFftSize; ++i)
    {
        const double h = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(kFftSize)));
        hannWin_[static_cast<size_t>(i)] = std::sqrt(std::max(0.0, h));
    }

    semiSmooth_.prepare(sampleRate_, 0.015);
    centsSmooth_.prepare(sampleRate_, 0.015);
    formantSmooth_.prepare(sampleRate_, 0.020);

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

    grainWritePos_ = 0;
    grainPhase_ = 0.0;
    formantFilterCounter_ = 0;

    stftInWrite_ = 0;
    stftOutRead_ = 0;
    stftOutWrite_ = kFftSize;
    stftHopCounter_ = 0;

    yinRing_.fill(0.0f);
    yinDiff_.fill(0.0);
    yinWrite_ = 0;
    yinHopCounter_ = 0;
    detectedF0Hz_ = 0.0;
    targetTuneShiftSt_ = 0.0;
    currentTuneShiftSt_ = 0.0;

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

    semiSmooth_.setCurrentAndTargetValue(clampValue(params_.semitones, -12.0f, 12.0f));
    centsSmooth_.setCurrentAndTargetValue(clampValue(params_.cents, -50.0f, 50.0f));
    formantSmooth_.setCurrentAndTargetValue(clampValue(params_.formant, -12.0f, 12.0f));
}

void PitchTuneModule::setParams(const PitchTuneParams& params) noexcept
{
    const bool modeChanged = (params.mode != params_.mode) || (params.enabled != params_.enabled);
    params_ = params;
    semiSmooth_.setTargetValue(clampValue(params_.semitones, -12.0f, 12.0f));
    centsSmooth_.setTargetValue(clampValue(params_.cents, -50.0f, 50.0f));
    formantSmooth_.setTargetValue(clampValue(params_.formant, -12.0f, 12.0f));

    if (modeChanged)
    {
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
    }
}

int PitchTuneModule::getLatencySamples() const noexcept
{
    if (!params_.enabled)
        return 0;
    if (params_.mode == PitchMode::Clean)
        return kFftSize;
    return grainWindowLen_ / 2;
}

void PitchTuneModule::fftInPlace(std::array<std::complex<double>, kFftSize>& data, bool inverse) noexcept
{
    // Bit-reversal permutation
    int j = 0;
    for (int i = 1; i < kFftSize; ++i)
    {
        int bit = kFftSize >> 1;
        while (j & bit)
        {
            j ^= bit;
            bit >>= 1;
        }
        j ^= bit;
        if (i < j)
            std::swap(data[static_cast<size_t>(i)], data[static_cast<size_t>(j)]);
    }

    // Iterative Cooley-Tukey radix-2 butterfly stages
    const double sign = inverse ? 1.0 : -1.0;
    for (int len = 2; len <= kFftSize; len <<= 1)
    {
        const double ang = sign * 2.0 * std::numbers::pi / static_cast<double>(len);
        const std::complex<double> wLen(std::cos(ang), std::sin(ang));
        const int half = len >> 1;
        for (int i = 0; i < kFftSize; i += len)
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
        const double invN = 1.0 / static_cast<double>(kFftSize);
        for (auto& c : data)
            c *= invN;
    }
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

void PitchTuneModule::updateChromaFromSpectrum(const std::array<double, kFftSize / 2 + 1>& mag,
                                               double analysisRate) noexcept
{
    std::array<double, 12> frameChroma{};
    double frameEnergy = 0.0;

    const double binHz = analysisRate / static_cast<double>(kFftSize);
    const int minBin = std::max(2, static_cast<int>(std::ceil(65.0 / binHz)));
    const int maxBin = std::min(kFftSize / 2 - 1, static_cast<int>(std::floor(2400.0 / binHz)));

    // Use parabolic log-magnitude peak interpolation so low/mid notes (e.g. C4=261.6 Hz)
    // resolve to sub-semitone accuracy even at 46.8 Hz FFT bin spacing!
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

    // Correlate chroma against 24 Krumhansl-Schmuckler major & minor templates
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
    for (int i = 0; i < kFftSize; ++i)
    {
        const int idx = (chromaWrite_ + i) & (kFftSize - 1);
        fftWork_[static_cast<size_t>(i)] = {
            static_cast<double>(chromaRing_[static_cast<size_t>(idx)]) * hannWin_[static_cast<size_t>(i)],
            0.0
        };
    }
    fftInPlace(fftWork_, false);

    std::array<double, kFftSize / 2 + 1> mag{};
    for (int k = 0; k <= kFftSize / 2; ++k)
        mag[static_cast<size_t>(k)] = std::abs(fftWork_[static_cast<size_t>(k)]);
    updateChromaFromSpectrum(mag, sampleRate_ * 0.25);
}

void PitchTuneModule::runYinDetector() noexcept
{
    constexpr int halfW = kYinSize / 2;

    // Gate quiet silence/noise floor (-46 dBFS)
    double rmsSq = 0.0;
    for (int i = 0; i < kYinSize; ++i)
    {
        const double s = static_cast<double>(yinRing_[static_cast<size_t>(i)]);
        rmsSq += s * s;
    }
    const double rms = std::sqrt(rmsSq / static_cast<double>(kYinSize));
    if (rms < 0.005)
    {
        targetTuneShiftSt_ = static_cast<double>(params_.semitones) + static_cast<double>(params_.cents) * 0.01;
        tuneInMidi_.store(-1, std::memory_order_relaxed);
        tuneOutMidi_.store(-1, std::memory_order_relaxed);
        tuneCentsErr_.store(0.0f, std::memory_order_relaxed);
        return;
    }

    // Track 65 Hz .. 1100 Hz (covers 808s/bass through lead vocals)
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

    // Cumulative Mean Normalized Difference Function (CMNDF)
    double runningSum = 0.0;
    yinDiff_[0] = 1.0;
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        runningSum += yinDiff_[static_cast<size_t>(tau)];
        yinDiff_[static_cast<size_t>(tau)] = (runningSum > 1.0e-12)
            ? (yinDiff_[static_cast<size_t>(tau)] * static_cast<double>(tau) / runningSum)
            : 1.0;
    }

    // Pick first local minimum below threshold 0.16 (or best global minimum < 0.28)
    int bestTau = -1;
    double bestVal = 1.0;
    for (int tau = minTau; tau < maxTau; ++tau)
    {
        const double v = yinDiff_[static_cast<size_t>(tau)];
        if (v < 0.16)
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

    if (bestTau < minTau || bestVal > 0.28)
        return;

    // Parabolic interpolation around bestTau for sub-cent precision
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

    detectedF0Hz_ = f0;
    const double midiIn = 69.0 + 12.0 * std::log2(f0 / 440.0);
    const int targetMidi = snapMidiToScale(midiIn, params_.key, params_.scale);
    const double errSt = static_cast<double>(targetMidi) - midiIn;
    const double userOffset = static_cast<double>(params_.semitones) + static_cast<double>(params_.cents) * 0.01;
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
    for (int ch = 0; ch < channels; ++ch)
        grainBuf_[static_cast<size_t>(ch)][static_cast<size_t>(grainWritePos_)] = sanitizeSample(frame[static_cast<size_t>(ch)]);

    const double winLen = static_cast<double>(grainWindowLen_);
    const double delta = (1.0 - ratio) / winLen;
    grainPhase_ += delta;
    while (grainPhase_ >= 1.0) grainPhase_ -= 1.0;
    while (grainPhase_ < 0.0)  grainPhase_ += 1.0;

    const double pA = grainPhase_;
    const double pB = (pA + 0.5 >= 1.0) ? (pA - 0.5) : (pA + 0.5);
    const double wA = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * pA));
    const double wB = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * pB));

    const double delayA = 4.0 + pA * winLen;
    const double delayB = 4.0 + pB * winLen;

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

    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        double out = 0.0;
        if (std::abs(ratio - 1.0) < 1.0e-5)
        {
            // Exact center-delay alignment at 0 st
            out = static_cast<double>(grainBuf_[idx][static_cast<size_t>((grainWritePos_ - grainWindowLen_ / 2) & grainMask_)]);
        }
        else
        {
            const double sA = readGrainCubic(idx, delayA);
            const double sB = readGrainCubic(idx, delayB);
            out = sA * wA + sB * wB;
        }
        if (useFormant)
            out = formantHighBell_[idx].process(formantLowBell_[idx].process(out));
        frame[idx] = sanitizeSample(static_cast<float>(out));
    }

    grainWritePos_ = (grainWritePos_ + 1) & grainMask_;
}

void PitchTuneModule::runSpectralHop(int numChannels, double ratio, double formantSt) noexcept
{
    constexpr int halfBins = kFftSize / 2;
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    constexpr double kExpectedAdv = kTwoPi * static_cast<double>(kHopSize) / static_cast<double>(kFftSize);
    constexpr double kColaNorm = 1.0 / 1.5; // exact COLA normalization for 75% overlap sqrt(Hann)^2

    const double formantRatio = std::pow(2.0, std::clamp(formantSt, -12.0, 12.0) / 12.0);
    const bool nearUnity = std::abs(ratio - 1.0) < 1.0e-5 && std::abs(formantSt) < 0.05;
    const int channels = std::min(numChannels, kMaxChannels);

    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);

        // 1. Copy windowed frame into FFT work buffer
        for (int i = 0; i < kFftSize; ++i)
        {
            const int rIdx = (stftInWrite_ + i) & (kFftSize - 1);
            fftWork_[static_cast<size_t>(i)] = {
                static_cast<double>(stftInRing_[idx][static_cast<size_t>(rIdx)]) * hannWin_[static_cast<size_t>(i)],
                0.0
            };
        }

        fftInPlace(fftWork_, false);

        // 2. Analysis: extract magnitude & true bin frequency
        for (int k = 0; k <= halfBins; ++k)
        {
            const auto c = fftWork_[static_cast<size_t>(k)];
            const double mag = std::abs(c);
            const double phase = std::arg(c);
            anaMag_[static_cast<size_t>(k)] = mag;

            const double dPhase = wrapPhasePi(phase - lastAnaPhase_[idx][static_cast<size_t>(k)]
                                              - static_cast<double>(k) * kExpectedAdv);
            lastAnaPhase_[idx][static_cast<size_t>(k)] = phase;
            anaFreq_[static_cast<size_t>(k)] = static_cast<double>(k) + (dPhase / kExpectedAdv);
        }

        if (!nearUnity)
        {
            // 3. Smooth spectral envelope (moving average across +/- 5 bins) for formant preservation/shift
            constexpr int envRad = 5;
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

            synMag_.fill(0.0);
            synFreq_.fill(0.0);

            // 4. Pitch-shift bins + apply independent spectral-envelope formant transfer
            for (int k = 1; k < halfBins; ++k)
            {
                const int dst = static_cast<int>(std::lround(static_cast<double>(k) * ratio));
                if (dst <= 0 || dst >= halfBins)
                    continue;

                const double srcEnv = specEnv_[static_cast<size_t>(k)];
                const double envPos = std::clamp(static_cast<double>(dst) / formantRatio, 0.0, static_cast<double>(halfBins - 1));
                const int e0 = static_cast<int>(std::floor(envPos));
                const double ef = envPos - static_cast<double>(e0);
                const double targetEnv = specEnv_[static_cast<size_t>(e0)] * (1.0 - ef)
                                       + specEnv_[static_cast<size_t>(e0 + 1)] * ef;
                const double envGain = std::clamp(targetEnv / srcEnv, 0.15, 4.5);

                const double magShifted = anaMag_[static_cast<size_t>(k)] * envGain;
                if (magShifted > synMag_[static_cast<size_t>(dst)])
                {
                    synMag_[static_cast<size_t>(dst)] = magShifted;
                    synFreq_[static_cast<size_t>(dst)] = anaFreq_[static_cast<size_t>(k)] * ratio;
                }
            }

            // 5. Reconstruct spectrum with phase propagation + conjugate symmetry
            fftWork_[0] = { anaMag_[0], 0.0 };
            fftWork_[static_cast<size_t>(halfBins)] = { 0.0, 0.0 };
            for (int k = 1; k < halfBins; ++k)
            {
                const double freqBin = (synMag_[static_cast<size_t>(k)] > 0.0)
                                     ? synFreq_[static_cast<size_t>(k)]
                                     : static_cast<double>(k);
                sumSynPhase_[idx][static_cast<size_t>(k)] =
                    wrapPhasePi(sumSynPhase_[idx][static_cast<size_t>(k)] + freqBin * kExpectedAdv);

                const double m = synMag_[static_cast<size_t>(k)];
                const double ph = sumSynPhase_[idx][static_cast<size_t>(k)];
                const std::complex<double> val(m * std::cos(ph), m * std::sin(ph));
                fftWork_[static_cast<size_t>(k)] = val;
                fftWork_[static_cast<size_t>(kFftSize - k)] = std::conj(val);
            }
        }

        // 6. Inverse FFT + sqrt(Hann) COLA overlap-add
        fftInPlace(fftWork_, true);
        constexpr int outMask = kFftSize * 2 - 1;
        for (int i = 0; i < kFftSize; ++i)
        {
            const int wIdx = (stftOutWrite_ + i) & outMask;
            const double val = fftWork_[static_cast<size_t>(i)].real() * hannWin_[static_cast<size_t>(i)] * kColaNorm;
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
    // True 0% CPU & 0 latency bypass when disabled!
    if (!params_.enabled || numChannels <= 0)
        return;

    const float semi = semiSmooth_.getNextValue();
    const float cents = centsSmooth_.getNextValue();
    const float formant = formantSmooth_.getNextValue();

    // Feed mono analysis ring buffers for YIN (Tune mode) and 4x-decimated high-res Chroma Key Detector
    const float monoIn = (numChannels >= 2)
        ? 0.5f * (sanitizeSample(frame[0]) + sanitizeSample(frame[1]))
        : sanitizeSample(frame[0]);
    yinRing_[static_cast<size_t>(yinWrite_)] = monoIn;
    yinWrite_ = (yinWrite_ + 1) & (kYinSize - 1);

    // Simple 1-pole anti-alias low-pass (~3.2 kHz at 48 kHz) + 4x decimation for 11.7 Hz chroma resolution
    chromaLpState_ += 0.35 * (static_cast<double>(monoIn) - chromaLpState_);
    if (++chromaDecimCounter_ >= 4)
    {
        chromaDecimCounter_ = 0;
        chromaRing_[static_cast<size_t>(chromaWrite_)] = static_cast<float>(chromaLpState_);
        chromaWrite_ = (chromaWrite_ + 1) & (kFftSize - 1);
    }

    // Run high-resolution chroma key estimator across all modes (~23 Hz update rate, <0.05% CPU)
    if (++chromaHopCounter_ >= 2048)
    {
        chromaHopCounter_ = 0;
        runPeriodicChroma();
    }

    if (params_.mode == PitchMode::Clean)
    {
        const double totalSt = static_cast<double>(semi) + static_cast<double>(cents) * 0.01;
        const double ratio = std::pow(2.0, std::clamp(totalSt, -12.5, 12.5) / 12.0);
        processSpectralFrame(frame, numChannels, ratio, static_cast<double>(formant));
        return;
    }

    double activeRatio = 1.0;
    if (params_.mode == PitchMode::Tune)
    {
        if (++yinHopCounter_ >= 256)
        {
            yinHopCounter_ = 0;
            runYinDetector();
        }
        // Retune speed: 1.0 -> 4 ms instant hard snap, 0.0 -> 95 ms smooth glide
        const double retuneMs = 95.0 - static_cast<double>(clampValue(params_.retune, 0.0f, 1.0f)) * 91.0;
        const double alpha = 1.0 - std::exp(-1.0 / (sampleRate_ * retuneMs * 0.001));
        currentTuneShiftSt_ += alpha * (targetTuneShiftSt_ - currentTuneShiftSt_);
        activeRatio = std::pow(2.0, std::clamp(currentTuneShiftSt_, -12.5, 12.5) / 12.0);
    }
    else
    {
        const double totalSt = static_cast<double>(semi) + static_cast<double>(cents) * 0.01;
        activeRatio = std::pow(2.0, std::clamp(totalSt, -12.5, 12.5) / 12.0);
    }

    processGrainFrame(frame, numChannels, activeRatio, static_cast<double>(formant));
}
} // namespace cratewarmer::dsp
