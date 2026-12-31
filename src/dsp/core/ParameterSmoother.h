#pragma once

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
/**
 * Real-time safe one-pole exponential parameter smoother.
 * Snaps to the exact target once within epsilon so null tests hit unity cleanly.
 */
class ParameterSmoother
{
public:
    void prepare(double sampleRate, double timeConstantSeconds) noexcept
    {
        const double safeRate = std::max(1.0, sampleRate);
        const double safeTime = std::max(1.0e-5, timeConstantSeconds);
        coeff_ = static_cast<float>(std::exp(-1.0 / (safeRate * safeTime)));
        oneMinusCoeff_ = 1.0f - coeff_;
    }

    void setTargetValue(float newTarget) noexcept
    {
        target_ = std::isfinite(newTarget) ? newTarget : target_;
    }

    void setCurrentAndTargetValue(float value) noexcept
    {
        if (!std::isfinite(value))
            return;
        current_ = value;
        target_ = value;
    }

    [[nodiscard]] float getCurrentValue() const noexcept { return current_; }
    [[nodiscard]] float getTargetValue() const noexcept { return target_; }
    [[nodiscard]] bool isSmoothing() const noexcept
    {
        return std::abs(target_ - current_) > kSnapEpsilon;
    }

    [[nodiscard]] float getNextValue() noexcept
    {
        if (!isSmoothing())
        {
            current_ = target_;
            return current_;
        }

        current_ = target_ + coeff_ * (current_ - target_);
        if (std::abs(target_ - current_) <= kSnapEpsilon)
            current_ = target_;
        return current_;
    }

    void advance() noexcept { (void)getNextValue(); }

    void skip(int numSamples) noexcept
    {
        if (numSamples <= 0 || !isSmoothing())
        {
            current_ = target_;
            return;
        }
        const float decay = std::pow(coeff_, static_cast<float>(numSamples));
        current_ = target_ + decay * (current_ - target_);
        if (std::abs(target_ - current_) <= kSnapEpsilon)
            current_ = target_;
    }

private:
    static constexpr float kSnapEpsilon = 1.0e-6f;

    float coeff_ = 0.0f;
    float oneMinusCoeff_ = 1.0f;
    float current_ = 0.0f;
    float target_ = 0.0f;
};
} // namespace cratewarmer::dsp
