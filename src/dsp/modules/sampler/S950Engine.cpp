#include "dsp/modules/sampler/S950Engine.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
void S950Engine::prepare(double hostSampleRate)
{
    hostSampleRate_ = std::max(1.0, hostSampleRate);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        clocks_[idx].prepare(hostSampleRate_);
        preButterworth_[idx].prepare(hostSampleRate_);
        postButterworth_[idx].prepare(hostSampleRate_);
        dcBlockers_[idx].prepare(hostSampleRate_);
    }

    reset();
}

void S950Engine::reset() noexcept
{
    heldSamples_.fill(0.0f);
    rngStates_ = { 0x950a9501ULL, 0x950a9502ULL };

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        clocks_[idx].reset();
        preButterworth_[idx].reset();
        postButterworth_[idx].reset();
        dcBlockers_[idx].reset();
    }
}

void S950Engine::setParams(const SamplerEngineParams& params) noexcept
{
    params_ = params;
    const double pitchFactor = std::pow(2.0, -static_cast<double>(clampValue(params_.resample, 0.0f, 1.0f)));
    const double effRate = std::clamp(static_cast<double>(params_.sampleRateHz) * pitchFactor, 3750.0, std::min(kMaxRateHz, hostSampleRate_));
    // MF6-50 tracks Fs * 0.40 strictly at alias = 0; higher ALIAS/RESAMPLE widens pre-filter for creative grit.
    const double alias = static_cast<double>(clampValue(params_.alias + params_.resample * 0.30f, 0.0f, 1.0f));
    const double preFc = effRate * (kBandwidthRatio + alias * 0.25);
    const double postFc = effRate * kBandwidthRatio;

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        preButterworth_[idx].setCutoffHz(preFc);
        postButterworth_[idx].setCutoffHz(postFc);
    }
}

float S950Engine::processSample(int channel, float input) noexcept
{
    const size_t ch = static_cast<size_t>(std::clamp(channel, 0, kMaxChannels - 1));
    const double safeIn = static_cast<double>(sanitizeSample(input));

    // Hot-input asymmetric soft clip mimicking classic S950 input stage pushed hard.
    const double bias = 0.04;
    const double shaped = std::tanh((safeIn + bias) * 1.15) - std::tanh(bias * 1.15);
    const double normFactor = 1.0 / std::tanh(1.15);
    const double preClipped = std::clamp(shaped * normFactor, -1.0, 1.0);

    // Pre-ADC 6th-order Butterworth (MF6-50) anti-alias filter.
    const double preFiltered = preButterworth_[ch].process(preClipped);

    // Variable 7.5-48 kHz sample-and-hold clock (scaled by 45 rpm pitch-down resample) + 12-bit linear quantization.
    const double pitchFactor = std::pow(2.0, -static_cast<double>(clampValue(params_.resample, 0.0f, 1.0f)));
    const double effRate = std::clamp(static_cast<double>(params_.sampleRateHz) * pitchFactor, 3750.0, std::min(kMaxRateHz, hostSampleRate_));
    if (clocks_[ch].tick(effRate, static_cast<double>(params_.clockJitterRatio)))
    {
        heldSamples_[ch] = quantizeLinear(static_cast<float>(preFiltered), params_.bitDepth, params_.quantMode, rngStates_[ch]);
    }

    const double rawZoh = static_cast<double>(heldSamples_[ch]);

    // Post-DAC 6th-order Butterworth (MF6-50) reconstruction filter.
    const double postFiltered = postButterworth_[ch].process(rawZoh);
    const double recon = static_cast<double>(clampValue(params_.recon, 0.0f, 1.0f));
    const double out = rawZoh + recon * (postFiltered - rawZoh);

    return sanitizeSample(static_cast<float>(dcBlockers_[ch].process(out)));
}
} // namespace cratewarmer::dsp
