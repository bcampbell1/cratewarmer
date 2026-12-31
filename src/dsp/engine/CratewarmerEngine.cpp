#include "dsp/engine/CratewarmerEngine.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cratewarmer::dsp
{
namespace
{
using Order = std::array<int, 6>;

constexpr std::array<Order, 6> kRoutingOrders{ {
    { 0, 1, 2, 3, 4, 5 }, // Classic Console
    { 1, 0, 2, 3, 4, 5 }, // Sampler First
    { 3, 4, 0, 2, 1, 5 }, // Warm Bus Glue
    { 2, 4, 3, 0, 1, 5 }, // Analog Punch
    { 1, 5, 0, 3, 4, 2 }, // Lo-Fi Tape Print
    { 3, 0, 2, 4, 5, 1 }  // Clean Color
} };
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
    globalPost_.prepare(sampleRate_);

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

    activeRouting_ = currentParams_.routing;
    pendingRouting_ = currentParams_.routing;
    routingTransitionActive_ = false;

    vuStateL_ = vuStateR_ = 0.0;
    peakStateL_ = peakStateR_ = 0.0;
    rmsPowerL_ = rmsPowerR_ = 0.0;
    inPowerState_ = wetPowerState_ = 0.0;
    autoGainLinear_ = 1.0;
    clipState_ = 0.0;
    peakL_.store(0.0f, std::memory_order_relaxed);
    peakR_.store(0.0f, std::memory_order_relaxed);
    rmsL_.store(0.0f, std::memory_order_relaxed);
    rmsR_.store(0.0f, std::memory_order_relaxed);
    vuL_.store(0.0f, std::memory_order_relaxed);
    vuR_.store(0.0f, std::memory_order_relaxed);
    autoGainDb_.store(0.0f, std::memory_order_relaxed);
    clipAmount_.store(0.0f, std::memory_order_relaxed);

    tape_.reset();
    sampler_.reset();
    saturation_.reset();
    tone_.reset();
    dynamics_.reset();
    movement_.reset();
    globalPost_.reset();
}

void CratewarmerEngine::setParams(const Params& params) noexcept
{
    currentParams_ = params;

    if (params.routing != activeRouting_ && !routingTransitionActive_)
    {
        pendingRouting_ = params.routing;
        routingTransitionActive_ = true;
        routingFadeSmoother_.setTargetValue(0.0f);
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
    saturation_.setParams(params.saturation);
    tone_.setParams(params.tone);
    dynamics_.setParams(params.dynamics);
    movement_.setParams(params.movement);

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
    globalPost_.setParams(post);
}

void CratewarmerEngine::processSlot(ModuleSlot slot, std::array<float, 2>& frame, int numChannels) noexcept
{
    switch (slot)
    {
        case ModuleSlot::Tape:
            for (int ch = 0; ch < numChannels; ++ch)
                frame[static_cast<size_t>(ch)] = tape_.processSample(ch, frame[static_cast<size_t>(ch)]);
            break;
        case ModuleSlot::Sampler:
            sampler_.setClockJitterRatio(currentParams_.movement.enabled
                                             ? movement_.getClockJitterRatio()
                                             : 0.0f);
            for (int ch = 0; ch < numChannels; ++ch)
                frame[static_cast<size_t>(ch)] = sampler_.processSample(ch, frame[static_cast<size_t>(ch)]);
            break;
        case ModuleSlot::Saturation:
            for (int ch = 0; ch < numChannels; ++ch)
                frame[static_cast<size_t>(ch)] = saturation_.processSample(ch, frame[static_cast<size_t>(ch)]);
            break;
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
            dynamics_.processFrame(ptrs, numChannels, 0);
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

void CratewarmerEngine::process(float* const* channelData, int numChannels, int numSamples) noexcept
{
    if (!prepared_ || channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    const int channelsToProcess = std::min(numChannels, maxChannels_);

    const bool anyProcessingActive =
        currentParams_.tape.enabled || currentParams_.sampler.enabled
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

    constexpr double kClipKnee = 0.7943282347;    // -2.0 dBFS (transparent below knee!)
    constexpr double kClipCeiling = 0.9660508790; // -0.3 dBFS
    constexpr double kClipRange = kClipCeiling - kClipKnee;

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const float inGain = inputGainSmoother_.getNextValue();
        const float outGain = outputGainSmoother_.getNextValue();
        const float mix = mixSmoother_.getNextValue();
        const float active = activeSmoother_.getNextValue();
        const float routeFade = routingFadeSmoother_.getNextValue();

        if (routingTransitionActive_ && routeFade <= 0.01f)
        {
            activeRouting_ = pendingRouting_;
            routingTransitionActive_ = false;
            routingFadeSmoother_.setTargetValue(1.0f);
        }

        const size_t routeIdx = static_cast<size_t>(std::clamp(static_cast<int>(activeRouting_), 0, 5));
        const auto& order = kRoutingOrders[routeIdx];

        std::array<float, 2> drySamples{ 0.0f, 0.0f };
        std::array<float, 2> wetSamples{ 0.0f, 0.0f };

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            if (channelData[ch] == nullptr)
                continue;
            const size_t idx = static_cast<size_t>(ch);
            drySamples[idx] = sanitizeSample(channelData[ch][sample]);
            wetSamples[idx] = drySamples[idx] * inGain;
        }

        tonePreRan_ = false;
        if (currentParams_.tone.enabled && currentParams_.tone.placement != TonePlacement::Post)
        {
            for (int ch = 0; ch < channelsToProcess; ++ch)
                wetSamples[static_cast<size_t>(ch)] = tone_.processPre(ch, wetSamples[static_cast<size_t>(ch)]);
            tonePreRan_ = true;
        }

        for (int slotId : order)
            processSlot(static_cast<ModuleSlot>(slotId), wetSamples, channelsToProcess);

        // Always-active independent post-chain global coloration & creative FX stage!
        globalPost_.processFrame(wetSamples, channelsToProcess);

        // Slow RMS Auto-Gain loudness matching (keeps stacked chains near unity without pumping).
        double frameInSq = 0.0;
        double frameWetSq = 0.0;
        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            const size_t idx = static_cast<size_t>(ch);
            const double d = static_cast<double>(drySamples[idx]);
            const double w = static_cast<double>(sanitizeSample(wetSamples[idx]));
            frameInSq += d * d;
            frameWetSq += w * w;
        }
        frameInSq /= static_cast<double>(channelsToProcess);
        frameWetSq /= static_cast<double>(channelsToProcess);

        inPowerState_ = frameInSq * (1.0 - autoGainEnvCoeff_) + inPowerState_ * autoGainEnvCoeff_;
        wetPowerState_ = frameWetSq * (1.0 - autoGainEnvCoeff_) + wetPowerState_ * autoGainEnvCoeff_;

        double targetAutoGain = 1.0;
        if (currentParams_.autoGain && anyProcessingActive)
        {
            const double inRms = std::sqrt(std::max(0.0, inPowerState_));
            const double wetRms = std::sqrt(std::max(0.0, wetPowerState_));
            if (inRms > 0.003 && wetRms > 0.003)
                targetAutoGain = std::clamp(inRms / wetRms, 0.25, 1.585); // -12 dB .. +4 dB
            else
                targetAutoGain = autoGainLinear_; // hold smoothly during quiet tails/pauses
        }
        autoGainLinear_ = targetAutoGain * (1.0 - autoGainSmoothCoeff_) + autoGainLinear_ * autoGainSmoothCoeff_;
        const float effectiveAutoGain = (currentParams_.autoGain && anyProcessingActive)
                                      ? static_cast<float>(autoGainLinear_)
                                      : 1.0f;

        double sampleClip = 0.0;
        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            if (channelData[ch] == nullptr)
                continue;
            const size_t idx = static_cast<size_t>(ch);
            const float dry = drySamples[idx];
            const float wet = sanitizeSample(wetSamples[idx]) * effectiveAutoGain * routeFade;
            double blended = static_cast<double>(dry + mix * (wet - dry)) * static_cast<double>(outGain);

            // Analog-style output soft-clipper: 100% transparent below -2.0 dBFS, smooth ceiling at -0.3 dBFS.
            if (currentParams_.softClip)
            {
                const double absB = std::abs(blended);
                if (absB > kClipKnee)
                {
                    const double over = (absB - kClipKnee) / kClipRange;
                    const double shaped = kClipKnee + kClipRange * std::tanh(over);
                    sampleClip = std::max(sampleClip, std::clamp((absB - shaped) * 4.0, 0.0, 1.0));
                    blended = std::copysign(shaped, blended);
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
    const float agDb = (currentParams_.autoGain && anyProcessingActive)
                     ? static_cast<float>(20.0 * std::log10(std::max(1.0e-4, autoGainLinear_)))
                     : 0.0f;
    autoGainDb_.store(agDb, std::memory_order_relaxed);
    clipAmount_.store(static_cast<float>(clipState_), std::memory_order_relaxed);
}
} // namespace cratewarmer::dsp
