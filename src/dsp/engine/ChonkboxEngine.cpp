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

    tape_.prepare(sampleRate);
    sampler_.prepare(sampleRate);
    saturation_.prepare(sampleRate);
    tone_.prepare(sampleRate);
    dynamics_.prepare(sampleRate);
    movement_.prepare(sampleRate);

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

    tape_.reset();
    sampler_.reset();
    saturation_.reset();
    tone_.reset();
    dynamics_.reset();
    movement_.reset();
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

    tape_.setParams(params.tape);
    sampler_.setParams(params.sampler);
    saturation_.setParams(params.saturation);
    tone_.setParams(params.tone);
    dynamics_.setParams(params.dynamics);
    movement_.setParams(params.movement);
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

        // Inject Movement's live clock jitter into Sampler (no filter recompute).
        sampler_.setClockJitterRatio(currentParams_.movement.enabled
                                         ? movement_.getClockJitterRatio()
                                         : 0.0f);

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            if (channelData[ch] == nullptr)
                continue;
            const size_t idx = static_cast<size_t>(ch);
            drySamples[idx] = sanitizeSample(channelData[ch][sample]);

            float s = drySamples[idx] * inGain;
            s = tone_.processPre(ch, s);
            s = tape_.processSample(ch, s);
            s = sampler_.processSample(ch, s);
            s = saturation_.processSample(ch, s);
            s = tone_.processPost(ch, s);
            wetSamples[idx] = sanitizeSample(s);
        }

        // Stereo-linked modules: Dynamics -> Movement.
        float* wetPtrs[2] = { &wetSamples[0], &wetSamples[1] };
        dynamics_.processFrame(wetPtrs, channelsToProcess, 0);
        movement_.processFrame(wetPtrs, channelsToProcess, 0);

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            if (channelData[ch] == nullptr)
                continue;
            const size_t idx = static_cast<size_t>(ch);
            const float dry = drySamples[idx];
            const float wet = sanitizeSample(wetSamples[idx]);
            const float blended = (dry + mix * (wet - dry)) * outGain;
            channelData[ch][sample] = sanitizeSample(dry + active * (blended - dry));
        }
    }
}
} // namespace chonkbox::dsp
