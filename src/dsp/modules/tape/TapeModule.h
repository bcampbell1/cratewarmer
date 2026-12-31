#pragma once

#include "dsp/core/BiquadFilter.h"
#include "dsp/core/Oversampler.h"
#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>

namespace cratewarmer::dsp
{
enum class TapePersonality
{
    Studio = 0,    // Clean wide-band mastering feel, delicate glue
    Vintage = 1,   // Balanced 1970s multitrack warmth (default)
    Saturated = 2  // Hot driven reel / cassette density
};

enum class TapeSpeed
{
    Ips7_5 = 0,  // Warm, pronounced low head bump, darker top end
    Ips15 = 1,   // Classic balanced studio punch
    Ips30 = 2    // Tighter sub, airy extended highs
};

struct TapeParams
{
    bool enabled = true;
    TapePersonality personality = TapePersonality::Vintage;
    TapeSpeed speed = TapeSpeed::Ips15;
    float drive = 0.30f;      // 0 .. 1
    float bias = 0.50f;       // 0 = under-biased grit, 0.5 = optimal, 1 = over-biased smooth/dark
    float harmonics = 0.35f;  // 0 .. 1 (even/odd harmonic balance & asymmetry)
    float lowEmph = 0.35f;    // 0 .. 1 (head bump intensity)
    float highEmph = 0.50f;   // 0 .. 1 (0 = warm/dark, 0.5 = balanced, 1 = bright/open)
    float comp = 0.25f;       // 0 .. 1 (program-dependent tape compression/density)
    float mix = 0.80f;        // 0 .. 1
};

/**
 * Module 01 — TAPE: Analog reel-to-reel tape machine coloration.
 *
 * Informed by Jatin Chowdhury's DAFx-19 physical tape modeling concepts:
 * - Speed-dependent head bump and HF spacing/gap loss
 * - Complementary pre/de-emphasis
 * - Stateful hysteresis-inspired magnetic saturation (2x oversampled, bounded ODE)
 * - Program-dependent flux compression and parallel Tape Mix
 */
class TapeModule
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare(double sampleRate);
    void reset() noexcept;
    void setParams(const TapeParams& params) noexcept;

    [[nodiscard]] float processSample(int channel, float input) noexcept;

private:
    struct HysteresisState
    {
        double M = 0.0;
        double H_prev = 0.0;
        double dM_prev = 0.0;

        void reset() noexcept
        {
            M = 0.0;
            H_prev = 0.0;
            dM_prev = 0.0;
        }
    };

    void updateToneFilters() noexcept;
    [[nodiscard]] double processHysteresis(size_t ch, double H, double k, double c,
                                           double alpha, double M_s, double biasOffset) noexcept;

    double sampleRate_ = 48000.0;
    double osRate_ = 96000.0;
    TapeParams params_{};

    std::array<Oversampler2x, kMaxChannels> oversamplers_{};
    std::array<Oversampler2x, kMaxChannels> dryOversamplers_{};
    std::array<HysteresisState, kMaxChannels> hyst_{};
    std::array<BiquadFilter, kMaxChannels> headBump_{};
    std::array<BiquadFilter, kMaxChannels> preEmph_{};
    std::array<BiquadFilter, kMaxChannels> deEmph_{};
    std::array<TptOnePole, kMaxChannels> hfLoss_{};
    std::array<DcBlocker, kMaxChannels> dcBlockers_{};
    std::array<double, kMaxChannels> compEnv_{};

    ParameterSmoother driveSmooth_{};
    ParameterSmoother biasSmooth_{};
    ParameterSmoother harmSmooth_{};
    ParameterSmoother lowEmphSmooth_{};
    ParameterSmoother highEmphSmooth_{};
    ParameterSmoother compSmooth_{};
    ParameterSmoother mixSmooth_{};
    ParameterSmoother activeSmooth_{};
    int filterUpdateCounter_ = 0;
};
} // namespace cratewarmer::dsp
