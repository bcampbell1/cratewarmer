#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cratewarmer::dsp
{
enum class QuantizationMode
{
    Classic = 0, // Mid-tread symmetric quantization (clean zero crossing)
    MidRise = 1, // Mid-rise quantization (vintage converter zero-crossing grit)
    Dithered = 2, // TPDF dithered mid-tread (smoother tails, lower distortion)
    HardClip = 3 // Truncation + tighter digital rail clipping
};

/** Deterministic SplitMix64 PRNG for repeatable TPDF dithering and randomization. */
[[nodiscard]] inline uint64_t nextRandomUint64(uint64_t& state) noexcept
{
    uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

/** Uniform float in [-0.5, 0.5). */
[[nodiscard]] inline float nextUniformBipolar(uint64_t& state) noexcept
{
    constexpr double kScale = 1.0 / static_cast<double>(1ULL << 53);
    const double u = static_cast<double>(nextRandomUint64(state) >> 11) * kScale;
    return static_cast<float>(u - 0.5);
}

/** Triangular PDF dither in [-1.0, 1.0) (in LSB units). */
[[nodiscard]] inline float nextTpdfDither(uint64_t& state) noexcept
{
    return nextUniformBipolar(state) + nextUniformBipolar(state);
}

/**
 * Linear bit-depth quantizer supporting continuous effective bit depths (4..24 bits).
 */
[[nodiscard]] inline float quantizeLinear(float input,
                                          float bitDepth,
                                          QuantizationMode mode,
                                          uint64_t& rngState) noexcept
{
    const float clampedBits = std::clamp(bitDepth, 4.0f, 24.0f);
    const float levels = std::pow(2.0f, clampedBits - 1.0f);
    const float clampedIn = std::clamp(input, -1.0f, 1.0f);

    float scaled = clampedIn * levels;
    float q = 0.0f;

    switch (mode)
    {
        case QuantizationMode::Classic:
            q = std::round(scaled);
            break;
        case QuantizationMode::MidRise:
            q = std::floor(scaled) + 0.5f;
            break;
        case QuantizationMode::Dithered:
            q = std::round(scaled + nextTpdfDither(rngState));
            break;
        case QuantizationMode::HardClip:
            // Truncation toward zero mimics basic vintage digital converters.
            q = std::trunc(std::clamp(scaled * 1.15f, -levels, levels - 1.0f));
            break;
    }

    return std::clamp(q / levels, -1.0f, 1.0f);
}

/**
 * Pluggable interface for Akai MPC60 12-bit non-linear companding curves.
 * Exact factory ROM lookup table is proprietary and unverified publicly;
 * isolating this interface allows dropping in measured curves without
 * altering MPC60Engine.
 */
class IMPC60CompanderCurve
{
public:
    virtual ~IMPC60CompanderCurve() = default;
    [[nodiscard]] virtual float process(float input,
                                        float effectiveBits,
                                        QuantizationMode mode,
                                        uint64_t& rngState) const noexcept = 0;
};

/**
 * Transparent segmented floating-point (exponent + signed mantissa) companding
 * approximation targeting ~12-bit non-linear storage from a 16-bit ADC range.
 *
 * Qualitative match to verified MPC60 design goal:
 * - Quiet passages get finer quantization steps (lower noise floor than linear 12-bit).
 * - Loud peaks get coarser quantization steps (punchy dynamic texture).
 */
class Segmented12BitCompander final : public IMPC60CompanderCurve
{
public:
    [[nodiscard]] float process(float input,
                                float effectiveBits,
                                QuantizationMode mode,
                                uint64_t& rngState) const noexcept override
    {
        const float absIn = std::abs(std::clamp(input, -1.0f, 1.0f));
        if (absIn < 1.0e-7f)
            return 0.0f;

        const float sign = (input < 0.0f) ? -1.0f : 1.0f;

        // 3-bit exponent (8 ranges: 0..7) expanding effective low-level precision.
        // At effectiveBits = 12, mantissa has 8 bits (1 sign + 3 exp + 8 mant = 12 bits).
        const float mantissaBits = std::clamp(effectiveBits - 4.0f, 2.0f, 16.0f);
        const float mantissaSteps = std::pow(2.0f, mantissaBits);

        int exponent = 0;
        (void)std::frexp(absIn, &exponent); // absIn = norm * 2^exponent, norm in [0.5, 1)
        // Clamp exponent shift so quiet signals below -48 dBFS drop cleanly into subnormal segment 0.
        constexpr int kMinExponent = -6;
        const int clampedExp = std::max(exponent, kMinExponent);
        const float segScale = std::ldexp(1.0f, clampedExp); // 2^clampedExp
        const float segNorm = absIn / segScale;            // [0.5, 1.0) normal, [0, 0.5) subnormal

        float scaled = segNorm * mantissaSteps;
        float q = 0.0f;
        switch (mode)
        {
            case QuantizationMode::Classic:
                q = std::round(scaled);
                break;
            case QuantizationMode::MidRise:
                q = std::floor(scaled) + 0.5f;
                break;
            case QuantizationMode::Dithered:
                q = std::round(scaled + nextTpdfDither(rngState));
                break;
            case QuantizationMode::HardClip:
                q = std::trunc(std::clamp(scaled * 1.12f, 0.0f, mantissaSteps));
                break;
        }

        const float reconstructed = (q / mantissaSteps) * segScale;
        return std::clamp(sign * reconstructed, -1.0f, 1.0f);
    }

    // Unused helper keeps warning clean if callers check norm later.
    [[maybe_unused]] static float unusedHelper() noexcept { return 0.0f; }
};
} // namespace cratewarmer::dsp
