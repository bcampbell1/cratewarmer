#pragma once

#include "dsp/core/Oversampler.h"
#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>

namespace cratewarmer::dsp
{
enum class SaturationModel
{
    Tube = 0,        // Asymmetric triode warmth + subtle bias sag
    Transformer = 1, // LF-heavy iron-core saturation (fat lows, clean highs)
    Transistor = 2,  // Punchy discrete solid-state knee, crisper odd edge
    Console = 3      // Subtle vintage summing-amp coloration & glue
};

struct SaturationParams
{
    bool enabled = true;
    SaturationModel model = SaturationModel::Tube;
    float drive = 0.25f;     // 0 .. 1
    float character = 0.50f; // 0 .. 1
    float even = 0.35f;      // 0 .. 1
    float odd = 0.30f;       // 0 .. 1
    float mix = 0.70f;       // 0 .. 1
    HqMode hqMode = HqMode::Off1x;
};

/**
 * Module 03 — SATURATION: Four distinct harmonic coloration topologies,
 * 2x oversampled with automatic DC blocking and click-free model crossfading.
 */
class SaturationModule
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare(double sampleRate);
    void reset() noexcept;
    void setParams(const SaturationParams& params) noexcept;

    [[nodiscard]] float processSample(int channel, float input) noexcept;

private:
    [[nodiscard]] double shapeSample(SaturationModel model, size_t ch, double x,
                                     double drive, double character,
                                     double even, double odd, bool use4x) noexcept;

    double sampleRate_ = 48000.0;
    SaturationParams params_{};

    std::array<Oversampler2x, kMaxChannels> oversamplers_{};
    std::array<Oversampler4x, kMaxChannels> oversamplers4x_{};
    std::array<DcBlocker, kMaxChannels> dcBlockers_{};
    std::array<TptOnePole, kMaxChannels> transformerPreLP_{};
    std::array<TptOnePole, kMaxChannels> transformerPreLP4x_{};
    std::array<double, kMaxChannels> tubeSagEnv_{};

    ParameterSmoother driveSmooth_{};
    ParameterSmoother charSmooth_{};
    ParameterSmoother evenSmooth_{};
    ParameterSmoother oddSmooth_{};
    ParameterSmoother mixSmooth_{};
    ParameterSmoother activeSmooth_{};
};
} // namespace cratewarmer::dsp
