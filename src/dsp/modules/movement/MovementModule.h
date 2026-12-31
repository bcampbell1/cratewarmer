#pragma once

#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>
#include <cstdint>
#include <vector>

namespace cratewarmer::dsp
{
struct MovementParams
{
    bool enabled = true;
    float wow = 0.15f;             // 0 .. 1 (slow pitch wobble ~0.55 Hz)
    float flutter = 0.10f;         // 0 .. 1 (fast capstan modulation ~6.2 Hz)
    float drift = 0.15f;           // 0 .. 1 (ultra-slow analog wander)
    float noise = 0.0f;            // 0 .. 1 (subtle pink tape hiss / vinyl dust)
    float clockInstability = 0.0f; // 0 .. 1 (micro-jitter sent to Sampler clock)
    float width = 0.50f;           // 0 .. 1 (0.5 = neutral stereo, 0 = mono, 1 = wide)
    uint32_t seed = 1987;          // Deterministic PRNG seed for repeatable bounces
};

/**
 * Module 06 — MOVEMENT: Cubic-interpolated wow/flutter/drift, analog noise floor,
 * stereo width, clock instability bus (for SamplerModule), and repeatable randomization.
 */
class MovementModule
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare(double sampleRate);
    void reset() noexcept;
    void setParams(const MovementParams& params) noexcept;

    /** Processes one frame in-place (stereo-aware for width & phase offset). */
    void processFrame(float* const* channelData, int numChannels, int sampleIndex) noexcept;

    /** Bounded jitter ratio fed directly into Module 02 (Sampler clock accumulator). */
    [[nodiscard]] float getClockJitterRatio() const noexcept { return currentJitterRatio_; }

private:
    [[nodiscard]] double readCubic(size_t ch, double delaySamples) const noexcept;
    void advanceModulation() noexcept;

    double sampleRate_ = 48000.0;
    MovementParams params_{};

    std::array<std::vector<float>, kMaxChannels> delayBuf_{};
    int delayMask_ = 0;
    int writePos_ = 0;

    double wowPhase_ = 0.0;
    double flutterPhaseA_ = 0.0;
    double flutterPhaseB_ = 0.0;
    double driftState_ = 0.0;
    double driftTarget_ = 0.0;
    int driftCounter_ = 0;

    std::array<double, kMaxChannels> pinkState0_{};
    std::array<double, kMaxChannels> pinkState1_{};
    std::array<double, kMaxChannels> pinkState2_{};
    std::array<TptOnePole, kMaxChannels> noiseLP_{};

    uint64_t rngState_ = 1987ULL;
    uint32_t lastSeed_ = 1987;
    float currentJitterRatio_ = 0.0f;

    ParameterSmoother wowSmooth_{};
    ParameterSmoother flutterSmooth_{};
    ParameterSmoother driftSmooth_{};
    ParameterSmoother noiseSmooth_{};
    ParameterSmoother jitterSmooth_{};
    ParameterSmoother widthSmooth_{};
    ParameterSmoother activeSmooth_{};
};
} // namespace cratewarmer::dsp
