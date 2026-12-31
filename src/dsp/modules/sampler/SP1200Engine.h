#pragma once

#include "dsp/core/Quantizer.h"
#include "dsp/core/SampleClock.h"
#include "dsp/core/TptFilters.h"

#include <array>
#include <cstdint>

namespace cratewarmer::dsp
{
enum class Sp1200OutputMode
{
    Out1_2_DynamicSSM2044 = 0, // Dynamic 4-pole resonant VCF with ~5 ms env attack
    Out3_6_StaticLPF = 1,      // Fixed TL084 active LPF (provisional voicing)
    Out7_8_Unfiltered = 2      // Raw direct sample-and-hold output
};

struct SamplerEngineParams
{
    float bitDepth = 12.0f;
    float sampleRateHz = 26040.0f;
    float recon = 0.65f; // 0 = raw ZOH edge, 1 = full analog reconstruction filter
    float alias = 0.50f; // 0 = anti-aliased/cleaner, 1 = open raw aliasing/grit
    float resample = 0.0f; // 0 = 1x nominal, 1 = 45 rpm pitched-down (-12 st) clock foldover artifact
    QuantizationMode quantMode = QuantizationMode::Classic;
    Sp1200OutputMode spOutMode = Sp1200OutputMode::Out1_2_DynamicSSM2044;
    float clockJitterRatio = 0.0f; // Hook for Module 06 (Movement)
};

/**
 * E-mu SP-1200 inspired sampler DSP architecture.
 *
 * Verified anchors:
 * - Fixed 26,040 Hz nominal clock, 12-bit linear PCM
 * - Zero-order-hold sample-and-hold clock (word skip/repeat pitch aliasing)
 * - Selectable output filter banks (SSM2044 dynamic 4-pole, static LPF, unfiltered)
 */
class SP1200Engine
{
public:
    static constexpr double kNominalRateHz = 26040.0;
    static constexpr int kMaxChannels = 2;

    void prepare(double hostSampleRate);
    void reset() noexcept;
    void setParams(const SamplerEngineParams& params) noexcept;
    void setClockJitterRatio(float jitterRatio) noexcept { params_.clockJitterRatio = jitterRatio; }

    [[nodiscard]] float processSample(int channel, float input) noexcept;

private:
    double hostSampleRate_ = 48000.0;
    SamplerEngineParams params_{};

    double envAttackCoeff_ = 0.0;
    double envReleaseCoeff_ = 0.0;

    std::array<SampleClock, kMaxChannels> clocks_{};
    std::array<float, kMaxChannels> heldSamples_{};
    std::array<double, kMaxChannels> envState_{};
    std::array<TptOnePole, kMaxChannels> preAliasFilters_{};
    std::array<FourPoleLadderLPF, kMaxChannels> dynamicFilters_{};
    std::array<FourPoleLadderLPF, kMaxChannels> staticFilters_{};
    std::array<DcBlocker, kMaxChannels> dcBlockers_{};
    std::array<uint64_t, kMaxChannels> rngStates_{ 0x51a12001ULL, 0x51a12002ULL };
};
} // namespace cratewarmer::dsp
