#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cratewarmer::dsp
{
/**
 * Double-precision Direct Form II Transposed biquad filter (RBJ Audio EQ Cookbook).
 * Used for musical vintage shelving and proportional-Q peaking EQ curves.
 */
class BiquadFilter
{
public:
    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(1.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        z1_ = 0.0;
        z2_ = 0.0;
    }

    void setLowShelf(double freqHz, double gainDb, double slope = 0.85) noexcept
    {
        const double fc = std::clamp(freqHz, 15.0, 0.45 * sampleRate_);
        const double A = std::pow(10.0, std::clamp(gainDb, -18.0, 18.0) / 40.0);
        const double w0 = 2.0 * std::numbers::pi * fc / sampleRate_;
        const double cosW0 = std::cos(w0);
        const double sinW0 = std::sin(w0);
        const double alpha = sinW0 * 0.5 * std::sqrt(std::max(0.01, (A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0));
        const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;

        const double b0 = A * ((A + 1.0) - (A - 1.0) * cosW0 + twoSqrtAAlpha);
        const double b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosW0);
        const double b2 = A * ((A + 1.0) - (A - 1.0) * cosW0 - twoSqrtAAlpha);
        const double a0 = (A + 1.0) + (A - 1.0) * cosW0 + twoSqrtAAlpha;
        const double a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosW0);
        const double a2 = (A + 1.0) + (A - 1.0) * cosW0 - twoSqrtAAlpha;

        normalize(b0, b1, b2, a0, a1, a2);
    }

    void setHighShelf(double freqHz, double gainDb, double slope = 0.85) noexcept
    {
        const double fc = std::clamp(freqHz, 40.0, 0.45 * sampleRate_);
        const double A = std::pow(10.0, std::clamp(gainDb, -18.0, 18.0) / 40.0);
        const double w0 = 2.0 * std::numbers::pi * fc / sampleRate_;
        const double cosW0 = std::cos(w0);
        const double sinW0 = std::sin(w0);
        const double alpha = sinW0 * 0.5 * std::sqrt(std::max(0.01, (A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0));
        const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;

        const double b0 = A * ((A + 1.0) + (A - 1.0) * cosW0 + twoSqrtAAlpha);
        const double b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosW0);
        const double b2 = A * ((A + 1.0) + (A - 1.0) * cosW0 - twoSqrtAAlpha);
        const double a0 = (A + 1.0) - (A - 1.0) * cosW0 + twoSqrtAAlpha;
        const double a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosW0);
        const double a2 = (A + 1.0) - (A - 1.0) * cosW0 - twoSqrtAAlpha;

        normalize(b0, b1, b2, a0, a1, a2);
    }

    void setPeakingEQ(double freqHz, double q, double gainDb) noexcept
    {
        const double fc = std::clamp(freqHz, 20.0, 0.45 * sampleRate_);
        const double safeQ = std::clamp(q, 0.15, 12.0);
        const double A = std::pow(10.0, std::clamp(gainDb, -18.0, 18.0) / 40.0);
        const double w0 = 2.0 * std::numbers::pi * fc / sampleRate_;
        const double cosW0 = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * safeQ);

        const double b0 = 1.0 + alpha * A;
        const double b1 = -2.0 * cosW0;
        const double b2 = 1.0 - alpha * A;
        const double a0 = 1.0 + alpha / A;
        const double a1 = -2.0 * cosW0;
        const double a2 = 1.0 - alpha / A;

        normalize(b0, b1, b2, a0, a1, a2);
    }

    [[nodiscard]] double process(double x) noexcept
    {
        const double y = b0_ * x + z1_;
        z1_ = b1_ * x - a1_ * y + z2_;
        z2_ = b2_ * x - a2_ * y;
        if (!std::isfinite(y) || !std::isfinite(z1_) || !std::isfinite(z2_))
        {
            reset();
            return 0.0;
        }
        return y;
    }

private:
    void normalize(double b0, double b1, double b2, double a0, double a1, double a2) noexcept
    {
        const double invA0 = 1.0 / a0;
        b0_ = b0 * invA0;
        b1_ = b1 * invA0;
        b2_ = b2 * invA0;
        a1_ = a1 * invA0;
        a2_ = a2 * invA0;
    }

    double sampleRate_ = 48000.0;
    double b0_ = 1.0, b1_ = 0.0, b2_ = 0.0;
    double a1_ = 0.0, a2_ = 0.0;
    double z1_ = 0.0, z2_ = 0.0;
};
} // namespace cratewarmer::dsp
