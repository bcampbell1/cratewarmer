#include "dsp/modules/dynamics/DynamicsModule.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
void DynamicsModule::prepare(double sampleRate)
{
    sampleRate_ = std::max(1.0, sampleRate);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        scHpf_[static_cast<size_t>(ch)].prepare(sampleRate_);
        scHpf_[static_cast<size_t>(ch)].setCutoffHz(90.0);
    }

    compSmooth_.prepare(sampleRate_, 0.012);
    densitySmooth_.prepare(sampleRate_, 0.012);
    mixSmooth_.prepare(sampleRate_, 0.008);
    activeSmooth_.prepare(sampleRate_, 0.005);

    reset();
}

void DynamicsModule::reset() noexcept
{
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        scHpf_[static_cast<size_t>(ch)].reset();
        roundOs2_[static_cast<size_t>(ch)].reset();
        roundOs4_[static_cast<size_t>(ch)].reset();
    }

    envDb_ = -90.0;
    grSmoothDb_ = 0.0;
    lastGainReductionDb_.store(0.0f, std::memory_order_relaxed);

    compSmooth_.setCurrentAndTargetValue(clampValue(params_.comp, 0.0f, 1.0f));
    densitySmooth_.setCurrentAndTargetValue(clampValue(params_.density, 0.0f, 1.0f));
    mixSmooth_.setCurrentAndTargetValue(clampValue(params_.mix, 0.0f, 1.0f));
    activeSmooth_.setCurrentAndTargetValue(params_.enabled ? 1.0f : 0.0f);
}

void DynamicsModule::setParams(const DynamicsParams& params) noexcept
{
    if (params.hqMode != params_.hqMode)
    {
        for (int ch = 0; ch < kMaxChannels; ++ch)
        {
            roundOs2_[static_cast<size_t>(ch)].reset();
            roundOs4_[static_cast<size_t>(ch)].reset();
        }
    }
    if (params.scHpf != params_.scHpf)
    {
        const double fc = (params.scHpf == DynScHpf::Hz180) ? 180.0 : 90.0;
        for (int ch = 0; ch < kMaxChannels; ++ch)
            scHpf_[static_cast<size_t>(ch)].setCutoffHz(fc);
    }
    params_ = params;
    compSmooth_.setTargetValue(clampValue(params_.comp, 0.0f, 1.0f));
    densitySmooth_.setTargetValue(clampValue(params_.density, 0.0f, 1.0f));
    mixSmooth_.setTargetValue(clampValue(params_.mix, 0.0f, 1.0f));
    activeSmooth_.setTargetValue(params_.enabled ? 1.0f : 0.0f);
}

void DynamicsModule::processFrame(float* const* channelData,
                                  int numChannels,
                                  int sampleIndex,
                                  const float* const* sidechainData,
                                  int sidechainChannels) noexcept
{
    const float comp = compSmooth_.getNextValue();
    const float density = densitySmooth_.getNextValue();
    const float mix = mixSmooth_.getNextValue();
    const float active = activeSmooth_.getNextValue();

    if (active <= 1.0e-5f || channelData == nullptr || numChannels <= 0)
    {
        lastGainReductionDb_.store(0.0f, std::memory_order_relaxed);
        return;
    }

    const int safeChannels = std::min(numChannels, kMaxChannels);
    const bool useExtSc = params_.extSidechain && sidechainData != nullptr && sidechainChannels > 0;
    const int detChannels = useExtSc ? std::min(sidechainChannels, kMaxChannels) : safeChannels;

    double detectorPeak = 0.0;
    for (int ch = 0; ch < detChannels; ++ch)
    {
        const float* src = useExtSc ? sidechainData[ch] : channelData[ch];
        if (src == nullptr)
            continue;
        const double x = static_cast<double>(sanitizeSample(src[sampleIndex]));
        double det = std::abs(x);
        if (params_.scHpf != DynScHpf::Off)
        {
            const double sc = scHpf_[static_cast<size_t>(ch)].processHighPass(x);
            det = std::abs(0.85 * sc + 0.15 * x);
        }
        if (det > detectorPeak)
            detectorPeak = det;
    }

    const double inputDb = (detectorPeak > 1.0e-5) ? (20.0 * std::log10(detectorPeak)) : -90.0;

    // Smooth attack / program-dependent release.
    const double attSec = std::clamp(static_cast<double>(params_.attackMs), 0.5, 100.0) * 0.001;
    const double baseRelSec = std::clamp(static_cast<double>(params_.releaseMs), 20.0, 800.0) * 0.001;
    const double progRelScale = 1.0 + std::clamp(grSmoothDb_ / 12.0, 0.0, 0.85) * static_cast<double>(density);
    const double attCoeff = std::exp(-1.0 / (sampleRate_ * attSec));
    const double relCoeff = std::exp(-1.0 / (sampleRate_ * baseRelSec * progRelScale));

    const double coeff = (inputDb > envDb_) ? attCoeff : relCoeff;
    envDb_ = inputDb + coeff * (envDb_ - inputDb);

    // Musical soft-knee gain computer with independent threshold (COMP) and selectable RATIO.
    const double thresholdDb = -2.0 - static_cast<double>(comp) * 32.0; // -2 dB .. -34 dB
    double ratio = 4.0;
    switch (params_.ratio)
    {
        case DynRatio::R2_1:  ratio = 2.0; break;
        case DynRatio::R4_1:  ratio = 4.0; break;
        case DynRatio::R8_1:  ratio = 8.0; break;
        case DynRatio::Smash: ratio = 14.0; break;
    }
    const double kneeDb = 4.0 + static_cast<double>(density) * 10.0;    // 4 .. 14 dB soft knee

    const double overshoot = envDb_ - thresholdDb;
    double grDb = 0.0;
    if (overshoot > kneeDb * 0.5)
    {
        grDb = overshoot * (1.0 - 1.0 / ratio);
    }
    else if (overshoot > -kneeDb * 0.5)
    {
        const double t = (overshoot + kneeDb * 0.5) / kneeDb;
        grDb = (1.0 - 1.0 / ratio) * (0.5 * kneeDb * t * t);
    }

    grDb = std::clamp(grDb, 0.0, 24.0);
    grSmoothDb_ = grDb;
    lastGainReductionDb_.store(static_cast<float>(grDb), std::memory_order_relaxed);

    // Moderate makeup gain keeps perceived loudness balanced.
    const double makeupDb = grDb * (0.35 + 0.15 * static_cast<double>(density));
    const double gainLin = std::pow(10.0, (makeupDb - grDb) * 0.05);
    const double roundDrive = 1.0 + static_cast<double>(density) * 0.85;
    const double roundNorm = 1.0 / std::tanh(roundDrive);

    for (int ch = 0; ch < safeChannels; ++ch)
    {
        if (channelData[ch] == nullptr)
            continue;
        const double dry = static_cast<double>(sanitizeSample(channelData[ch][sampleIndex]));
        double wet = dry * gainLin;

        // Subtle soft transient rounding scaled by DENSITY (oversampled when HQ 2x/4x is active).
        if (density > 0.001f)
        {
            const size_t chIdx = static_cast<size_t>(ch);
            double rounded = 0.0;
            if (params_.hqMode == HqMode::Hq4x)
            {
                std::array<double, 4> u{};
                roundOs4_[chIdx].upsample(wet, u);
                for (double& sample : u)
                    sample = std::tanh(sample * roundDrive) * roundNorm;
                rounded = roundOs4_[chIdx].downsample(u);
            }
            else if (params_.hqMode == HqMode::Hq2x)
            {
                double u0 = 0.0, u1 = 0.0;
                roundOs2_[chIdx].upsample(wet, u0, u1);
                rounded = roundOs2_[chIdx].downsample(std::tanh(u0 * roundDrive) * roundNorm,
                                                      std::tanh(u1 * roundDrive) * roundNorm);
            }
            else
            {
                rounded = std::tanh(wet * roundDrive) * roundNorm;
            }
            wet += static_cast<double>(density) * 0.45 * (rounded - wet);
        }

        const double mixed = dry + static_cast<double>(mix) * (wet - dry);
        const double out = dry + static_cast<double>(active) * (mixed - dry);
        channelData[ch][sampleIndex] = sanitizeSample(static_cast<float>(out));
    }
}
} // namespace cratewarmer::dsp
