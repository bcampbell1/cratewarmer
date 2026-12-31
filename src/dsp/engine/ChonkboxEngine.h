#pragma once

#include "dsp/core/ParameterSmoother.h"
#include "dsp/modules/sampler/SamplerModule.h"

namespace chonkbox::dsp
{
/**
 * Main CHONKBOX real-time DSP engine (Phase 2).
 * Chains smoothed input gain -> Module 02 (Sampler) -> dry/wet mix -> output gain ->
 * click-free global bypass crossfade, with zero callback allocations and zero latency.
 */
class ChonkboxEngine
{
public:
    struct Params
    {
        float inputGainDb = 0.0f;
        float outputGainDb = 0.0f;
        float mix = 1.0f;
        bool bypassed = false;
        SamplerParams sampler{};
    };

    void prepare(double sampleRate, int maxBlockSize, int maxChannels);
    void reset() noexcept;
    void setParams(const Params& params) noexcept;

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

    SamplerModule sampler_;
    Params currentParams_{};
    bool prepared_ = false;
    int maxChannels_ = 0;
    int maxBlockSize_ = 0;
};
} // namespace chonkbox::dsp
