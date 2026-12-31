#pragma once

#include "dsp/core/ParameterSmoother.h"
#include "dsp/modules/dynamics/DynamicsModule.h"
#include "dsp/modules/movement/MovementModule.h"
#include "dsp/modules/sampler/SamplerModule.h"
#include "dsp/modules/saturation/SaturationModule.h"
#include "dsp/modules/tape/TapeModule.h"
#include "dsp/modules/tone/ToneModule.h"

namespace chonkbox::dsp
{
/**
 * Main CHONKBOX real-time DSP engine (Phase 3 — all 6 independent modules).
 *
 * Balanced Vintage default chain:
 *   Input Gain -> Tone (Pre/Split) -> Tape -> Sampler -> Saturation
 *              -> Tone (Post/Split) -> Dynamics -> Movement -> Mix -> Output Gain
 *
 * Movement clock instability feeds directly into Sampler's clock accumulator.
 * Zero heap allocations in process(), zero latency.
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

        TapeParams tape{};
        SamplerParams sampler{};
        SaturationParams saturation{};
        ToneParams tone{};
        DynamicsParams dynamics{};
        MovementParams movement{};
    };

    void prepare(double sampleRate, int maxBlockSize, int maxChannels);
    void reset() noexcept;
    void setParams(const Params& params) noexcept;

    void process(float* const* channelData, int numChannels, int numSamples) noexcept;

    [[nodiscard]] int getLatencySamples() const noexcept { return 0; }
    [[nodiscard]] bool isPrepared() const noexcept { return prepared_; }
    [[nodiscard]] float getGainReductionDb() const noexcept { return dynamics_.getGainReductionDb(); }

private:
    static constexpr double kGainSmoothSeconds = 0.005;
    static constexpr double kMixSmoothSeconds = 0.005;
    static constexpr double kBypassSmoothSeconds = 0.003;

    ParameterSmoother inputGainSmoother_;
    ParameterSmoother outputGainSmoother_;
    ParameterSmoother mixSmoother_;
    ParameterSmoother activeSmoother_;

    TapeModule tape_;
    SamplerModule sampler_;
    SaturationModule saturation_;
    ToneModule tone_;
    DynamicsModule dynamics_;
    MovementModule movement_;

    Params currentParams_{};
    bool prepared_ = false;
    int maxChannels_ = 0;
    int maxBlockSize_ = 0;
};
} // namespace chonkbox::dsp
