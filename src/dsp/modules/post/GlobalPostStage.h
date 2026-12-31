#pragma once

#include "dsp/core/BiquadFilter.h"
#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>
#include <cstdint>

namespace chonkbox::dsp
{
struct GlobalPostParams
{
    float texture = 0.50f; // 0 = Warm, 0.5 = Neutral, 1 = Grit
    float warmth = 0.0f;   // 0 .. 1 (0 = off/neutral)
    float crunch = 0.0f;   // 0 .. 1 (0 = off/neutral)
    float glitch = 0.0f;   // 0 .. 1 (0 = off/neutral; strictly in-place/zero-latency!)
    float weight = 0.0f;   // 0 .. 1 (0 = off/neutral)
    float tone = 0.50f;    // 0 .. 1 (0.5 = flat, <0.5 dark, >0.5 bright)
    uint32_t seed = 1987;
};

/**
 * Independent, always-active post-chain global coloration & creative glitch stage.
 * Works even when all 6 main module bays are turned OFF.
 *
 * Strictly zero-latency / in-place timing so chopped samples stay locked to the grid!
 */
class GlobalPostStage
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare(double sampleRate);
    void reset() noexcept;
    void setParams(const GlobalPostParams& params) noexcept;

    void processFrame(std::array<float, 2>& frame, int numChannels) noexcept;

private:
    void updateFilters() noexcept;

    double sampleRate_ = 48000.0;
    GlobalPostParams params_{};

    std::array<BiquadFilter, kMaxChannels> weightBell_{};
    std::array<BiquadFilter, kMaxChannels> tiltLow_{};
    std::array<BiquadFilter, kMaxChannels> tiltHigh_{};
    std::array<TptOnePole, kMaxChannels> warmSoftLP_{};
    std::array<DcBlocker, kMaxChannels> dcBlockers_{};

    // Zero-latency in-place micro-glitch state (sample hold + micro-dropout + bit mask)
    std::array<float, kMaxChannels> glitchHold_{};
    int glitchHoldRemaining_ = 0;
    int glitchDropRemaining_ = 0;
    uint64_t rngState_ = 1987ULL;
    uint32_t lastSeed_ = 1987;

    ParameterSmoother texSmooth_{};
    ParameterSmoother warmSmooth_{};
    ParameterSmoother crunchSmooth_{};
    ParameterSmoother glitchSmooth_{};
    ParameterSmoother weightSmooth_{};
    ParameterSmoother toneSmooth_{};
    int filterCounter_ = 0;
};
} // namespace chonkbox::dsp
