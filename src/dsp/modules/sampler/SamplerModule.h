#pragma once

#include "dsp/modules/sampler/MPC60Engine.h"
#include "dsp/modules/sampler/S950Engine.h"
#include "dsp/modules/sampler/SP1200Engine.h"

namespace cratewarmer::dsp
{
enum class SamplerModel
{
    SP1200 = 0,
    MPC60 = 1,
    S950 = 2
};

struct SamplerParams
{
    bool enabled = true;
    SamplerModel model = SamplerModel::SP1200;
    SamplerEngineParams engine{};
};

/**
 * Module 02 — SAMPLER wrapper owning the three distinct vintage hardware engines.
 * Performs click-free 10 ms equal-power crossfades when switching models.
 */
class SamplerModule
{
public:
    void prepare(double hostSampleRate);
    void reset() noexcept;
    void setParams(const SamplerParams& params) noexcept;
    void setClockJitterRatio(float jitterRatio) noexcept;

    [[nodiscard]] float processSample(int channel, float input) noexcept;
    void processBuffer(float* const* channelData, int numChannels, int numSamples) noexcept;

private:
    [[nodiscard]] float processModel(SamplerModel model, int channel, float input) noexcept;

    double hostSampleRate_ = 48000.0;
    SamplerParams params_{};
    SamplerModel activeModel_ = SamplerModel::SP1200;
    SamplerModel fadingOutModel_ = SamplerModel::SP1200;

    int crossfadeSamplesTotal_ = 480;
    int crossfadeRemaining_ = 0;

    SP1200Engine sp1200_;
    MPC60Engine mpc60_;
    S950Engine s950_;
};
} // namespace cratewarmer::dsp
