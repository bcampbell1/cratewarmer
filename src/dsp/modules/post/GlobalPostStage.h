#pragma once

#include "dsp/core/BiquadFilter.h"
#include "dsp/core/Oversampler.h"
#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>
#include <cstdint>
#include <vector>

namespace cratewarmer::dsp
{
enum class FxSyncMode
{
    Free = 0,   // Free-running ms ghost grain (fxFreeMs) & proportional warp LFO
    Div1_16 = 1,// 1/16 note ghost grain & 1-beat warp LFO
    Div1_8 = 2, // 1/8 note ghost grain & 2-beat warp LFO
    Div1_8D = 3,// Dotted 1/8 note ghost grain & 3-beat warp LFO
    Div1_4 = 4, // 1/4 note ghost grain & 4-beat (1 bar) warp LFO
    Div1_2 = 5  // 1/2 note ghost grain & 8-beat (2 bar) warp LFO
};

struct GlobalPostParams
{
    float texture = 0.50f; // 0 = Warm, 0.5 = Neutral, 1 = Grit
    float warmth = 0.0f;   // 0 .. 1 (0 = off/neutral)
    float crunch = 0.0f;   // 0 .. 1 (0 = off/neutral)
    float ghost = 0.0f;    // 0 .. 1 (crossfaded micro-reverse swells, zero-latency)
    float ring = 0.0f;     // 0 .. 1 (warm sine ring-mod / AM throb to hollow bells)
    float warp = 0.0f;     // 0 .. 1 (4-stage liquid allpass disperser + wavefolder)
    float sub = 0.0f;      // 0 .. 1 (continuous -1 octave dark vinyl sub-ghost)
    float weight = 0.0f;   // 0 .. 1 (0 = off/neutral)
    float tone = 0.50f;    // 0.5 = flat, <0.5 dark, >0.5 bright
    uint32_t seed = 1987;
    HqMode hqMode = HqMode::Off1x;
    FxSyncMode syncMode = FxSyncMode::Free;
    float fxFreeMs = 220.0f; // 40 .. 1000 ms (used when syncMode == Free)
    double hostBpm = 120.0;
};

/**
 * Independent, always-active post-chain global coloration & creative sample-flip FX.
 * Works even when all 6 main module bays are turned OFF.
 *
 * All 4 creative FX (GHOST, RING, WARP, SUB) are independently controllable,
 * simultaneously stackable, strictly zero-latency / grid-locked, and click-free
 * so chopped samples never drift off-beat.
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
    [[nodiscard]] static float readInterpolated(const std::vector<float>& buf,
                                                int bufLen,
                                                int writePos,
                                                double delaySamples) noexcept;

    double sampleRate_ = 48000.0;
    GlobalPostParams params_{};

    std::array<BiquadFilter, kMaxChannels> weightBell_{};
    std::array<BiquadFilter, kMaxChannels> tiltLow_{};
    std::array<BiquadFilter, kMaxChannels> tiltHigh_{};
    std::array<TptOnePole, kMaxChannels> warmSoftLP_{};
    std::array<TptOnePole, kMaxChannels> ghostLP_{};
    std::array<TptOnePole, kMaxChannels> ghostHP_{};
    std::array<TptOnePole, kMaxChannels> ringLP_{};
    std::array<TptOnePole, kMaxChannels> warpLP_{};
    std::array<TptOnePole, kMaxChannels> subLP_{};
    std::array<DcBlocker, kMaxChannels> dcBlockers_{};

    // Per-stage oversamplers (zero heap allocations; active only when hqMode != Off1x)
    std::array<Oversampler2x, kMaxChannels> warmOs2_{};
    std::array<Oversampler4x, kMaxChannels> warmOs4_{};
    std::array<Oversampler2x, kMaxChannels> crunchOs2_{};
    std::array<Oversampler4x, kMaxChannels> crunchOs4_{};
    std::array<Oversampler2x, kMaxChannels> warpOs2_{};
    std::array<Oversampler4x, kMaxChannels> warpOs4_{};
    std::array<Oversampler2x, kMaxChannels> ringOs2_{};
    std::array<Oversampler4x, kMaxChannels> ringOs4_{};

    // GHOST: dual Hann-windowed reverse circular buffer (pre-allocated up to 1.8 s for tempo sync)
    std::array<std::vector<float>, kMaxChannels> ghostBuf_{};
    int ghostBufLen_ = 1;
    int ghostGrainLen_ = 1;
    int targetGhostGrainLen_ = 1;
    int maxGhostGrainLen_ = 1;
    int ghostWritePos_ = 0;
    double ghostPhase_ = 0.0;
    std::array<float, kMaxChannels> ghostFbState_{};

    // SUB: dual Hann-windowed -1 octave pitch-shifter buffer (~120 ms grain window)
    std::array<std::vector<float>, kMaxChannels> subBuf_{};
    int subBufLen_ = 1;
    int subGrainLen_ = 1;
    int subWritePos_ = 0;
    double subPhase_ = 0.0;

    // RING: mono-linked warm sine modulator
    double ringPhase_ = 0.0;
    ParameterSmoother ringFreqSmooth_{};

    // WARP: 4-stage cascaded first-order allpass disperser + slow wobble LFO
    static constexpr int kWarpStages = 4;
    std::array<std::array<double, kWarpStages>, kMaxChannels> warpX1_{};
    std::array<std::array<double, kWarpStages>, kMaxChannels> warpY1_{};
    double warpLfoPhase_ = 0.0;

    uint64_t rngState_ = 1987ULL;
    uint32_t lastSeed_ = 1987;

    ParameterSmoother texSmooth_{};
    ParameterSmoother warmSmooth_{};
    ParameterSmoother crunchSmooth_{};
    ParameterSmoother ghostSmooth_{};
    ParameterSmoother ringSmooth_{};
    ParameterSmoother warpSmooth_{};
    ParameterSmoother subSmooth_{};
    ParameterSmoother weightSmooth_{};
    ParameterSmoother toneSmooth_{};
    int filterCounter_ = 0;
};
} // namespace cratewarmer::dsp
