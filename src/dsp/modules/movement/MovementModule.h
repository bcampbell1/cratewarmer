#pragma once

#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace cratewarmer::dsp
{
enum class NoiseFlavor
{
    TapeHiss = 0,
    VinylCrackle = 1,
    CrateDust = 2,
    AmpHum = 3
};

struct MovementParams
{
    bool enabled = true;
    float wow = 0.15f;             // 0 .. 1 (slow pitch wobble ~0.55 Hz)
    float flutter = 0.10f;         // 0 .. 1 (fast capstan modulation ~6.2 Hz)
    float drift = 0.15f;           // 0 .. 1 (ultra-slow analog wander)
    float noise = 0.0f;            // 0 .. 1 (vintage noise/dust with signal-following auto-ducking)
    NoiseFlavor noiseFlavor = NoiseFlavor::TapeHiss;
    float clockInstability = 0.0f; // 0 .. 1 (micro-jitter sent to Sampler clock)
    float width = 0.50f;           // 0 .. 1 (0.5 = neutral stereo, 0 = mono, 1 = wide)
    uint32_t seed = 1987;          // Deterministic PRNG seed for repeatable bounces
};

/**
 * Module 06 — MOVEMENT: Cubic-interpolated wow/flutter/drift, selectable vintage noise
 * textures with signal-following breathing, stereo width, clock instability bus, and
 * deterministic PRNG seed.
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

    /** True when pitch modulation (wow/flutter/drift) is enabled and introducing base delay. */
    [[nodiscard]] bool isPitchModActive() const noexcept
    {
        return params_.enabled
            && (params_.wow > 1.0e-4f || params_.flutter > 1.0e-4f || params_.drift > 1.0e-4f);
    }

    /** Exact integer-sample nominal latency introduced by the pitch-modulation delay line. */
    [[nodiscard]] int getLatencySamples() const noexcept
    {
        return isPitchModActive() ? baseDelaySamples_ : 0;
    }

    /** Bounded jitter ratio fed directly into Module 02 (Sampler clock accumulator). */
    [[nodiscard]] float getClockJitterRatio() const noexcept { return currentJitterRatio_; }

    /** Lock-free visual sparkle pulse when vinyl crackle / crate dust pops fire (0..1). */
    [[nodiscard]] float getDustSparkle() const noexcept { return dustSparkle_.load(std::memory_order_relaxed); }

private:
    [[nodiscard]] double readCubic(size_t ch, double delaySamples) const noexcept;
    void advanceModulation() noexcept;

    double sampleRate_ = 48000.0;
    MovementParams params_{};

    std::array<std::vector<float>, kMaxChannels> delayBuf_{};
    int delayMask_ = 0;
    int writePos_ = 0;
    int baseDelaySamples_ = 288;

    double wowPhase_ = 0.0;
    double flutterPhaseA_ = 0.0;
    double flutterPhaseB_ = 0.0;
    double humPhase_ = 0.0;
    double driftState_ = 0.0;
    double driftTarget_ = 0.0;
    int driftCounter_ = 0;

    // Signal-following noise envelope (breathes with audio, ducks subtly during silence)
    double signalEnv_ = 0.0;
    double envAttackCoeff_ = 0.99;
    double envReleaseCoeff_ = 0.999;

    std::array<double, kMaxChannels> pinkState0_{};
    std::array<double, kMaxChannels> pinkState1_{};
    std::array<double, kMaxChannels> pinkState2_{};
    std::array<double, kMaxChannels> crackleState_{};
    std::array<TptOnePole, kMaxChannels> noiseLP_{};
    std::array<TptOnePole, kMaxChannels> crackleHP_{};

    uint64_t rngState_ = 1987ULL;
    uint32_t lastSeed_ = 1987;
    float currentJitterRatio_ = 0.0f;
    double sparkleDecay_ = 0.0;
    std::atomic<float> dustSparkle_{ 0.0f };

    ParameterSmoother wowSmooth_{};
    ParameterSmoother flutterSmooth_{};
    ParameterSmoother driftSmooth_{};
    ParameterSmoother noiseSmooth_{};
    ParameterSmoother jitterSmooth_{};
    ParameterSmoother widthSmooth_{};
    ParameterSmoother activeSmooth_{};
};
} // namespace cratewarmer::dsp
