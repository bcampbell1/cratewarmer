#pragma once

#include "dsp/core/Quantizer.h"
#include "dsp/core/SampleClock.h"
#include "dsp/core/TptFilters.h"
#include "dsp/modules/sampler/SP1200Engine.h"

#include <array>
#include <cstdint>

namespace cratewarmer::dsp
{
/**
 * Akai S950 inspired sampler DSP architecture.
 *
 * Verified anchors:
 * - Variable 7.5 kHz - 48.0 kHz sampling rate, up to 19.2 kHz bandwidth (~0.40 * Fs)
 * - 12-bit linear storage with 16-bit internal processing
 * - Hot-input asymmetric soft clipping (classic Akai input overload)
 * - Tracking 6th-order (-36 dB/octave) Butterworth MF6-50 filters (pre & post)
 */
class S950Engine
{
public:
    static constexpr double kMinRateHz = 7500.0;
    static constexpr double kMaxRateHz = 48000.0;
    static constexpr double kBandwidthRatio = 0.40; // 19.2 kHz @ 48 kHz, 3.0 kHz @ 7.5 kHz
    static constexpr int kMaxChannels = 2;

    void prepare(double hostSampleRate);
    void reset() noexcept;
    void setParams(const SamplerEngineParams& params) noexcept;
    void setClockJitterRatio(float jitterRatio) noexcept { params_.clockJitterRatio = jitterRatio; }

    [[nodiscard]] float processSample(int channel, float input) noexcept;

private:
    double hostSampleRate_ = 48000.0;
    SamplerEngineParams params_{};

    std::array<SampleClock, kMaxChannels> clocks_{};
    std::array<float, kMaxChannels> heldSamples_{};
    std::array<Butterworth6LPF, kMaxChannels> preButterworth_{};
    std::array<Butterworth6LPF, kMaxChannels> postButterworth_{};
    std::array<DcBlocker, kMaxChannels> dcBlockers_{};
    std::array<uint64_t, kMaxChannels> rngStates_{ 0x950a9501ULL, 0x950a9502ULL };
};
} // namespace cratewarmer::dsp
