#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace cratewarmer::dsp
{
/**
 * Zero-delay-feedback (TPT) 1-pole filter in double precision.
 * Derived from Vadim Zavalishin, "The Art of VA Filter Design" (Rev 2.1.2).
 * Guaranteed stable under continuous cutoff modulation.
 */
class TptOnePole
{
public:
    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(1.0, sampleRate);
        updateCoeffs();
        reset();
    }

    void reset() noexcept { s_ = 0.0; }

    void setCutoffHz(double cutoffHz) noexcept
    {
        const double maxFc = 0.45 * sampleRate_;
        cutoffHz_ = std::clamp(cutoffHz, 1.0, maxFc);
        updateCoeffs();
    }

    [[nodiscard]] double processLowPass(double x) noexcept
    {
        const double v = (x - s_) * g_;
        const double y = v + s_;
        s_ = y + v;
        return y;
    }

    [[nodiscard]] double processHighPass(double x) noexcept
    {
        return x - processLowPass(x);
    }

private:
    void updateCoeffs() noexcept
    {
        const double wd = std::numbers::pi * cutoffHz_ / sampleRate_;
        const double g = std::tan(wd);
        g_ = g / (1.0 + g);
    }

    double sampleRate_ = 48000.0;
    double cutoffHz_ = 1000.0;
    double g_ = 0.0;
    double s_ = 0.0;
};

/**
 * First-order shelf/emphasis filter using bilinear transform (double precision).
 * Supports both pre-emphasis boost and exact complementary de-emphasis cut.
 */
class FirstOrderEmphasis
{
public:
    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(1.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        x1_ = 0.0;
        y1_ = 0.0;
    }

    /**
     * Configures a 1st-order shelf-like emphasis matched to a given pole frequency
     * and high-frequency gain ratio (e.g., MPC60 L4003 de-emphasis vs complement).
     */
    void setPoleZero(double b0, double b1, double a1) noexcept
    {
        b0_ = b0;
        b1_ = b1;
        a1_ = a1;
    }

    /**
     * Designs a 1st-order analog pre/de-emphasis filter mapped via bilinear transform:
     *   deEmphasis = true  => pole at poleHz, zero at zeroHz (typically zeroHz > poleHz)
     *   deEmphasis = false => exact inverse (zero at poleHz, pole at zeroHz)
     */
    void configureEmphasis(double poleHz, double zeroHz, bool deEmphasis) noexcept
    {
        const double maxHz = 0.48 * sampleRate_;
        const double fP = std::clamp(deEmphasis ? poleHz : zeroHz, 10.0, maxHz);
        const double fZ = std::clamp(deEmphasis ? zeroHz : poleHz, 10.0, maxHz);

        const double kP = std::tan(std::numbers::pi * fP / sampleRate_);
        const double kZ = std::tan(std::numbers::pi * fZ / sampleRate_);

        // Analog H(s) = (1 + s/wZ) / (1 + s/wP) -> bilinear with prewarped wP, wZ
        const double a0 = 1.0 + 1.0 / kP;
        const double b0 = (1.0 + 1.0 / kZ) / a0;
        const double b1 = (1.0 - 1.0 / kZ) / a0;
        const double a1 = (1.0 - 1.0 / kP) / a0;

        b0_ = b0;
        b1_ = b1;
        a1_ = a1;
    }

    [[nodiscard]] double process(double x) noexcept
    {
        const double y = b0_ * x + b1_ * x1_ - a1_ * y1_;
        x1_ = x;
        y1_ = std::isfinite(y) ? y : 0.0;
        return y1_;
    }

private:
    double sampleRate_ = 48000.0;
    double b0_ = 1.0;
    double b1_ = 0.0;
    double a1_ = 0.0;
    double x1_ = 0.0;
    double y1_ = 0.0;
};

/**
 * Topology-Preserving Transform (TPT/ZDF) 2-pole State Variable Filter.
 * Double precision internal state; click-free under rapid cutoff/Q automation.
 */
class TptSvf
{
public:
    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(1.0, sampleRate);
        updateCoeffs();
        reset();
    }

    void reset() noexcept
    {
        ic1eq_ = 0.0;
        ic2eq_ = 0.0;
    }

    void setCutoffAndQ(double cutoffHz, double q) noexcept
    {
        const double maxFc = 0.45 * sampleRate_;
        cutoffHz_ = std::clamp(cutoffHz, 10.0, maxFc);
        q_ = std::clamp(q, 0.2, 20.0);
        updateCoeffs();
    }

    [[nodiscard]] double processLowPass(double x) noexcept
    {
        const double v3 = x - ic2eq_;
        const double v1 = a1_ * ic1eq_ + a2_ * v3;
        const double v2 = ic2eq_ + a2_ * ic1eq_ + a3_ * v3;
        ic1eq_ = 2.0 * v1 - ic1eq_;
        ic2eq_ = 2.0 * v2 - ic2eq_;
        return v2;
    }

    [[nodiscard]] double processHighPass(double x) noexcept
    {
        const double v3 = x - ic2eq_;
        const double v1 = a1_ * ic1eq_ + a2_ * v3;
        const double v2 = ic2eq_ + a2_ * ic1eq_ + a3_ * v3;
        ic1eq_ = 2.0 * v1 - ic1eq_;
        ic2eq_ = 2.0 * v2 - ic2eq_;
        return x - k_ * v1 - v2;
    }

private:
    void updateCoeffs() noexcept
    {
        const double g = std::tan(std::numbers::pi * cutoffHz_ / sampleRate_);
        k_ = 1.0 / q_;
        a1_ = 1.0 / (1.0 + g * (g + k_));
        a2_ = g * a1_;
        a3_ = g * a2_;
    }

    double sampleRate_ = 48000.0;
    double cutoffHz_ = 1000.0;
    double q_ = 0.7071067811865476;
    double k_ = 1.4142135623730951;
    double a1_ = 0.0;
    double a2_ = 0.0;
    double a3_ = 0.0;
    double ic1eq_ = 0.0;
    double ic2eq_ = 0.0;
};

/**
 * Exact 6th-order (-36 dB/octave) maximally-flat Butterworth low-pass filter
 * matching the Akai S950's National Semiconductor MF6-50 switched-capacitor response.
 * Pole Q values: 1 / (2 * cos((2k + 1) * pi / 12)) for k = 2, 1, 0.
 */
class Butterworth6LPF
{
public:
    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(1.0, sampleRate);
        for (auto& s : stages_)
            s.prepare(sampleRate_);
        setCutoffHz(cutoffHz_);
    }

    void reset() noexcept
    {
        for (auto& s : stages_)
            s.reset();
    }

    void setCutoffHz(double cutoffHz) noexcept
    {
        cutoffHz_ = std::clamp(cutoffHz, 20.0, 0.45 * sampleRate_);
        for (size_t i = 0; i < stages_.size(); ++i)
            stages_[i].setCutoffAndQ(cutoffHz_, kButterworth6Qs[i]);
    }

    [[nodiscard]] double process(double x) noexcept
    {
        double y = x;
        for (auto& s : stages_)
            y = s.processLowPass(y);
        return std::isfinite(y) ? y : 0.0;
    }

private:
    static constexpr std::array<double, 3> kButterworth6Qs{
        0.5176380902050415,
        0.7071067811865476,
        1.9318516525781366
    };

    double sampleRate_ = 48000.0;
    double cutoffHz_ = 19200.0;
    std::array<TptSvf, 3> stages_{};
};

/**
 * 4-pole (-24 dB/octave) TPT/ZDF resonant low-pass filter inspired by the
 * SSM2044 OTA filter IC used on E-mu SP-1200 Outputs 1 & 2.
 * Includes mild differential-pair tanh saturation for organic analog warmth.
 */
class FourPoleLadderLPF
{
public:
    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(1.0, sampleRate);
        updateCoeffs();
        reset();
    }

    void reset() noexcept
    {
        s_.fill(0.0);
    }

    void setCutoffAndResonance(double cutoffHz, double resonance01) noexcept
    {
        cutoffHz_ = std::clamp(cutoffHz, 20.0, 0.45 * sampleRate_);
        // Keep well below uncontrolled self-oscillation for insert FX stability.
        k_ = std::clamp(resonance01, 0.0, 1.0) * 3.2;
        updateCoeffs();
    }

    void setDrive(double drive) noexcept
    {
        drive_ = std::clamp(drive, 0.5, 4.0);
    }

    [[nodiscard]] double process(double x) noexcept
    {
        const double g = g_;
        const double g2 = g * g;
        const double g3 = g2 * g;
        const double g4 = g3 * g;

        const double S = g3 * s_[0] + g2 * s_[1] + g * s_[2] + s_[3];
        const double inputDriven = std::tanh(x * drive_) / std::tanh(drive_);
        const double u = (inputDriven - k_ * S) / (1.0 + k_ * g4);

        double stageIn = std::tanh(u);
        for (size_t i = 0; i < 4; ++i)
        {
            const double v = (stageIn - s_[i]) * g_;
            const double y = v + s_[i];
            s_[i] = std::isfinite(y + v) ? (y + v) : 0.0;
            stageIn = (i < 3) ? std::tanh(y) : y;
        }
        return std::isfinite(stageIn) ? stageIn : 0.0;
    }

private:
    void updateCoeffs() noexcept
    {
        const double g = std::tan(std::numbers::pi * cutoffHz_ / sampleRate_);
        g_ = g / (1.0 + g);
    }

    double sampleRate_ = 48000.0;
    double cutoffHz_ = 8000.0;
    double g_ = 0.0;
    double k_ = 0.3;
    double drive_ = 1.0;
    std::array<double, 4> s_{};
};

/** Gentle ~10 Hz 1-pole DC blocker for asymmetric clipping/quantization paths. */
class DcBlocker
{
public:
    void prepare(double sampleRate) noexcept
    {
        const double safeRate = std::max(1.0, sampleRate);
        r_ = std::exp(-2.0 * std::numbers::pi * 10.0 / safeRate);
        reset();
    }

    void reset() noexcept
    {
        x1_ = 0.0;
        y1_ = 0.0;
    }

    [[nodiscard]] double process(double x) noexcept
    {
        const double y = x - x1_ + r_ * y1_;
        x1_ = x;
        y1_ = std::isfinite(y) ? y : 0.0;
        return y1_;
    }

private:
    double r_ = 0.998;
    double x1_ = 0.0;
    double y1_ = 0.0;
};
} // namespace cratewarmer::dsp
