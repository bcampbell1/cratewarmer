#include "dsp/modules/sampler/MPC60Engine.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
void MPC60Engine::prepare(double hostSampleRate)
{
    hostSampleRate_ = std::max(1.0, hostSampleRate);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        clocks_[idx].prepare(hostSampleRate_);
        preLcFilters_[idx].prepare(hostSampleRate_);
        postLcFilters_[idx].prepare(hostSampleRate_);
        preEmphasis_[idx].prepare(hostSampleRate_);
        deEmphasis_[idx].prepare(hostSampleRate_);
        dcBlockers_[idx].prepare(hostSampleRate_);

        preEmphasis_[idx].configureEmphasis(kL4003PoleHz, kL4003ZeroHz, false);
        deEmphasis_[idx].configureEmphasis(kL4003PoleHz, kL4003ZeroHz, true);
        postLcFilters_[idx].setCutoffHz(kLcCutoffHz);
    }

    reset();
}

void MPC60Engine::reset() noexcept
{
    heldSamples_.fill(0.0f);
    rngStates_ = { 0x60a0c601ULL, 0x60a0c602ULL };

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        clocks_[idx].reset();
        preLcFilters_[idx].reset();
        postLcFilters_[idx].reset();
        preEmphasis_[idx].reset();
        deEmphasis_[idx].reset();
        dcBlockers_[idx].reset();
    }
}

void MPC60Engine::setParams(const SamplerEngineParams& params) noexcept
{
    params_ = params;
    const double pitchFactor = std::pow(2.0, -static_cast<double>(clampValue(params_.resample, 0.0f, 1.0f)));
    const double targetRate = std::clamp(static_cast<double>(params_.sampleRateHz) * pitchFactor, 4000.0, hostSampleRate_);
    const double alias = static_cast<double>(clampValue(params_.alias + params_.resample * 0.30f, 0.0f, 1.0f));
    const double lcCutoff = std::min(kLcCutoffHz, 0.45 * targetRate * (1.0 + 0.35 * alias));
    const double postCutoff = std::min(kLcCutoffHz * (0.60 + 0.40 * pitchFactor), 0.45 * hostSampleRate_);

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        preLcFilters_[static_cast<size_t>(ch)].setCutoffHz(lcCutoff);
        postLcFilters_[static_cast<size_t>(ch)].setCutoffHz(postCutoff);
    }
}

void MPC60Engine::setCompanderCurve(const IMPC60CompanderCurve* customCurve) noexcept
{
    activeCompander_ = (customCurve != nullptr) ? customCurve : &defaultCompander_;
}

float MPC60Engine::processSample(int channel, float input) noexcept
{
    const size_t ch = static_cast<size_t>(std::clamp(channel, 0, kMaxChannels - 1));
    const double safeIn = static_cast<double>(sanitizeSample(input));

    // Pre-LC anti-alias filter (258BLR-5326N inspired, scaled by ALIAS).
    const double preFiltered = preLcFilters_[ch].process(safeIn);
    const double alias = static_cast<double>(clampValue(params_.alias, 0.0f, 1.0f));
    const double antiAliased = preFiltered + (alias * 0.5) * (safeIn - preFiltered);

    // Complementary pre-emphasis (~3.07 kHz -> 14.8 kHz): keeps clean audio flat when paired
    // with L4003 de-emphasis while lowering high-frequency quantization noise.
    const double emphAmount = static_cast<double>(clampValue(params_.recon, 0.0f, 1.0f));
    const double preEmph = preEmphasis_[ch].process(antiAliased);
    const double intoAdc = antiAliased + emphAmount * (preEmph - antiAliased);

    // Subtle Burr-Brown PCM77P input stage headroom saturation.
    constexpr double kHeadroomDrive = 1.05;
    const float adcIn = static_cast<float>(std::tanh(intoAdc * kHeadroomDrive) / std::tanh(kHeadroomDrive));

    // 40 kHz nominal clock (scaled by 45 rpm pitch-down resample) + 12-bit non-linear companding curve.
    const double pitchFactor = std::pow(2.0, -static_cast<double>(clampValue(params_.resample, 0.0f, 1.0f)));
    const double clockHz = std::clamp(static_cast<double>(params_.sampleRateHz) * pitchFactor, 4000.0, hostSampleRate_);
    if (clocks_[ch].tick(clockHz, static_cast<double>(params_.clockJitterRatio)))
    {
        heldSamples_[ch] = activeCompander_->process(adcIn, params_.bitDepth, params_.quantMode, rngStates_[ch]);
    }

    const double rawZoh = static_cast<double>(heldSamples_[ch]);

    // L4003-matched de-emphasis + 18 kHz LC reconstruction filter.
    const double deEmph = deEmphasis_[ch].process(rawZoh);
    const double deEmphBlended = rawZoh + emphAmount * (deEmph - rawZoh);
    const double postLc = postLcFilters_[ch].process(deEmphBlended);
    const double out = rawZoh + emphAmount * (postLc - rawZoh);

    return sanitizeSample(static_cast<float>(dcBlockers_[ch].process(out)));
}
} // namespace cratewarmer::dsp
