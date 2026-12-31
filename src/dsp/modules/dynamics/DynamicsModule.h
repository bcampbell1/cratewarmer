#pragma once

#include "dsp/core/Oversampler.h"
#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>
#include <atomic>

namespace cratewarmer::dsp
{
struct DynamicsParams
{
    bool enabled = true;
    float comp = 0.25f;       // 0 .. 1 (controls threshold & ratio smoothly)
    float attackMs = 12.0f;   // 0.5 .. 100 ms
    float releaseMs = 120.0f; // 20 .. 800 ms
    float density = 0.30f;    // 0 .. 1 (soft knee glue + subtle transient rounding)
    float mix = 1.0f;         // 0 .. 1 (parallel compression blend)
    HqMode hqMode = HqMode::Off1x;
};

/**
 * Module 05 — DYNAMICS: Soft glue compressor with gentle sidechain HPF,
 * program-dependent release, soft transient rounding, and parallel Mix.
 * Zero lookahead (0 samples latency).
 */
class DynamicsModule
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare(double sampleRate);
    void reset() noexcept;
    void setParams(const DynamicsParams& params) noexcept;

    /** Processes one stereo/mono frame in-place so sidechain remains stereo-linked. */
    void processFrame(float* const* channelData, int numChannels, int sampleIndex) noexcept;

    [[nodiscard]] float getGainReductionDb() const noexcept
    {
        return lastGainReductionDb_.load(std::memory_order_relaxed);
    }

private:
    double sampleRate_ = 48000.0;
    DynamicsParams params_{};

    std::array<TptOnePole, kMaxChannels> scHpf_{};
    std::array<Oversampler2x, kMaxChannels> roundOs2_{};
    std::array<Oversampler4x, kMaxChannels> roundOs4_{};
    double envDb_ = -90.0;
    double grSmoothDb_ = 0.0;

    ParameterSmoother compSmooth_{};
    ParameterSmoother densitySmooth_{};
    ParameterSmoother mixSmooth_{};
    ParameterSmoother activeSmooth_{};

    std::atomic<float> lastGainReductionDb_{ 0.0f };
};
} // namespace cratewarmer::dsp
