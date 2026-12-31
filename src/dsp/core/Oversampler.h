#pragma once

#include <array>
#include <cmath>

namespace cratewarmer::dsp
{
enum class HqMode
{
    Off1x = 0, // 1x base rate on post/dynamics/clip (Tape & Sat stay 2x)
    Hq2x  = 1, // 2x oversampling across post-chain non-linearities, dynamics rounding & soft clip
    Hq4x  = 2  // 4x oversampling across saturation, post-chain non-linearities, dynamics rounding & soft clip
};

/**
 * Exact 2x polyphase halfband IIR allpass oversampler (HIIR-style topology).
 * Each section implements H(z) = (a + z^-2) / (1 + a*z^-2).
 * Flat passband, steep alias rejection, zero heap allocations, minimal phase delay.
 */
class Oversampler2x
{
public:
    void reset() noexcept
    {
        for (auto& s : upA_) s.reset();
        for (auto& s : upB_) s.reset();
        for (auto& s : downA_) s.reset();
        for (auto& s : downB_) s.reset();
        downPrev_ = 0.0;
    }

    /** Upsamples one base-rate sample into two 2x-rate samples. */
    void upsample(double input, double& out0, double& out1) noexcept
    {
        double a = input;
        double b = input;
        for (size_t i = 0; i < kCoeffA.size(); ++i)
        {
            a = upA_[i].process(a, kCoeffA[i]);
            b = upB_[i].process(b, kCoeffB[i]);
        }
        out0 = a;
        out1 = b;
    }

    /** Downsamples two 2x-rate samples back into one base-rate sample. */
    [[nodiscard]] double downsample(double in0, double in1) noexcept
    {
        double a = in0;
        double b = downPrev_;
        downPrev_ = in1;
        for (size_t i = 0; i < kCoeffA.size(); ++i)
        {
            a = downA_[i].process(a, kCoeffA[i]);
            b = downB_[i].process(b, kCoeffB[i]);
        }
        const double y = 0.5 * (a + b);
        return std::isfinite(y) ? y : 0.0;
    }

private:
    struct Allpass2
    {
        double x1 = 0.0;
        double y1 = 0.0;

        void reset() noexcept
        {
            x1 = 0.0;
            y1 = 0.0;
        }

        // Standard 1-multiplier polyphase halfband allpass section:
        // H(z) = (a + z^-1) / (1 + a*z^-1) applied at base rate (= z^-2 at 2x rate).
        double process(double x, double a) noexcept
        {
            const double y = a * (x - y1) + x1;
            x1 = x;
            y1 = std::isfinite(y) ? y : 0.0;
            return y1;
        }
    };

    // Classic 4th-order elliptic polyphase halfband coefficients (Laurent de Soras HIIR).
    static constexpr std::array<double, 2> kCoeffA{ 0.07986642623635751, 0.5453536510711322 };
    static constexpr std::array<double, 2> kCoeffB{ 0.28382934487410993, 0.8344118914807379 };

    std::array<Allpass2, 2> upA_{};
    std::array<Allpass2, 2> upB_{};
    std::array<Allpass2, 2> downA_{};
    std::array<Allpass2, 2> downB_{};
    double downPrev_ = 0.0;
};

/**
 * Exact 4x polyphase halfband IIR allpass oversampler formed by cascading
 * two Oversampler2x stages (1x <-> 2x <-> 4x). Zero heap allocations.
 */
class Oversampler4x
{
public:
    void reset() noexcept
    {
        stage1_.reset();
        stage2_.reset();
    }

    void upsample(double input, std::array<double, 4>& out) noexcept
    {
        double m0 = 0.0;
        double m1 = 0.0;
        stage1_.upsample(input, m0, m1);
        stage2_.upsample(m0, out[0], out[1]);
        stage2_.upsample(m1, out[2], out[3]);
    }

    [[nodiscard]] double downsample(const std::array<double, 4>& in) noexcept
    {
        const double m0 = stage2_.downsample(in[0], in[1]);
        const double m1 = stage2_.downsample(in[2], in[3]);
        return stage1_.downsample(m0, m1);
    }

private:
    Oversampler2x stage1_{};
    Oversampler2x stage2_{};
};
} // namespace cratewarmer::dsp
