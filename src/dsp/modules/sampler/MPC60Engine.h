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
 * Akai MPC60 inspired sampler DSP architecture.
 *
 * Verified anchors:
 * - Fixed 40.0 kHz sample clock (35.84 MHz / 896), 20 Hz - 18 kHz bandwidth
 * - Proprietary 12-bit non-linear companding format (via pluggable IMPC60CompanderCurve)
 * - 18 kHz LC anti-alias & reconstruction filters (258BLR-5326N)
 * - Complementary pre/de-emphasis aligned to MAME L4003 pole (~3,066.8 Hz)
 */
class MPC60Engine
{
public:
    static constexpr double kNominalRateHz = 40000.0;
    static constexpr double kL4003PoleHz = 3066.8;
    static constexpr double kL4003ZeroHz = 14800.0;
    static constexpr double kLcCutoffHz = 18000.0;
    static constexpr int kMaxChannels = 2;

    void prepare(double hostSampleRate);
    void reset() noexcept;
    void setParams(const SamplerEngineParams& params) noexcept;
    void setClockJitterRatio(float jitterRatio) noexcept { params_.clockJitterRatio = jitterRatio; }

    /** Allows dropping in a future measured/verified hardware companding curve. */
    void setCompanderCurve(const IMPC60CompanderCurve* customCurve) noexcept;

    [[nodiscard]] float processSample(int channel, float input) noexcept;

private:
    double hostSampleRate_ = 48000.0;
    SamplerEngineParams params_{};

    Segmented12BitCompander defaultCompander_{};
    const IMPC60CompanderCurve* activeCompander_ = &defaultCompander_;

    std::array<SampleClock, kMaxChannels> clocks_{};
    std::array<float, kMaxChannels> heldSamples_{};
    std::array<Butterworth6LPF, kMaxChannels> preLcFilters_{};
    std::array<Butterworth6LPF, kMaxChannels> postLcFilters_{};
    std::array<FirstOrderEmphasis, kMaxChannels> preEmphasis_{};
    std::array<FirstOrderEmphasis, kMaxChannels> deEmphasis_{};
    std::array<DcBlocker, kMaxChannels> dcBlockers_{};
    std::array<uint64_t, kMaxChannels> rngStates_{ 0x60a0c601ULL, 0x60a0c602ULL };
};
} // namespace cratewarmer::dsp
