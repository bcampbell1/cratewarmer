#include "dsp/modules/sampler/SamplerModule.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cratewarmer::dsp
{
void SamplerModule::prepare(double hostSampleRate)
{
    hostSampleRate_ = std::max(1.0, hostSampleRate);
    crossfadeSamplesTotal_ = std::max(16, static_cast<int>(std::lround(hostSampleRate_ * 0.010)));
    crossfadeRemaining_ = 0;

    sp1200_.prepare(hostSampleRate_);
    mpc60_.prepare(hostSampleRate_);
    s950_.prepare(hostSampleRate_);

    activeModel_ = params_.model;
    fadingOutModel_ = params_.model;
}

void SamplerModule::reset() noexcept
{
    crossfadeRemaining_ = 0;
    sp1200_.reset();
    mpc60_.reset();
    s950_.reset();
}

void SamplerModule::setParams(const SamplerParams& params) noexcept
{
    if (params.model != activeModel_)
    {
        fadingOutModel_ = activeModel_;
        activeModel_ = params.model;
        crossfadeRemaining_ = crossfadeSamplesTotal_;
    }

    params_ = params;
    sp1200_.setParams(params_.engine);
    mpc60_.setParams(params_.engine);
    s950_.setParams(params_.engine);
}

void SamplerModule::setClockJitterRatio(float jitterRatio) noexcept
{
    params_.engine.clockJitterRatio = jitterRatio;
    sp1200_.setClockJitterRatio(jitterRatio);
    mpc60_.setClockJitterRatio(jitterRatio);
    s950_.setClockJitterRatio(jitterRatio);
}

float SamplerModule::processModel(SamplerModel model, int channel, float input) noexcept
{
    switch (model)
    {
        case SamplerModel::SP1200:
            return sp1200_.processSample(channel, input);
        case SamplerModel::MPC60:
            return mpc60_.processSample(channel, input);
        case SamplerModel::S950:
            return s950_.processSample(channel, input);
    }
    return input;
}

float SamplerModule::processSample(int channel, float input) noexcept
{
    if (!params_.enabled)
        return sanitizeSample(input);

    const float newOut = processModel(activeModel_, channel, input);
    if (crossfadeRemaining_ <= 0)
        return newOut;

    const float oldOut = processModel(fadingOutModel_, channel, input);
    const float progress = 1.0f - static_cast<float>(crossfadeRemaining_) / static_cast<float>(crossfadeSamplesTotal_);
    const float angle = progress * (std::numbers::pi_v<float> * 0.5f);
    const float gainNew = std::sin(angle);
    const float gainOld = std::cos(angle);
    return sanitizeSample(oldOut * gainOld + newOut * gainNew);
}

void SamplerModule::processBuffer(float* const* channelData, int numChannels, int numSamples) noexcept
{
    if (!params_.enabled || channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    const int safeChannels = std::min(numChannels, 2);
    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < safeChannels; ++ch)
        {
            if (channelData[ch] != nullptr)
                channelData[ch][i] = processSample(ch, channelData[ch][i]);
        }

        if (crossfadeRemaining_ > 0)
            --crossfadeRemaining_;
    }
}
} // namespace cratewarmer::dsp
