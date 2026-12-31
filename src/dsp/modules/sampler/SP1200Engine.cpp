#include "dsp/modules/sampler/SP1200Engine.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
void SP1200Engine::prepare(double hostSampleRate)
{
    hostSampleRate_ = std::max(1.0, hostSampleRate);
    // ~5 ms attack, ~140 ms decay envelope matching SP-1200 dynamic tom/filter response.
    envAttackCoeff_ = std::exp(-1.0 / (hostSampleRate_ * 0.005));
    envReleaseCoeff_ = std::exp(-1.0 / (hostSampleRate_ * 0.140));

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        clocks_[static_cast<size_t>(ch)].prepare(hostSampleRate_);
        preAliasFilters_[static_cast<size_t>(ch)].prepare(hostSampleRate_);
        dynamicFilters_[static_cast<size_t>(ch)].prepare(hostSampleRate_);
        staticFilters_[static_cast<size_t>(ch)].prepare(hostSampleRate_);
        staticFilters_[static_cast<size_t>(ch)].setCutoffAndResonance(8200.0, 0.08);
        staticFilters_[static_cast<size_t>(ch)].setDrive(1.1);
        dynamicFilters_[static_cast<size_t>(ch)].setDrive(1.25);
        dcBlockers_[static_cast<size_t>(ch)].prepare(hostSampleRate_);
    }

    reset();
}

void SP1200Engine::reset() noexcept
{
    heldSamples_.fill(0.0f);
    envState_.fill(0.0);
    rngStates_ = { 0x51a12001ULL, 0x51a12002ULL };

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        clocks_[static_cast<size_t>(ch)].reset();
        preAliasFilters_[static_cast<size_t>(ch)].reset();
        dynamicFilters_[static_cast<size_t>(ch)].reset();
        staticFilters_[static_cast<size_t>(ch)].reset();
        dcBlockers_[static_cast<size_t>(ch)].reset();
    }
}

void SP1200Engine::setParams(const SamplerEngineParams& params) noexcept
{
    params_ = params;
    const double pitchFactor = std::pow(2.0, -static_cast<double>(clampValue(params_.resample, 0.0f, 1.0f)));
    const double targetRate = std::clamp(static_cast<double>(params_.sampleRateHz) * pitchFactor, 2000.0, hostSampleRate_);
    const double nyquist = 0.5 * targetRate;
    const double aliasBoost = static_cast<double>(clampValue(params_.alias, 0.0f, 1.0f))
                            + static_cast<double>(clampValue(params_.resample, 0.0f, 1.0f)) * 0.45;
    const double preCutoff = nyquist * (0.78 + std::min(1.5, aliasBoost) * 1.45);

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        preAliasFilters_[static_cast<size_t>(ch)].setCutoffHz(preCutoff);
        staticFilters_[static_cast<size_t>(ch)].setCutoffAndResonance(
            std::clamp(8200.0 * (0.65 + 0.35 * pitchFactor), 2800.0, 14000.0), 0.08);
    }
}

float SP1200Engine::processSample(int channel, float input) noexcept
{
    const size_t ch = static_cast<size_t>(std::clamp(channel, 0, kMaxChannels - 1));
    const float safeIn = sanitizeSample(input);

    // Subtle input op-amp headroom saturation (soft knee, preserves clean dynamics at normal levels).
    constexpr double kInputDrive = 1.12;
    const double preSat = std::tanh(static_cast<double>(safeIn) * kInputDrive) / std::tanh(kInputDrive);

    // Optional anti-alias pre-filtering controlled by ALIAS + RESAMPLE.
    const double preFiltered = preAliasFilters_[ch].processLowPass(preSat);
    const float preMix = clampValue(params_.alias + params_.resample * 0.35f, 0.0f, 1.0f);
    const float conditioned = static_cast<float>(preFiltered + static_cast<double>(preMix) * (preSat - preFiltered));

    // Asynchronous ZOH sample clock (26.04 kHz nominal, scaled by 45 rpm pitch-down resample) + 12-bit linear PCM.
    const double pitchFactor = std::pow(2.0, -static_cast<double>(clampValue(params_.resample, 0.0f, 1.0f)));
    const double clockHz = std::clamp(static_cast<double>(params_.sampleRateHz) * pitchFactor, 2000.0, hostSampleRate_);
    if (clocks_[ch].tick(clockHz, static_cast<double>(params_.clockJitterRatio)))
    {
        heldSamples_[ch] = quantizeLinear(conditioned, params_.bitDepth, params_.quantMode, rngStates_[ch]);
    }

    const float rawZoh = heldSamples_[ch];
    const float recon = clampValue(params_.recon, 0.0f, 1.0f);

    double filteredOut = static_cast<double>(rawZoh);
    switch (params_.spOutMode)
    {
        case Sp1200OutputMode::Out1_2_DynamicSSM2044:
        {
            const double absSample = std::abs(static_cast<double>(rawZoh));
            double& env = envState_[ch];
            const double coeff = (absSample > env) ? envAttackCoeff_ : envReleaseCoeff_;
            env = absSample + coeff * (env - absSample);

            // Dynamic envelope calibrated for studio -18 dBFS DAW headroom:
            // opens the 4-pole SSM2044 VCF smoothly from ~4.2 kHz up to ~12.4 kHz.
            const double envNorm = std::clamp(std::sqrt(std::max(0.0, env * 4.5)), 0.0, 1.0);
            const double cutoffHz = 4200.0 + envNorm * 8200.0;
            dynamicFilters_[ch].setCutoffAndResonance(cutoffHz, 0.20);
            filteredOut = dynamicFilters_[ch].process(static_cast<double>(rawZoh));
            break;
        }
        case Sp1200OutputMode::Out3_6_StaticLPF:
        {
            filteredOut = staticFilters_[ch].process(static_cast<double>(rawZoh));
            break;
        }
        case Sp1200OutputMode::Out7_8_Unfiltered:
        {
            filteredOut = static_cast<double>(rawZoh);
            break;
        }
    }

    const double blended = static_cast<double>(rawZoh) + static_cast<double>(recon) * (filteredOut - static_cast<double>(rawZoh));
    return sanitizeSample(static_cast<float>(dcBlockers_[ch].process(blended)));
}
} // namespace cratewarmer::dsp
