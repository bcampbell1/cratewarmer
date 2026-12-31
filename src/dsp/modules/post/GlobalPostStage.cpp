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

template <typename ShapeFn>
inline double runStageOversampled(HqMode mode,
                                  Oversampler2x& os2,
                                  Oversampler4x& os4,
                                  double x,
                                  ShapeFn&& shapeFn) noexcept
{
    switch (mode)
    {
        case HqMode::Hq2x:
        {
            double u0 = 0.0;
            double u1 = 0.0;
            os2.upsample(x, u0, u1);
            return os2.downsample(shapeFn(u0, 0), shapeFn(u1, 1));
        }
        case HqMode::Hq4x:
        {
            std::array<double, 4> u{};
            os4.upsample(x, u);
            for (int k = 0; k < 4; ++k)
                u[static_cast<size_t>(k)] = shapeFn(u[static_cast<size_t>(k)], k);
            return os4.downsample(u);
        }
        case HqMode::Off1x:
        default:
            return shapeFn(x, 0);
    }
}
} // namespace

void GlobalPostStage::prepare(double sampleRate)
{
    sampleRate_ = std::max(1.0, sampleRate);

    // Pre-allocate circular buffers outside the real-time audio path (up to 2.4 s grain for slow 1/2 sync).
    maxGhostGrainLen_ = std::max(64, static_cast<int>(std::ceil(sampleRate_ * 2.40)));
    ghostGrainLen_ = std::clamp(static_cast<int>(sampleRate_ * 0.22), 64, maxGhostGrainLen_);
    targetGhostGrainLen_ = ghostGrainLen_;
    ghostBufLen_ = maxGhostGrainLen_ * 2 + 64;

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
        warmOs2_[idx].reset();
        warmOs4_[idx].reset();
        crunchOs2_[idx].reset();
        crunchOs4_[idx].reset();
        warpOs2_[idx].reset();
        warpOs4_[idx].reset();
        ringOs2_[idx].reset();
        ringOs4_[idx].reset();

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

    if (params.hqMode != params_.hqMode)
    {
        for (int ch = 0; ch < kMaxChannels; ++ch)
        {
            const size_t idx = static_cast<size_t>(ch);
            warmOs2_[idx].reset();
            warmOs4_[idx].reset();
            crunchOs2_[idx].reset();
            crunchOs4_[idx].reset();
            warpOs2_[idx].reset();
            warpOs4_[idx].reset();
            ringOs2_[idx].reset();
            ringOs4_[idx].reset();
        }
    }

    params_ = params;

    // Compute target GHOST reverse grain length (exact free ms 40..1000 ms or host-BPM musical division).
    const double clampedBpm = std::clamp(params_.hostBpm, 40.0, 240.0);
    const double beatSec = 60.0 / clampedBpm;
    double grainSec = std::clamp(static_cast<double>(params_.fxFreeMs), 40.0, 1000.0) * 0.001;
    switch (params_.syncMode)
    {
        case FxSyncMode::Div1_16: grainSec = beatSec * 0.25; break;
        case FxSyncMode::Div1_8:  grainSec = beatSec * 0.50; break;
        case FxSyncMode::Div1_8D: grainSec = beatSec * 0.75; break;
        case FxSyncMode::Div1_4:  grainSec = beatSec * 1.00; break;
        case FxSyncMode::Div1_2:  grainSec = beatSec * 2.00; break;
        case FxSyncMode::Free:
        default: break;
    }
    targetGhostGrainLen_ = std::clamp(static_cast<int>(std::lround(sampleRate_ * grainSec)), 64, maxGhostGrainLen_);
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
    const double lowTiltDb = (-toneTilt * 4.5) + (-std::min(0.0, texTilt) * 1.5);
    // Keep warmth open & silky instead of double-cutting highs (let TONE tilt govern brightness).
    const double highTiltDb = toneTilt * 5.5;

    const double maxFc = 0.45 * sampleRate_;
    const double softAmount = std::clamp(warm * 0.55 + std::max(0.0, -texTilt) * 0.30, 0.0, 1.0);
    const double softCutoff = maxFc * std::pow(11500.0 / std::max(11500.0, maxFc), softAmount);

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

    // Advance ring modulator (strictly mono-linked, sub-sample accurate at 1x/2x/4x!) & warp LFO.
    const int osSteps = (params_.hqMode == HqMode::Hq4x) ? 4 : (params_.hqMode == HqMode::Hq2x ? 2 : 1);
    std::array<double, 4> ringModSub{ 0.0, 0.0, 0.0, 0.0 };
    const double ringStep = static_cast<double>(ringFreq) / (sampleRate_ * static_cast<double>(osSteps));
    for (int k = 0; k < osSteps; ++k)
    {
        ringModSub[static_cast<size_t>(k)] = std::sin(2.0 * std::numbers::pi * ringPhase_);
        ringPhase_ += ringStep;
        if (ringPhase_ >= 1.0) ringPhase_ -= 1.0;
    }
    const double warpLfoVal = std::sin(2.0 * std::numbers::pi * warpLfoPhase_);

    ghostWritePos_ = (ghostWritePos_ + 1) % ghostBufLen_;
    ghostPhase_ += 1.0 / static_cast<double>(ghostGrainLen_);
    if (ghostPhase_ >= 1.0)
    {
        ghostPhase_ -= 1.0;
        ghostGrainLen_ = targetGhostGrainLen_; // Apply tempo/division updates click-free at Hann zero crossing!
    }
    else if (ghost <= 1.0e-4f)
    {
        ghostGrainLen_ = targetGhostGrainLen_;
    }

    subWritePos_ = (subWritePos_ + 1) % subBufLen_;
    subPhase_ += 0.5 / static_cast<double>(subGrainLen_);
    if (subPhase_ >= 1.0) subPhase_ -= 1.0;

    const double freeMsClamped = std::clamp(static_cast<double>(params_.fxFreeMs), 40.0, 1000.0);
    double warpLfoHz = std::clamp(150.0 / freeMsClamped, 0.15, 3.0);
    if (params_.syncMode != FxSyncMode::Free)
    {
        const double clampedBpm = std::clamp(params_.hostBpm, 40.0, 240.0);
        const double beatsPerCycle = (params_.syncMode == FxSyncMode::Div1_16) ? 1.0
                                   : (params_.syncMode == FxSyncMode::Div1_8)  ? 2.0
                                   : (params_.syncMode == FxSyncMode::Div1_8D) ? 3.0
                                   : (params_.syncMode == FxSyncMode::Div1_4)  ? 4.0
                                                                               : 8.0;
        warpLfoHz = (clampedBpm / 60.0) / beatsPerCycle;
    }
    warpLfoPhase_ += warpLfoHz / sampleRate_;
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

    // Mild loudness compensation for WEIGHT boost so adding low-end body stays balanced.
    const double weightComp = (weight > 1.0e-4f) ? std::pow(10.0, -static_cast<double>(weight) * 0.11) : 1.0;

    for (int ch = 0; ch < channels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        double s = static_cast<double>(sanitizeSample(frame[idx]));

        // 1. Warmth (signal-gated even-harmonic bloom + silky HF softening, oversampled in HQ)
        if (warm > 1.0e-4f || texSigned < -1.0e-4)
        {
            const double normWarm = std::max(0.85, std::tanh(warmDrive * 0.9));
            const double wSat = runStageOversampled(params_.hqMode, warmOs2_[idx], warmOs4_[idx], s,
                [&](double u, int) noexcept {
                    const double bias = (static_cast<double>(warm) * 0.14) * std::tanh(std::abs(u) * 8.0);
                    return (std::tanh((u * warmDrive + bias) * 0.9) - std::tanh(bias * 0.9)) / normWarm;
                });
            const double blend = std::clamp(static_cast<double>(warm) * 0.7 + std::max(0.0, -texSigned) * 0.35, 0.0, 1.0);
            s += blend * (wSat * 0.92 - s);
            s = warmSoftLP_[idx].processLowPass(s);
        }

        // 2. Crunch + Grit side of Texture (tight harmonic bite + light digital step edge, oversampled in HQ)
        if (crunch > 1.0e-4f || gritAmt > 1.0e-4)
        {
            const double amt = std::clamp(static_cast<double>(crunch) + gritAmt * 0.55, 0.0, 1.0);
            const double bits = 16.0 - amt * 8.5; // 16 bit -> ~7.5 bit at full crunch
            const double normCrunch = std::max(0.90, std::tanh(crunchDrive * 0.85));
            const double driven = runStageOversampled(params_.hqMode, crunchOs2_[idx], crunchOs4_[idx], s,
                [&](double u, int) noexcept {
                    const float q = quantizeLinear(static_cast<float>(u), static_cast<float>(bits),
                                                   QuantizationMode::Classic, rngState_);
                    return std::tanh(static_cast<double>(q) * crunchDrive) / normCrunch;
                });
            s += amt * 0.65 * (driven * 0.90 - s);
        }

        // 3A. WARP — 4-stage liquid allpass disperser + smooth sinusoidal wavefolder (oversampled in HQ)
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
            const double foldScale = 0.72 / std::max(0.72, std::tanh(foldDrive * 0.68));
            const double folded = runStageOversampled(params_.hqMode, warpOs2_[idx], warpOs4_[idx], disp,
                [&](double u, int) noexcept {
                    return std::sin(u * foldDrive * 1.10) * foldScale;
                });
            const double wet = warpLP_[idx].processLowPass(0.35 * disp + 0.65 * folded);
            const double blend = warpD * 0.78;
            s += blend * (wet - s);
        }

        // 3B. RING — warm sine ring-mod (slow dusty AM throb -> hollow Rhodes -> sci-fi bell, oversampled in HQ)
        if (ring > 1.0e-4f)
        {
            const double ringD = static_cast<double>(ring);
            const double rm = runStageOversampled(params_.hqMode, ringOs2_[idx], ringOs4_[idx], s,
                [&](double u, int k) noexcept {
                    return std::tanh(u * ringModSub[static_cast<size_t>(k)] * 1.25 * 1.20);
                });
            const double wet = ringLP_[idx].processLowPass(rm);
            const double blend = std::clamp(std::sqrt(ringD) * 0.68, 0.0, 0.68);
            s += blend * (wet - s);
        }

        // 3C. SUB — continuous -1 octave dark vinyl sub-ghost (level-balanced blend)
        if (sub > 1.0e-4f)
        {
            const double subD = static_cast<double>(sub);
            const double subA = static_cast<double>(readInterpolated(subBuf_[idx], subBufLen_, subWritePos_, subDelayA));
            const double subB = static_cast<double>(readInterpolated(subBuf_[idx], subBufLen_, subWritePos_, subDelayB));
            double subSig = subA * subWinA + subB * subWinB;
            subSig = subLP_[idx].processLowPass(subSig);
            subSig = std::tanh(subSig * 1.45) * 0.82;
            s = s * (1.0 - 0.24 * subD) + subD * 0.68 * subSig;
        }

        // 3D. GHOST — crossfaded micro-reverse swells (level-balanced blend)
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

            s = s * (1.0 - 0.20 * ghostD) + ghostD * 0.62 * rev;
        }
        else
        {
            ghostFbState_[idx] = 0.0f;
        }

        // 4. Weight (punchy ~68 Hz bump with trim compensation) & Tone (smooth dark<->bright tilt)
        if (weight > 1.0e-4f)
            s = weightBell_[idx].process(s) * weightComp;
        if (std::abs(tone - 0.5f) > 1.0e-4f || std::abs(texSigned) > 1.0e-4)
            s = tiltHigh_[idx].process(tiltLow_[idx].process(s));

        frame[idx] = sanitizeSample(static_cast<float>(dcBlockers_[idx].process(s)));
    }
}
} // namespace cratewarmer::dsp
