#include "dsp/modules/post/GlobalPostStage.h"
#include "dsp/core/Quantizer.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cratewarmer::dsp
{
namespace
{
inline double hannWindow(double phase) noexcept
{
    return 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * phase));
}
} // namespace

void GlobalPostStage::prepare(double sampleRate)
{
    sampleRate_ = std::max(1.0, sampleRate);

    // Pre-allocate circular buffers outside the real-time audio path.
    ghostGrainLen_ = std::max(64, static_cast<int>(sampleRate_ * 0.22));
    ghostBufLen_ = ghostGrainLen_ * 2 + 64;

    subGrainLen_ = std::max(64, static_cast<int>(sampleRate_ * 0.12));
    subBufLen_ = subGrainLen_ * 2 + 64;

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        weightBell_[idx].prepare(sampleRate_);
        tiltLow_[idx].prepare(sampleRate_);
        tiltHigh_[idx].prepare(sampleRate_);
        warmSoftLP_[idx].prepare(sampleRate_);
        ghostLP_[idx].prepare(sampleRate_);
        ghostHP_[idx].prepare(sampleRate_);
        ringLP_[idx].prepare(sampleRate_);
        warpLP_[idx].prepare(sampleRate_);
        subLP_[idx].prepare(sampleRate_);
        dcBlockers_[idx].prepare(sampleRate_);

        ghostBuf_[idx].assign(static_cast<size_t>(ghostBufLen_), 0.0f);
        subBuf_[idx].assign(static_cast<size_t>(subBufLen_), 0.0f);
    }

    texSmooth_.prepare(sampleRate_, 0.015);
    warmSmooth_.prepare(sampleRate_, 0.015);
    crunchSmooth_.prepare(sampleRate_, 0.012);
    ghostSmooth_.prepare(sampleRate_, 0.018);
    ringSmooth_.prepare(sampleRate_, 0.018);
    warpSmooth_.prepare(sampleRate_, 0.018);
    subSmooth_.prepare(sampleRate_, 0.018);
    ringFreqSmooth_.prepare(sampleRate_, 0.025);
    weightSmooth_.prepare(sampleRate_, 0.015);
    toneSmooth_.prepare(sampleRate_, 0.015);

    reset();
}

void GlobalPostStage::reset() noexcept
{
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        weightBell_[idx].reset();
        tiltLow_[idx].reset();
        tiltHigh_[idx].reset();
        warmSoftLP_[idx].reset();
        ghostLP_[idx].reset();
        ghostHP_[idx].reset();
        ringLP_[idx].reset();
        warpLP_[idx].reset();
        subLP_[idx].reset();
        dcBlockers_[idx].reset();

        std::fill(ghostBuf_[idx].begin(), ghostBuf_[idx].end(), 0.0f);
        std::fill(subBuf_[idx].begin(), subBuf_[idx].end(), 0.0f);
        ghostFbState_[idx] = 0.0f;

        warpX1_[idx].fill(0.0);
        warpY1_[idx].fill(0.0);
    }

    ghostWritePos_ = 0;
    ghostPhase_ = 0.0;
    subWritePos_ = 0;
    subPhase_ = 0.0;
    ringPhase_ = 0.0;
    warpLfoPhase_ = 0.0;

    lastSeed_ = params_.seed;
    rngState_ = static_cast<uint64_t>(params_.seed) * 0x517cc1b727220a95ULL + 17ULL;

    const float ghostInit = clampValue(params_.ghost, 0.0f, 1.0f);
    const float ringInit = clampValue(params_.ring, 0.0f, 1.0f);
    const float warpInit = clampValue(params_.warp, 0.0f, 1.0f);
    const float subInit = clampValue(params_.sub, 0.0f, 1.0f);
    const float ringFreqInit = 8.0f * std::pow(110.0f, ringInit);

    texSmooth_.setCurrentAndTargetValue(clampValue(params_.texture, 0.0f, 1.0f));
    warmSmooth_.setCurrentAndTargetValue(clampValue(params_.warmth, 0.0f, 1.0f));
    crunchSmooth_.setCurrentAndTargetValue(clampValue(params_.crunch, 0.0f, 1.0f));
    ghostSmooth_.setCurrentAndTargetValue(ghostInit);
    ringSmooth_.setCurrentAndTargetValue(ringInit);
    warpSmooth_.setCurrentAndTargetValue(warpInit);
    subSmooth_.setCurrentAndTargetValue(subInit);
    ringFreqSmooth_.setCurrentAndTargetValue(ringFreqInit);
    weightSmooth_.setCurrentAndTargetValue(clampValue(params_.weight, 0.0f, 1.0f));
    toneSmooth_.setCurrentAndTargetValue(clampValue(params_.tone, 0.0f, 1.0f));
    filterCounter_ = 0;
    updateFilters();
}

void GlobalPostStage::setParams(const GlobalPostParams& params) noexcept
{
    if (params.seed != lastSeed_)
    {
        lastSeed_ = params.seed;
        rngState_ = static_cast<uint64_t>(params.seed) * 0x517cc1b727220a95ULL + 17ULL;
    }

    params_ = params;
    const float ghostTarget = clampValue(params_.ghost, 0.0f, 1.0f);
    const float ringTarget = clampValue(params_.ring, 0.0f, 1.0f);
    const float warpTarget = clampValue(params_.warp, 0.0f, 1.0f);
    const float subTarget = clampValue(params_.sub, 0.0f, 1.0f);
    const float ringFreqTarget = 8.0f * std::pow(110.0f, ringTarget);

    texSmooth_.setTargetValue(clampValue(params_.texture, 0.0f, 1.0f));
    warmSmooth_.setTargetValue(clampValue(params_.warmth, 0.0f, 1.0f));
    crunchSmooth_.setTargetValue(clampValue(params_.crunch, 0.0f, 1.0f));
    ghostSmooth_.setTargetValue(ghostTarget);
    ringSmooth_.setTargetValue(ringTarget);
    warpSmooth_.setTargetValue(warpTarget);
    subSmooth_.setTargetValue(subTarget);
    ringFreqSmooth_.setTargetValue(ringFreqTarget);
    weightSmooth_.setTargetValue(clampValue(params_.weight, 0.0f, 1.0f));
    toneSmooth_.setTargetValue(clampValue(params_.tone, 0.0f, 1.0f));
}

float GlobalPostStage::readInterpolated(const std::vector<float>& buf,
                                        int bufLen,
                                        int writePos,
                                        double delaySamples) noexcept
{
    if (bufLen <= 2)
        return 0.0f;

    const double clampedDelay = std::clamp(delaySamples, 1.0, static_cast<double>(bufLen - 2));
    double readPos = static_cast<double>(writePos) - clampedDelay;
    while (readPos < 0.0)
        readPos += static_cast<double>(bufLen);

    const int idx0 = static_cast<int>(readPos) % bufLen;
    const int idx1 = (idx0 + 1) % bufLen;
    const float frac = static_cast<float>(readPos - std::floor(readPos));
    const float s0 = buf[static_cast<size_t>(idx0)];
    const float s1 = buf[static_cast<size_t>(idx1)];
    return s0 + frac * (s1 - s0);
}

void GlobalPostStage::updateFilters() noexcept
{
    const double weight = static_cast<double>(weightSmooth_.getCurrentValue());
    const double warm = static_cast<double>(warmSmooth_.getCurrentValue());
    const double ghost = static_cast<double>(ghostSmooth_.getCurrentValue());
    const double ring = static_cast<double>(ringSmooth_.getCurrentValue());
    const double warp = static_cast<double>(warpSmooth_.getCurrentValue());
    const double sub = static_cast<double>(subSmooth_.getCurrentValue());
    const double texTilt = (static_cast<double>(texSmooth_.getCurrentValue()) - 0.5) * 2.0;  // -1..+1
    const double toneTilt = (static_cast<double>(toneSmooth_.getCurrentValue()) - 0.5) * 2.0; // -1..+1

    const double weightDb = weight * 5.2;
    const double lowTiltDb = (-toneTilt * 4.5) + (-std::min(0.0, texTilt) * 2.0);
    const double highTiltDb = (toneTilt * 5.0) - (warm * 2.0);

    const double maxFc = 0.45 * sampleRate_;
    const double softAmount = std::clamp(warm * 0.72 + std::max(0.0, -texTilt) * 0.35, 0.0, 1.0);
    const double softCutoff = maxFc * std::pow(6800.0 / std::max(6800.0, maxFc), softAmount);

    const double ghostCutoff = std::clamp(4800.0 - ghost * 1500.0, 280.0, maxFc);
    const double ringCutoff = std::clamp(6200.0 - ring * 1800.0, 280.0, maxFc);
    const double warpCutoff = std::clamp(8400.0 - warp * 3400.0, 280.0, maxFc);
    const double subCutoff = std::clamp(1250.0 - sub * 520.0, 220.0, maxFc);

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        weightBell_[idx].setPeakingEQ(68.0, 0.92, weightDb);
        tiltLow_[idx].setLowShelf(220.0, lowTiltDb, 0.72);
        tiltHigh_[idx].setHighShelf(3200.0, highTiltDb, 0.72);
        warmSoftLP_[idx].setCutoffHz(softCutoff);
        ghostLP_[idx].setCutoffHz(ghostCutoff);
        ghostHP_[idx].setCutoffHz(140.0);
        ringLP_[idx].setCutoffHz(ringCutoff);
        warpLP_[idx].setCutoffHz(warpCutoff);
        subLP_[idx].setCutoffHz(subCutoff);
    }
}

void GlobalPostStage::processFrame(std::array<float, 2>& frame, int numChannels) noexcept
{
    const float tex = texSmooth_.getNextValue();
    const float warm = warmSmooth_.getNextValue();
    const float crunch = crunchSmooth_.getNextValue();
    const float ghost = ghostSmooth_.getNextValue();
    const float ring = ringSmooth_.getNextValue();
    const float warp = warpSmooth_.getNextValue();
    const float sub = subSmooth_.getNextValue();
    const float ringFreq = ringFreqSmooth_.getNextValue();
    const float weight = weightSmooth_.getNextValue();
    const float tone = toneSmooth_.getNextValue();

    const int channels = std::min(numChannels, kMaxChannels);

    // Keep circular buffers warm with live audio even when idle so GHOST and SUB
    // enter smoothly with zero stale audio bursts (does not alter output when neutral).
    const double fbGain = (ghost > 1.0e-4f) ? static_cast<double>(ghost) * 0.24 : 0.0;
    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        const float cleanIn = sanitizeSample(frame[idx]);
        const float ghostIn = sanitizeSample(cleanIn + static_cast<float>(fbGain) * ghostFbState_[idx]);
        ghostBuf_[idx][static_cast<size_t>(ghostWritePos_)] = ghostIn;
        subBuf_[idx][static_cast<size_t>(subWritePos_)] = cleanIn;
    }
    if (channels == 1)
    {
        ghostBuf_[1][static_cast<size_t>(ghostWritePos_)] = ghostBuf_[0][static_cast<size_t>(ghostWritePos_)];
        subBuf_[1][static_cast<size_t>(subWritePos_)] = subBuf_[0][static_cast<size_t>(subWritePos_)];
    }

    // Advance mono-linked phase cursors cleanly.
    const double ghostPhaseA = ghostPhase_;
    const double ghostPhaseB = (ghostPhase_ + 0.5 >= 1.0) ? (ghostPhase_ - 0.5) : (ghostPhase_ + 0.5);
    const double ghostDelayA = 4.0 + 2.0 * ghostPhaseA * static_cast<double>(ghostGrainLen_);
    const double ghostDelayB = 4.0 + 2.0 * ghostPhaseB * static_cast<double>(ghostGrainLen_);
    const double ghostWinA = hannWindow(ghostPhaseA);
    const double ghostWinB = hannWindow(ghostPhaseB);

    const double subPhaseA = subPhase_;
    const double subPhaseB = (subPhase_ + 0.5 >= 1.0) ? (subPhase_ - 0.5) : (subPhase_ + 0.5);
    const double subDelayA = 4.0 + subPhaseA * static_cast<double>(subGrainLen_);
    const double subDelayB = 4.0 + subPhaseB * static_cast<double>(subGrainLen_);
    const double subWinA = hannWindow(subPhaseA);
    const double subWinB = hannWindow(subPhaseB);

    // Advance ring modulator & warp LFO (strictly mono-linked!).
    const double ringModVal = std::sin(2.0 * std::numbers::pi * ringPhase_);
    const double warpLfoVal = std::sin(2.0 * std::numbers::pi * warpLfoPhase_);

    ghostWritePos_ = (ghostWritePos_ + 1) % ghostBufLen_;
    ghostPhase_ += 1.0 / static_cast<double>(ghostGrainLen_);
    if (ghostPhase_ >= 1.0) ghostPhase_ -= 1.0;

    subWritePos_ = (subWritePos_ + 1) % subBufLen_;
    subPhase_ += 0.5 / static_cast<double>(subGrainLen_);
    if (subPhase_ >= 1.0) subPhase_ -= 1.0;

    ringPhase_ += static_cast<double>(ringFreq) / sampleRate_;
    if (ringPhase_ >= 1.0) ringPhase_ -= 1.0;

    warpLfoPhase_ += (0.35 + static_cast<double>(warp) * 0.65) / sampleRate_;
    if (warpLfoPhase_ >= 1.0) warpLfoPhase_ -= 1.0;

    const bool isNeutral = (std::abs(tex - 0.5f) < 1.0e-4f)
                        && (warm < 1.0e-4f)
                        && (crunch < 1.0e-4f)
                        && (ghost < 1.0e-4f)
                        && (ring < 1.0e-4f)
                        && (warp < 1.0e-4f)
                        && (sub < 1.0e-4f)
                        && (weight < 1.0e-4f)
                        && (std::abs(tone - 0.5f) < 1.0e-4f);
    if (isNeutral)
    {
        ghostFbState_.fill(0.0f);
        return;
    }

    if ((filterCounter_++ & 7) == 0)
        updateFilters();

    const double texSigned = (static_cast<double>(tex) - 0.5) * 2.0; // -1 (Warm) .. +1 (Grit)
    const double gritAmt = std::max(0.0, texSigned);

    const double warmDrive = 1.0 + static_cast<double>(warm) * 2.0 + std::max(0.0, -texSigned) * 0.8;
    const double crunchDrive = 1.0 + static_cast<double>(crunch) * 4.5 + gritAmt * 2.4;

    // Precompute warp allpass coefficient (mono-linked, unconditionally stable |a| < 0.85).
    const double warpD = static_cast<double>(warp);
    const double warpCoeff = std::clamp(0.28 + warpD * 0.42 + warpLfoVal * (0.12 * warpD), -0.82, 0.82);

    const bool anyStackFx = (ghost > 1.0e-4f) || (ring > 1.0e-4f) || (warp > 1.0e-4f) || (sub > 1.0e-4f);

    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        double s = static_cast<double>(sanitizeSample(frame[idx]));

        // 1. Warmth (signal-gated even-harmonic bloom + gentle HF softening)
        if (warm > 1.0e-4f || texSigned < -1.0e-4)
        {
            const double bias = (static_cast<double>(warm) * 0.14) * std::tanh(std::abs(s) * 8.0);
            const double wSat = (std::tanh((s * warmDrive + bias) * 0.9) - std::tanh(bias * 0.9))
                              / std::max(0.8, std::tanh(warmDrive * 0.9));
            const double blend = std::clamp(static_cast<double>(warm) * 0.7 + std::max(0.0, -texSigned) * 0.35, 0.0, 1.0);
            s += blend * (wSat - s);
            s = warmSoftLP_[idx].processLowPass(s);
        }

        // 2. Crunch + Grit side of Texture (tight harmonic bite + light digital step edge)
        if (crunch > 1.0e-4f || gritAmt > 1.0e-4)
        {
            const double amt = std::clamp(static_cast<double>(crunch) + gritAmt * 0.55, 0.0, 1.0);
            const double bits = 16.0 - amt * 8.5; // 16 bit -> ~7.5 bit at full crunch
            const float q = quantizeLinear(static_cast<float>(s), static_cast<float>(bits),
                                           QuantizationMode::Classic, rngState_);
            const double driven = std::tanh(static_cast<double>(q) * crunchDrive)
                                / std::max(0.85, std::tanh(crunchDrive * 0.85));
            s += amt * 0.68 * (driven - s);
        }

        // 3A. WARP — 4-stage liquid allpass disperser + smooth sinusoidal wavefolder
        if (warp > 1.0e-4f)
        {
            double disp = s;
            for (int st = 0; st < kWarpStages; ++st)
            {
                const double x1 = warpX1_[idx][static_cast<size_t>(st)];
                const double y1 = warpY1_[idx][static_cast<size_t>(st)];
                const double y = warpCoeff * (disp - y1) + x1;
                warpX1_[idx][static_cast<size_t>(st)] = disp;
                warpY1_[idx][static_cast<size_t>(st)] = y;
                disp = y;
            }
            const double foldDrive = 1.0 + warpD * 2.4;
            const double folded = std::sin(disp * foldDrive * 1.10)
                                * (0.72 / std::max(0.72, std::tanh(foldDrive * 0.68)));
            const double wet = warpLP_[idx].processLowPass(0.35 * disp + 0.65 * folded);
            const double blend = warpD * 0.78;
            s += blend * (wet - s);
        }

        // 3B. RING — warm sine ring-mod (slow dusty AM throb -> hollow Rhodes -> sci-fi bell)
        if (ring > 1.0e-4f)
        {
            const double ringD = static_cast<double>(ring);
            double rm = s * ringModVal * 1.35;
            rm = std::tanh(rm * 1.25);
            const double wet = ringLP_[idx].processLowPass(rm);
            const double blend = std::clamp(std::sqrt(ringD) * 0.68, 0.0, 0.68);
            s += blend * (wet - s);
        }

        // 3C. SUB — continuous -1 octave dark vinyl sub-ghost underneath live audio
        if (sub > 1.0e-4f)
        {
            const double subD = static_cast<double>(sub);
            const double subA = static_cast<double>(readInterpolated(subBuf_[idx], subBufLen_, subWritePos_, subDelayA));
            const double subB = static_cast<double>(readInterpolated(subBuf_[idx], subBufLen_, subWritePos_, subDelayB));
            double subSig = subA * subWinA + subB * subWinB;
            subSig = subLP_[idx].processLowPass(subSig);
            subSig = std::tanh(subSig * 1.55) * 0.85;
            s += subD * 0.78 * (subSig * 1.05);
        }

        // 3D. GHOST — crossfaded micro-reverse swells blended underneath live chop
        if (ghost > 1.0e-4f)
        {
            const double ghostD = static_cast<double>(ghost);
            const double revA = static_cast<double>(readInterpolated(ghostBuf_[idx], ghostBufLen_, ghostWritePos_, ghostDelayA));
            const double revB = static_cast<double>(readInterpolated(ghostBuf_[idx], ghostBufLen_, ghostWritePos_, ghostDelayB));
            double rev = revA * ghostWinA + revB * ghostWinB;
            rev = ghostHP_[idx].processHighPass(rev);
            rev = ghostLP_[idx].processLowPass(rev);
            rev = std::tanh(rev * 1.15);
            ghostFbState_[idx] = sanitizeSample(static_cast<float>(rev));

            s += ghostD * 0.72 * (rev * 0.95);
        }
        else
        {
            ghostFbState_[idx] = 0.0f;
        }

        // Soft headroom safeguard when multiple additive FX (GHOST + SUB + WEIGHT) are stacked
        if (anyStackFx && std::abs(s) > 0.92)
            s = 1.25 * std::tanh(s / 1.25);

        // 4. Weight (punchy ~68 Hz bump) & Tone (smooth dark<->bright tilt)
        if (weight > 1.0e-4f)
            s = weightBell_[idx].process(s);
        if (std::abs(tone - 0.5f) > 1.0e-4f || std::abs(texSigned) > 1.0e-4)
            s = tiltHigh_[idx].process(tiltLow_[idx].process(s));

        frame[idx] = sanitizeSample(static_cast<float>(dcBlockers_[idx].process(s)));
    }
}
} // namespace cratewarmer::dsp
