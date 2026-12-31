#include "dsp/engine/PassThroughEngine.h"
#include "dsp/core/Safety.h"

#include <algorithm>

namespace cratewarmer::dsp
{
void PassThroughEngine::prepare(double sampleRate, int maxBlockSize, int maxChannels)
{
    maxBlockSize_ = std::max(0, maxBlockSize);
    maxChannels_ = std::max(0, maxChannels);

    inputGainSmoother_.prepare(sampleRate, kGainSmoothSeconds);
    outputGainSmoother_.prepare(sampleRate, kGainSmoothSeconds);
    mixSmoother_.prepare(sampleRate, kMixSmoothSeconds);
    activeSmoother_.prepare(sampleRate, kBypassSmoothSeconds);

    prepared_ = true;
    reset();
}

void PassThroughEngine::reset() noexcept
{
    const float clampedIn = clampValue(currentParams_.inputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedOut = clampValue(currentParams_.outputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedMix = clampValue(currentParams_.mix, 0.0f, 1.0f);
    const float activeTarget = currentParams_.bypassed ? 0.0f : 1.0f;

    inputGainSmoother_.setCurrentAndTargetValue(dbToLinear(clampedIn));
    outputGainSmoother_.setCurrentAndTargetValue(dbToLinear(clampedOut));
    mixSmoother_.setCurrentAndTargetValue(clampedMix);
    activeSmoother_.setCurrentAndTargetValue(activeTarget);
}

void PassThroughEngine::setParams(const Params& params) noexcept
{
    currentParams_ = params;

    const float clampedIn = clampValue(params.inputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedOut = clampValue(params.outputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedMix = clampValue(params.mix, 0.0f, 1.0f);
    const float activeTarget = params.bypassed ? 0.0f : 1.0f;

    inputGainSmoother_.setTargetValue(dbToLinear(clampedIn));
    outputGainSmoother_.setTargetValue(dbToLinear(clampedOut));
    mixSmoother_.setTargetValue(clampedMix);
    activeSmoother_.setTargetValue(activeTarget);
}

void PassThroughEngine::process(float* const* channelData, int numChannels, int numSamples) noexcept
{
    if (!prepared_ || channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    const int channelsToProcess = std::min(numChannels, maxChannels_);
    for (int sample = 0; sample < numSamples; ++sample)
    {
        const float inGain = inputGainSmoother_.getNextValue();
        const float outGain = outputGainSmoother_.getNextValue();
        const float mix = mixSmoother_.getNextValue();
        const float active = activeSmoother_.getNextValue();

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            float* buffer = channelData[ch];
            if (buffer == nullptr)
                continue;

            const float dry = sanitizeSample(buffer[sample]);
            const float wet = dry * inGain;
            const float blended = (dry + mix * (wet - dry)) * outGain;
            buffer[sample] = sanitizeSample(dry + active * (blended - dry));
        }
    }
}
} // namespace cratewarmer::dsp
