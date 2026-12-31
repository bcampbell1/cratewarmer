#include "dsp/engine/CratewarmerEngine.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cratewarmer::dsp
{
namespace
{
std::array<int, 6> resolveOrder(const CratewarmerEngine::Params& p) noexcept
{
    if (p.routing == RoutingConfig::Custom && isValidModuleOrder(p.customOrder))
        return p.customOrder;
    return getPresetRoutingOrder(p.routing);
}

int nextPowerOfTwo(int v) noexcept
{
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}

inline double applySoftClipSample(double x, double& clipAccum) noexcept
{
    constexpr double kClipKnee = 0.7943282347;    // -2.0 dBFS (transparent below knee!)
    constexpr double kClipCeiling = 0.9660508790; // -0.3 dBFS
    constexpr double kClipRange = kClipCeiling - kClipKnee;
    const double absX = std::abs(x);
    if (absX > kClipKnee)
    {
        const double over = (absX - kClipKnee) / kClipRange;
        const double shaped = kClipKnee + kClipRange * std::tanh(over);
        clipAccum = std::max(clipAccum, std::clamp((absX - shaped) * 4.0, 0.0, 1.0));
        return std::copysign(shaped, x);
    }
    return x;
}
} // namespace

void CratewarmerEngine::prepare(double sampleRate, int maxBlockSize, int maxChannels)
{
    sampleRate_ = std::max(1.0, sampleRate);
    maxBlockSize_ = std::max(0, maxBlockSize);
    maxChannels_ = std::clamp(maxChannels, 0, 2);

    inputGainSmoother_.prepare(sampleRate_, kGainSmoothSeconds);
    outputGainSmoother_.prepare(sampleRate_, kGainSmoothSeconds);
    mixSmoother_.prepare(sampleRate_, kMixSmoothSeconds);
    activeSmoother_.prepare(sampleRate_, kBypassSmoothSeconds);
    routingFadeSmoother_.prepare(sampleRate_, 0.004);

    vuCoeff_ = std::exp(-1.0 / (sampleRate_ * 0.165));
    peakDecayCoeff_ = std::exp(-1.0 / (sampleRate_ * 0.180));
    rmsCoeff_ = std::exp(-1.0 / (sampleRate_ * 0.300));
    autoGainEnvCoeff_ = std::exp(-1.0 / (sampleRate_ * 0.320));
    autoGainSmoothCoeff_ = std::exp(-1.0 / (sampleRate_ * 0.250));
    clipDecayCoeff_ = std::exp(-1.0 / (sampleRate_ * 0.160));

    tape_.prepare(sampleRate_);
    sampler_.prepare(sampleRate_);
    saturation_.prepare(sampleRate_);
    tone_.prepare(sampleRate_);
    dynamics_.prepare(sampleRate_);
    movement_.prepare(sampleRate_);
    pitchTune_.prepare(sampleRate_);
    globalPost_.prepare(sampleRate_);
    sideBassHpf1_.prepare(sampleRate_);
    sideBassHpf2_.prepare(sampleRate_);
    sideBassHpf1_.setCutoffHz(140.0);
    sideBassHpf2_.setCutoffHz(140.0);

    // Pre-allocate dry-path alignment ring buffer (covers Movement + PitchTune latency up to 192 kHz, zero RT allocs).
    const int minDrySamples = static_cast<int>(std::ceil(sampleRate_ * 0.080)) + PitchTuneModule::kFftSize + 64;
    const int dryBufSize = nextPowerOfTwo(std::max(2048, minDrySamples));
    dryDelayMask_ = dryBufSize - 1;
    for (size_t ch = 0; ch < 2; ++ch)
        dryDelayBuf_[ch].assign(static_cast<size_t>(dryBufSize), 0.0f);

    prepared_ = true;
    reset();
}

void CratewarmerEngine::reset() noexcept
{
    const float clampedIn = clampValue(currentParams_.inputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedOut = clampValue(currentParams_.outputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedMix = clampValue(currentParams_.mix, 0.0f, 1.0f);
    const float activeTarget = currentParams_.bypassed ? 0.0f : 1.0f;

    inputGainSmoother_.setCurrentAndTargetValue(dbToLinear(clampedIn));
    outputGainSmoother_.setCurrentAndTargetValue(dbToLinear(clampedOut));
    mixSmoother_.setCurrentAndTargetValue(clampedMix);
    activeSmoother_.setCurrentAndTargetValue(activeTarget);
    routingFadeSmoother_.setCurrentAndTargetValue(1.0f);

    activeOrder_ = resolveOrder(currentParams_);
    pendingOrder_ = activeOrder_;
    routingTransitionActive_ = false;

    vuStateL_ = vuStateR_ = 0.0;
    peakStateL_ = peakStateR_ = 0.0;
    rmsPowerL_ = rmsPowerR_ = 0.0;
    inPowerState_ = wetPowerState_ = 0.0;
    autoGainLinear_ = 1.0;
    clipState_ = 0.0;
    satEnvState_ = 0.0;
    tapeEnvState_ = 0.0;
    samplerWaveRing_.fill(0.0f);
    toneSpecRing_.fill(0.0f);
    samplerWaveWrite_.store(0U, std::memory_order_relaxed);
    toneSpecWrite_.store(0U, std::memory_order_relaxed);
    peakL_.store(0.0f, std::memory_order_relaxed);
    peakR_.store(0.0f, std::memory_order_relaxed);
    rmsL_.store(0.0f, std::memory_order_relaxed);
    rmsR_.store(0.0f, std::memory_order_relaxed);
    vuL_.store(0.0f, std::memory_order_relaxed);
    vuR_.store(0.0f, std::memory_order_relaxed);
    autoGainDb_.store(0.0f, std::memory_order_relaxed);
    clipAmount_.store(0.0f, std::memory_order_relaxed);
    satLevel_.store(0.0f, std::memory_order_relaxed);
    tapeLevel_.store(0.0f, std::memory_order_relaxed);

    tape_.reset();
    sampler_.reset();
    saturation_.reset();
    tone_.reset();
    dynamics_.reset();
    movement_.reset();
    pitchTune_.reset();
    globalPost_.reset();
    sideBassHpf1_.reset();
    sideBassHpf2_.reset();
    for (size_t ch = 0; ch < 2; ++ch)
    {
        clipOs2_[ch].reset();
        clipOs4_[ch].reset();
        std::fill(dryDelayBuf_[ch].begin(), dryDelayBuf_[ch].end(), 0.0f);
    }
    dryWritePos_ = 0;
}

void CratewarmerEngine::setParams(const Params& params) noexcept
{
    if (params.hqMode != currentParams_.hqMode)
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            clipOs2_[ch].reset();
            clipOs4_[ch].reset();
        }
    }

    currentParams_ = params;

    const auto desiredOrder = resolveOrder(params);
    if (desiredOrder != activeOrder_)
    {
        pendingOrder_ = desiredOrder;
        if (!routingTransitionActive_)
        {
            routingTransitionActive_ = true;
            routingFadeSmoother_.setTargetValue(0.0f);
        }
    }

    const float clampedIn = clampValue(params.inputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedOut = clampValue(params.outputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedMix = clampValue(params.mix, 0.0f, 1.0f);
    const float activeTarget = params.bypassed ? 0.0f : 1.0f;

    inputGainSmoother_.setTargetValue(dbToLinear(clampedIn));
    outputGainSmoother_.setTargetValue(dbToLinear(clampedOut));
    mixSmoother_.setTargetValue(clampedMix);
    activeSmoother_.setTargetValue(activeTarget);

    // Module parameters are passed cleanly & independently (no hidden coupling to macros!).
    tape_.setParams(params.tape);
    sampler_.setParams(params.sampler);
    auto satParams = params.saturation;
    satParams.hqMode = params.hqMode;
    saturation_.setParams(satParams);
    tone_.setParams(params.tone);
    auto dynParams = params.dynamics;
    dynParams.hqMode = params.hqMode;
    dynamics_.setParams(dynParams);
    movement_.setParams(params.movement);
    pitchTune_.setParams(params.pitchTune);

    GlobalPostParams post;
    post.texture = params.macros.texture;
    post.warmth = params.macros.warmth;
    post.crunch = params.macros.crunch;
    post.ghost = params.macros.ghost;
    post.ring = params.macros.ring;
    post.warp = params.macros.warp;
    post.sub = params.macros.sub;
    post.weight = params.macros.weight;
    post.tone = params.macros.tone;
    post.seed = params.movement.seed;
    post.hqMode = params.hqMode;
    post.syncMode = params.fxSync;
    post.fxFreeMs = params.fxFreeMs;
    post.hostBpm = params.hostBpm;
    globalPost_.setParams(post);
}

void CratewarmerEngine::copySamplerWaveform(std::array<float, kScopeSize>& out) const noexcept
{
    const uint32_t w = samplerWaveWrite_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < kScopeSize; ++i)
        out[i] = samplerWaveRing_[(w + i) & (kScopeSize - 1)];
}

void CratewarmerEngine::copyToneSpectrumBuffer(std::array<float, kSpecSize>& out) const noexcept
{
    const uint32_t w = toneSpecWrite_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < kSpecSize; ++i)
        out[i] = toneSpecRing_[(w + i) & (kSpecSize - 1)];
}

void CratewarmerEngine::processSlot(ModuleSlot slot,
                                    std::array<float, 2>& frame,
                                    int numChannels,
                                    const float* const* sidechainData,
                                    int sidechainChannels,
                                    int sampleIndex) noexcept
{
    switch (slot)
    {
        case ModuleSlot::Tape:
        {
            double peak = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float out = tape_.processSample(ch, frame[static_cast<size_t>(ch)]);
                frame[static_cast<size_t>(ch)] = out;
                peak = std::max(peak, std::abs(static_cast<double>(out)));
            }
            tapeEnvState_ = std::max(peak, tapeEnvState_ * peakDecayCoeff_);
            break;
        }
        case ModuleSlot::Sampler:
        {
            sampler_.setClockJitterRatio(currentParams_.movement.enabled
                                             ? movement_.getClockJitterRatio()
                                             : 0.0f);
            for (int ch = 0; ch < numChannels; ++ch)
                frame[static_cast<size_t>(ch)] = sampler_.processSample(ch, frame[static_cast<size_t>(ch)]);

            const float mono = (numChannels == 2) ? 0.5f * (frame[0] + frame[1]) : frame[0];
            const uint32_t w = samplerWaveWrite_.load(std::memory_order_relaxed);
            samplerWaveRing_[w & (kScopeSize - 1)] = mono;
            samplerWaveWrite_.store(w + 1U, std::memory_order_relaxed);
            break;
        }
        case ModuleSlot::Saturation:
        {
            double peak = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float out = saturation_.processSample(ch, frame[static_cast<size_t>(ch)]);
                frame[static_cast<size_t>(ch)] = out;
                peak = std::max(peak, std::abs(static_cast<double>(out)));
            }
            satEnvState_ = std::max(peak, satEnvState_ * peakDecayCoeff_);
            break;
        }
        case ModuleSlot::Tone:
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const size_t idx = static_cast<size_t>(ch);
                if (!tonePreRan_)
                    frame[idx] = tone_.processPre(ch, frame[idx]);
                frame[idx] = tone_.processPost(ch, frame[idx]);
            }
            break;
        case ModuleSlot::Dynamics:
        {
            float* ptrs[2] = { &frame[0], &frame[1] };
            const float* scSamplePtrs[2] = {
                (sidechainData != nullptr && sidechainChannels > 0 && sidechainData[0] != nullptr) ? &sidechainData[0][sampleIndex] : nullptr,
                (sidechainData != nullptr && sidechainChannels > 1 && sidechainData[1] != nullptr) ? &sidechainData[1][sampleIndex] : nullptr
            };
            dynamics_.processFrame(ptrs, numChannels, 0,
                                   (sidechainChannels > 0 ? scSamplePtrs : nullptr),
                                   sidechainChannels);
            break;
        }
        case ModuleSlot::Movement:
        {
            float* ptrs[2] = { &frame[0], &frame[1] };
            movement_.processFrame(ptrs, numChannels, 0);
            break;
        }
    }
}

void CratewarmerEngine::process(float* const* channelData,
                                int numChannels,
                                int numSamples,
                                const float* const* sidechainData,
                                int sidechainChannels) noexcept
{
    if (!prepared_ || channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    const int channelsToProcess = std::min(numChannels, maxChannels_);

    const bool anyProcessingActive =
        currentParams_.pitchTune.enabled
        || currentParams_.tape.enabled || currentParams_.sampler.enabled
        || currentParams_.saturation.enabled || currentParams_.tone.enabled
        || currentParams_.dynamics.enabled || currentParams_.movement.enabled
        || std::abs(currentParams_.macros.texture - 0.5f) > 1.0e-4f
        || currentParams_.macros.warmth > 1.0e-4f
        || currentParams_.macros.crunch > 1.0e-4f
        || currentParams_.macros.ghost > 1.0e-4f
        || currentParams_.macros.ring > 1.0e-4f
        || currentParams_.macros.warp > 1.0e-4f
        || currentParams_.macros.sub > 1.0e-4f
        || currentParams_.macros.weight > 1.0e-4f
        || std::abs(currentParams_.macros.tone - 0.5f) > 1.0e-4f
        || std::abs(currentParams_.inputGainDb) > 1.0e-3f;

    const int dryDelaySamples = getLatencySamples();

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const float inGain = inputGainSmoother_.getNextValue();
        const float outGain = outputGainSmoother_.getNextValue();
        const float mix = mixSmoother_.getNextValue();
        const float active = activeSmoother_.getNextValue();
        const float routeFade = routingFadeSmoother_.getNextValue();

        if (routingTransitionActive_ && routeFade <= 0.01f)
        {
            activeOrder_ = pendingOrder_;
            routingTransitionActive_ = false;
            routingFadeSmoother_.setTargetValue(1.0f);
        }

        const auto& order = activeOrder_;

        std::array<float, 2> drySamples{ 0.0f, 0.0f };
        std::array<float, 2> alignedDry{ 0.0f, 0.0f };
        std::array<float, 2> wetSamples{ 0.0f, 0.0f };

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            if (channelData[ch] == nullptr)
                continue;
            const size_t idx = static_cast<size_t>(ch);
            const float rawDry = sanitizeSample(channelData[ch][sample]);
            drySamples[idx] = rawDry;
            dryDelayBuf_[idx][static_cast<size_t>(dryWritePos_)] = rawDry;
            alignedDry[idx] = (dryDelaySamples > 0)
                ? dryDelayBuf_[idx][static_cast<size_t>((dryWritePos_ - dryDelaySamples) & dryDelayMask_)]
                : rawDry;
            wetSamples[idx] = rawDry * inGain;
        }
        dryWritePos_ = (dryWritePos_ + 1) & dryDelayMask_;

        // Pre-chain Vintage Pitch & Tune section (0% CPU & 0 latency when disabled).
        pitchTune_.processFrame(wetSamples, channelsToProcess);

        tonePreRan_ = false;
        if (currentParams_.tone.enabled && currentParams_.tone.placement != TonePlacement::Post)
        {
            for (int ch = 0; ch < channelsToProcess; ++ch)
                wetSamples[static_cast<size_t>(ch)] = tone_.processPre(ch, wetSamples[static_cast<size_t>(ch)]);
            tonePreRan_ = true;
        }

        for (int slotId : order)
            processSlot(static_cast<ModuleSlot>(slotId), wetSamples, channelsToProcess,
                        sidechainData, sidechainChannels, sample);

        // Always-active independent post-chain global coloration & creative FX stage!
        globalPost_.processFrame(wetSamples, channelsToProcess);

        // Slow RMS Auto-Gain loudness matching (compares time-aligned dry vs wet!).
        double frameInSq = 0.0;
        double frameWetSq = 0.0;
        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            const size_t idx = static_cast<size_t>(ch);
            const double d = static_cast<double>(alignedDry[idx]);
            const double w = static_cast<double>(sanitizeSample(wetSamples[idx]));
            frameInSq += d * d;
            frameWetSq += w * w;
        }
        frameInSq /= static_cast<double>(channelsToProcess);
        frameWetSq /= static_cast<double>(channelsToProcess);

        inPowerState_ = frameInSq * (1.0 - autoGainEnvCoeff_) + inPowerState_ * autoGainEnvCoeff_;
        wetPowerState_ = frameWetSq * (1.0 - autoGainEnvCoeff_) + wetPowerState_ * autoGainEnvCoeff_;

        const bool autoGainEnabled = (currentParams_.autoGainMode != AutoGainMode::Off);
        double targetAutoGain = 1.0;
        if (autoGainEnabled && anyProcessingActive)
        {
            const double inRms = std::sqrt(std::max(0.0, inPowerState_));
            const double wetRms = std::sqrt(std::max(0.0, wetPowerState_));
            if (inRms > 0.003 && wetRms > 0.003)
            {
                const double unityRatio = inRms / wetRms;
                if (currentParams_.autoGainMode == AutoGainMode::Unity)
                {
                    targetAutoGain = std::clamp(unityRatio, 0.25, 1.585); // -12 dB .. +4 dB strict 0 dB match
                }
                else // AutoGainMode::Punch: musical partial compensation + ~+1.25 dB perceptual fullness!
                {
                    constexpr double kPunchLift = 1.1547819847; // +1.25 dB gentle lift
                    const double expFactor = (unityRatio < 1.0) ? 0.84 : 0.72;
                    const double partialMatch = std::pow(unityRatio, expFactor);
                    targetAutoGain = std::clamp(partialMatch * kPunchLift, 0.30, 1.445); // -10.5 dB .. +3.2 dB
                }
            }
            else
            {
                targetAutoGain = autoGainLinear_; // hold smoothly during quiet tails/pauses
            }
        }
        autoGainLinear_ = targetAutoGain * (1.0 - autoGainSmoothCoeff_) + autoGainLinear_ * autoGainSmoothCoeff_;
        const float effectiveAutoGain = (autoGainEnabled && anyProcessingActive)
                                      ? static_cast<float>(autoGainLinear_)
                                      : 1.0f;

        // Master stereo monitoring / bass-mono (< 140 Hz) stage (after auto-gain so mono check is honest!).
        std::array<double, 2> outBlended{ 0.0, 0.0 };
        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            const size_t idx = static_cast<size_t>(ch);
            const float dry = alignedDry[idx];
            const float wet = sanitizeSample(wetSamples[idx]) * effectiveAutoGain * routeFade;
            outBlended[idx] = static_cast<double>(dry + mix * (wet - dry)) * static_cast<double>(outGain);
        }
        if (channelsToProcess == 2)
        {
            if (currentParams_.stereoMode == StereoMode::Mono)
            {
                const double mono = 0.5 * (outBlended[0] + outBlended[1]);
                outBlended[0] = mono;
                outBlended[1] = mono;
            }
            else if (currentParams_.stereoMode == StereoMode::BassMono)
            {
                const double mid = 0.5 * (outBlended[0] + outBlended[1]);
                const double side = 0.5 * (outBlended[0] - outBlended[1]);
                const double sideHp = sideBassHpf2_.processHighPass(sideBassHpf1_.processHighPass(side));
                outBlended[0] = mid + sideHp;
                outBlended[1] = mid - sideHp;
            }
        }

        double sampleClip = 0.0;
        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            if (channelData[ch] == nullptr)
                continue;
            const size_t idx = static_cast<size_t>(ch);
            const float dry = alignedDry[idx];
            double blended = outBlended[idx];

            // Analog-style output soft-clipper: 100% transparent below -2.0 dBFS, smooth ceiling at -0.3 dBFS.
            // Runs at 2x or 4x oversampling when HQ mode is enabled to prevent foldover aliasing on bright peaks.
            if (currentParams_.softClip)
            {
                if (currentParams_.hqMode == HqMode::Hq4x)
                {
                    std::array<double, 4> u{};
                    clipOs4_[idx].upsample(blended, u);
                    for (double& s : u)
                        s = applySoftClipSample(s, sampleClip);
                    blended = clipOs4_[idx].downsample(u);
                }
                else if (currentParams_.hqMode == HqMode::Hq2x)
                {
                    double u0 = 0.0, u1 = 0.0;
                    clipOs2_[idx].upsample(blended, u0, u1);
                    blended = clipOs2_[idx].downsample(applySoftClipSample(u0, sampleClip),
                                                       applySoftClipSample(u1, sampleClip));
                }
                else
                {
                    blended = applySoftClipSample(blended, sampleClip);
                }
            }

            const float outSample = sanitizeSample(dry + active * (static_cast<float>(blended) - dry));
            channelData[ch][sample] = outSample;

            const double absOut = std::abs(static_cast<double>(outSample));
            const double sqOut = absOut * absOut;
            double& pState = (ch == 0) ? peakStateL_ : peakStateR_;
            double& rState = (ch == 0) ? rmsPowerL_ : rmsPowerR_;
            double& vState = (ch == 0) ? vuStateL_ : vuStateR_;
            pState = std::max(absOut, pState * peakDecayCoeff_);
            rState = sqOut * (1.0 - rmsCoeff_) + rState * rmsCoeff_;
            vState = absOut * (1.0 - vuCoeff_) + vState * vuCoeff_;
        }

        clipState_ = std::max(sampleClip, clipState_ * clipDecayCoeff_);

        // Capture final mono sample into lock-free spectrum ring buffer for live Tone CRT spectrum.
        const float specMono = (channelsToProcess == 2)
                             ? 0.5f * (channelData[0][sample] + channelData[1][sample])
                             : channelData[0][sample];
        const uint32_t sw = toneSpecWrite_.load(std::memory_order_relaxed);
        toneSpecRing_[sw & (kSpecSize - 1)] = specMono;
        toneSpecWrite_.store(sw + 1U, std::memory_order_relaxed);

        if (channelsToProcess == 1)
        {
            peakStateR_ = peakStateL_;
            rmsPowerR_ = rmsPowerL_;
            vuStateR_ = vuStateL_;
        }
    }

    peakL_.store(static_cast<float>(peakStateL_), std::memory_order_relaxed);
    peakR_.store(static_cast<float>(peakStateR_), std::memory_order_relaxed);
    rmsL_.store(static_cast<float>(std::sqrt(std::max(0.0, rmsPowerL_))), std::memory_order_relaxed);
    rmsR_.store(static_cast<float>(std::sqrt(std::max(0.0, rmsPowerR_))), std::memory_order_relaxed);
    vuL_.store(static_cast<float>(vuStateL_), std::memory_order_relaxed);
    vuR_.store(static_cast<float>(vuStateR_), std::memory_order_relaxed);
    const float agDb = (currentParams_.autoGainMode != AutoGainMode::Off && anyProcessingActive)
                     ? static_cast<float>(20.0 * std::log10(std::max(1.0e-4, autoGainLinear_)))
                     : 0.0f;
    autoGainDb_.store(agDb, std::memory_order_relaxed);
    clipAmount_.store(static_cast<float>(clipState_), std::memory_order_relaxed);
    satLevel_.store(static_cast<float>(satEnvState_), std::memory_order_relaxed);
    tapeLevel_.store(static_cast<float>(tapeEnvState_), std::memory_order_relaxed);
}
} // namespace cratewarmer::dsp
