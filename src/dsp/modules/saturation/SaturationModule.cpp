#include "dsp/modules/saturation/SaturationModule.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
void SaturationModule::prepare(double sampleRate)
{
    sampleRate_ = std::max(1.0, sampleRate);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        dcBlockers_[idx].prepare(sampleRate_);
        // 2x & 4x oversampled rates for transformer LF iron-core pre-emphasis split.
        transformerPreLP_[idx].prepare(sampleRate_ * 2.0);
        transformerPreLP_[idx].setCutoffHz(260.0);
        transformerPreLP4x_[idx].prepare(sampleRate_ * 4.0);
        transformerPreLP4x_[idx].setCutoffHz(260.0);
    }

    driveSmooth_.prepare(sampleRate_, 0.010);
    charSmooth_.prepare(sampleRate_, 0.010);
    evenSmooth_.prepare(sampleRate_, 0.010);
    oddSmooth_.prepare(sampleRate_, 0.010);
    mixSmooth_.prepare(sampleRate_, 0.008);
    activeSmooth_.prepare(sampleRate_, 0.005);

    reset();
}

void SaturationModule::reset() noexcept
{
    tubeSagEnv_.fill(0.0);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        oversamplers_[idx].reset();
        oversamplers4x_[idx].reset();
        dcBlockers_[idx].reset();
        transformerPreLP_[idx].reset();
        transformerPreLP4x_[idx].reset();
    }

    driveSmooth_.setCurrentAndTargetValue(clampValue(params_.drive, 0.0f, 1.0f));
    charSmooth_.setCurrentAndTargetValue(clampValue(params_.character, 0.0f, 1.0f));
    evenSmooth_.setCurrentAndTargetValue(clampValue(params_.even, 0.0f, 1.0f));
    oddSmooth_.setCurrentAndTargetValue(clampValue(params_.odd, 0.0f, 1.0f));
    mixSmooth_.setCurrentAndTargetValue(clampValue(params_.mix, 0.0f, 1.0f));
    activeSmooth_.setCurrentAndTargetValue(params_.enabled ? 1.0f : 0.0f);
}

void SaturationModule::setParams(const SaturationParams& params) noexcept
{
    if ((params.hqMode == HqMode::Hq4x) != (params_.hqMode == HqMode::Hq4x))
    {
        for (int ch = 0; ch < kMaxChannels; ++ch)
        {
            oversamplers_[static_cast<size_t>(ch)].reset();
            oversamplers4x_[static_cast<size_t>(ch)].reset();
            transformerPreLP_[static_cast<size_t>(ch)].reset();
            transformerPreLP4x_[static_cast<size_t>(ch)].reset();
        }
    }
    params_ = params;
    driveSmooth_.setTargetValue(clampValue(params_.drive, 0.0f, 1.0f));
    charSmooth_.setTargetValue(clampValue(params_.character, 0.0f, 1.0f));
    evenSmooth_.setTargetValue(clampValue(params_.even, 0.0f, 1.0f));
    oddSmooth_.setTargetValue(clampValue(params_.odd, 0.0f, 1.0f));
    mixSmooth_.setTargetValue(clampValue(params_.mix, 0.0f, 1.0f));
    activeSmooth_.setTargetValue(params_.enabled ? 1.0f : 0.0f);
}

double SaturationModule::shapeSample(SaturationModel model,
                                     size_t ch,
                                     double x,
                                     double drive,
                                     double character,
                                     double even,
                                     double odd,
                                     bool use4x) noexcept
{
    // True analog input drive gain (-6.0 dB .. +24.0 dB, 0.20 = 0.0 dB nominal).
    const double driveDb = -6.0 + drive * 30.0;
    const double driveLin = std::pow(10.0, driveDb / 20.0);
    const double consoleScale = (model == SaturationModel::Console) ? 0.34 : 0.62;
    const double preGain = std::clamp(0.5 + 0.5 * std::min(driveLin, 1.0) + std::max(0.0, driveLin - 1.0) * consoleScale,
                                      0.50, 12.0);
    // Gate asymmetry smoothly near exact silence so idle/reset tracks never emit a DC step thump.
    const double bias = even * (0.18 + character * 0.20) * std::tanh(std::abs(x) * 8.0);
    const double oddBoost = 1.0 + odd * 1.4;
    double y = 0.0;

    switch (model)
    {
        case SaturationModel::Tube:
        {
            // Asymmetric triode curve with subtle dynamic bias sag.
            const double absX = std::abs(x);
            double& sag = tubeSagEnv_[ch];
            const double c = (absX > sag) ? 0.015 : 0.0008;
            sag += c * (absX - sag);
            const double dynBias = bias + sag * 0.14 * character;

            const double s = x * preGain * oddBoost + dynBias;
            if (s >= 0.0)
                y = std::tanh(s * 0.92);
            else
                y = std::tanh(s * (1.08 + character * 0.25)) / (1.0 + 0.08 * character);
            y -= std::tanh(dynBias * 0.92);
            y /= std::max(1.0, preGain * oddBoost * 0.62);
            break;
        }
        case SaturationModel::Transformer:
        {
            // Iron-core saturation: low frequencies drive harder than highs with balanced gain staging.
            const double lf = use4x ? transformerPreLP4x_[ch].processLowPass(x)
                                    : transformerPreLP_[ch].processLowPass(x);
            const double hf = x - lf;
            const double lfDrive = preGain * (1.35 + character * 0.85) * oddBoost;
            const double lfSat = std::tanh(lf * lfDrive + bias * 0.8) - std::tanh(bias * 0.8);
            const double lfNorm = lfSat / std::max(1.0, lfDrive * 0.68);
            const double hfDrive = 1.0 + drive * 1.35;
            const double hfSat = std::tanh(hf * hfDrive) / std::max(1.0, hfDrive * 0.82);
            y = lfNorm * (1.04 + 0.14 * drive) + hfSat * 0.98;
            break;
        }
        case SaturationModel::Transistor:
        {
            // Tighter solid-state rational knee with punchy odd edge.
            const double d = preGain * (1.15 + character * 0.5) * oddBoost;
            const double s = x * d + bias * 0.5;
            const double shaped = s / std::sqrt(1.0 + s * s * (0.75 + character * 0.65));
            const double offset = (bias * 0.5) / std::sqrt(1.0 + (bias * 0.5) * (bias * 0.5));
            // Subtle crisp fold term when odd > 0.
            y = (shaped - offset) + (odd * 0.08) * std::sin(std::clamp(s, -1.5, 1.5)) * 0.5;
            y /= std::max(1.0, d * 0.66);
            break;
        }
        case SaturationModel::Console:
        {
            // Subtle vintage summing bus warmth: gentle LF weight + smooth op-amp knee.
            const double d = preGain * (0.85 + character * 0.35);
            const double s = x * d + bias * 0.35;
            const double comp = s - (0.22 + 0.15 * odd) * std::tanh(s * 0.8) * s * s;
            const double b0 = bias * 0.35;
            const double comp0 = b0 - (0.22 + 0.15 * odd) * std::tanh(b0 * 0.8) * b0 * b0;
            y = (std::tanh(comp * 0.85) - std::tanh(comp0 * 0.85)) / std::max(0.85, d * 0.72);
            break;
        }
    }

    return std::isfinite(y) ? std::clamp(y, -2.0, 2.0) : 0.0;
}

float SaturationModule::processSample(int channel, float input) noexcept
{
    const float safeIn = sanitizeSample(input);
    if (channel == 0)
    {
        driveSmooth_.advance();
        charSmooth_.advance();
        evenSmooth_.advance();
        oddSmooth_.advance();
        mixSmooth_.advance();
        activeSmooth_.advance();
    }

    const float active = activeSmooth_.getCurrentValue();
    const float mix = mixSmooth_.getCurrentValue();
    if (active <= 1.0e-5f || mix <= 1.0e-5f)
        return safeIn;

    const size_t ch = static_cast<size_t>(std::clamp(channel, 0, kMaxChannels - 1));
    const double drive = static_cast<double>(driveSmooth_.getCurrentValue());
    const double character = static_cast<double>(charSmooth_.getCurrentValue());
    const double even = static_cast<double>(evenSmooth_.getCurrentValue());
    const double odd = static_cast<double>(oddSmooth_.getCurrentValue());

    // Phase-exact parallel dry/wet blend INSIDE the oversampled domain (zero comb-filtering at 8 kHz!).
    const double effMix = static_cast<double>(active * mix);
    double mixed = 0.0;
    if (params_.hqMode == HqMode::Hq4x)
    {
        std::array<double, 4> u{};
        oversamplers4x_[ch].upsample(static_cast<double>(safeIn), u);
        for (double& sample : u)
        {
            const double wetSample = shapeSample(params_.model, ch, sample, drive, character, even, odd, true);
            sample = sample + effMix * (wetSample - sample);
        }
        mixed = oversamplers4x_[ch].downsample(u);
    }
    else
    {
        double up0 = 0.0, up1 = 0.0;
        oversamplers_[ch].upsample(static_cast<double>(safeIn), up0, up1);
        const double s0 = shapeSample(params_.model, ch, up0, drive, character, even, odd, false);
        const double s1 = shapeSample(params_.model, ch, up1, drive, character, even, odd, false);
        const double m0 = up0 + effMix * (s0 - up0);
        const double m1 = up1 + effMix * (s1 - up1);
        mixed = oversamplers_[ch].downsample(m0, m1);
    }
    const double out = dcBlockers_[ch].process(mixed);
    return sanitizeSample(static_cast<float>(out));
}
} // namespace cratewarmer::dsp
