#pragma once

#include "dsp/core/ParameterSmoother.h"

namespace cratewarmer::dsp
{
/**
 * Phase 1 real-time safe pass-through engine.
 * Provides smoothed input gain, global dry/wet mix, output gain, and
 * click-free bypass crossfading with zero latency and zero callback allocations.
 */
class PassThroughEngine
{
public:
    struct Params
    {
        float inputGainDb = 0.0f;
        float outputGainDb = 0.0f;
        float mix = 1.0f;
        bool bypassed = false;
    };

    void prepare(double sampleRate, int maxBlockSize, int maxChannels);
    void reset() noexcept;
    void setParams(const Params& params) noexcept;

    /** Processes audio in-place with zero heap allocations. */
    void process(float* const* channelData, int numChannels, int numSamples) noexcept;

    [[nodiscard]] int getLatencySamples() const noexcept { return 0; }
    [[nodiscard]] bool isPrepared() const noexcept { return prepared_; }

private:
    static constexpr double kGainSmoothSeconds = 0.005;
    static constexpr double kMixSmoothSeconds = 0.005;
    static constexpr double kBypassSmoothSeconds = 0.003;

    ParameterSmoother inputGainSmoother_;
    ParameterSmoother outputGainSmoother_;
    ParameterSmoother mixSmoother_;
    ParameterSmoother activeSmoother_;

    Params currentParams_{};
    bool prepared_ = false;
    int maxChannels_ = 0;
    int maxBlockSize_ = 0;
};
} // namespace cratewarmer::dsp
