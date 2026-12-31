#pragma once

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
inline constexpr float kMinGainDb = -60.0f;
inline constexpr float kMaxGainDb = 24.0f;
inline constexpr float kSilenceFloorDb = -100.0f;

/** Replaces NaN or infinite values with zero to protect the audio path. */
[[nodiscard]] inline float sanitizeSample(float sample) noexcept
{
    return std::isfinite(sample) ? sample : 0.0f;
}

/** Clamps a float cleanly to [minVal, maxVal]. */
[[nodiscard]] inline float clampValue(float value, float minVal, float maxVal) noexcept
{
    return std::clamp(value, minVal, maxVal);
}

/** Converts decibels to linear gain, returning 0.0f at or below kSilenceFloorDb. */
[[nodiscard]] inline float dbToLinear(float db) noexcept
{
    if (!std::isfinite(db) || db <= kSilenceFloorDb)
        return 0.0f;
    return std::pow(10.0f, db * 0.05f);
}

/** Converts linear gain to decibels, floored at kSilenceFloorDb. */
[[nodiscard]] inline float linearToDb(float linear) noexcept
{
    if (!std::isfinite(linear) || linear <= 0.0f)
        return kSilenceFloorDb;
    return std::max(kSilenceFloorDb, 20.0f * std::log10(linear));
}
} // namespace cratewarmer::dsp
