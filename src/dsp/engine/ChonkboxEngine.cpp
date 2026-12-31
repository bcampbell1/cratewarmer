#include "dsp/engine/ChonkboxEngine.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <array>

namespace chonkbox::dsp
{
void ChonkboxEngine::prepare(double sampleRate, int maxBlockSize, int maxChannels)
{
    maxBlockSize_ = std::max(0, maxBlockSize);
    maxChannels_ = std::clamp(maxChannels, 0, 2);

    inputGainSmoother_.prepare(sampleRate, kGainSmoothSeconds);
    outputGainSmoother_.prepare(sampleRate, kGainSmoothSeconds);
    mixSmoother_.prepare(sampleRate, kMixSmoothSeconds);
    activeSmoother_.prepare(sampleRate, kBypassSmoothSeconds);

    sampler_.prepare(sampleRate);
    prepared_ = true;
    reset();
}

void ChonkboxEngine::reset() noexcept
{
    const float clampedIn = clampValue(currentParams_.inputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedOut = clampValue(currentParams_.outputGainDb, kMinGainDb, kMaxGainDb);
    const float clampedMix = clampValue(currentParams_.mix, 0.0f, 1.0f);
    const float activeTarget = currentParams_.bypassed ? 0.0f : 1.0f;

    inputGainSmoother_.setCurrentAndTargetValue(dbToLinear(clampedIn));
    outputGainSmoother_.setCurrentAndTargetValue(dbToLinear(clampedOut));
    mixSmoother_.setCurrentAndTargetValue(clampedMix);
    activeSmoother_.setCurrentAndTargetValue(activeTarget);

    sampler_.reset();
}

void ChonkboxEngine::setParams(const Params& params) noexcept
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

    sampler_.setParams(params.sampler);
}

void ChonkboxEngine::process(float* const* channelData, int numChannels, int numSamples) noexcept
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

        std::array<float, 2> drySamples{ 0.0f, 0.0f };
        std::array<float, 2> wetSamples{ 0.0f, 0.0f };

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            if (channelData[ch] == nullptr)
                continue;
            drySamples[static_cast<size_t>(ch)] = sanitizeSample(channelData[ch][sample]);
            wetSamples[static_cast<size_t>(ch)] = drySamples[static_cast<size_t>(ch)] * inGain;
        }

        // Process active sample frame through Module 02 (Sampler).
        float* wetPtrs[2] = { &wetSamples[0], &wetSamples[1] };
        sampler_.processBuffer(wetPtrs, channelsToProcess, 1);

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            if (channelData[ch] == nullptr)
                continue;
            const float dry = drySamples[static_cast<size_t>(ch)];
            const float wet = sanitizeSample(wetSamples[static_cast<size_t>(ch)]);
            const float blended = (dry + mix * (wet - dry)) * outGain;
            channelData[ch][sample] = sanitizeSample(dry + active * (blended - dry));
        }
    }
}
} // namespace chonkbox::dsp
