#pragma once

#include "dsp/core/BiquadFilter.h"
#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>
#include <cstdint>
#include <vector>

namespace cratewarmer::dsp
{
enum class PostFxMode
{
    Ghost = 0, // Crossfaded micro-reverse swells blended under live audio
    Ring = 1,  // Warm sine ring-modulator / dusty bell & AM tremor
    Warp = 2,  // Liquid 4-stage allpass disperser + smooth wavefolder
    Sub = 3    // Continuous -1 octave dual-grain sub-ghost
};

struct GlobalPostParams
{
    float texture = 0.50f;               // 0 = Warm, 0.5 = Neutral, 1 = Grit
    float warmth = 0.0f;                 // 0 .. 1 (0 = off/neutral)
    float crunch = 0.0f;                 // 0 .. 1 (0 = off/neutral)
    float fxAmount = 0.0f;               // 0 .. 1 (0 = off/neutral; zero-latency!)
    PostFxMode fxMode = PostFxMode::Ghost;
    float weight = 0.0f;                 // 0 .. 1 (0 = off/neutral)
    float tone = 0.50f;                  // 0.5 = flat, <0.5 dark, >0.5 bright
    uint32_t seed = 1987;
};

/**
 * Independent, always-active post-chain global coloration & creative sample-flip FX.
 * Works even when all 6 main module bays are turned OFF.
 *
 * All 4 creative FX modes (GHOST, RING, WARP, SUB) are strictly zero-latency /
 * grid-locked and click-free so chopped samples never drift off-beat.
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
    std::array<TptOnePole, kMaxChannels> fxSoftLP_{};
    std::array<TptOnePole, kMaxChannels> ghostHP_{};
    std::array<DcBlocker, kMaxChannels> dcBlockers_{};

    // GHOST: dual Hann-windowed reverse circular buffer (~220 ms grain window)
    std::array<std::vector<float>, kMaxChannels> ghostBuf_{};
    int ghostBufLen_ = 1;
    int ghostGrainLen_ = 1;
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
    ParameterSmoother fxSmooth_{};
    ParameterSmoother weightSmooth_{};
    ParameterSmoother toneSmooth_{};
    int filterCounter_ = 0;
};
} // namespace cratewarmer::dsp
