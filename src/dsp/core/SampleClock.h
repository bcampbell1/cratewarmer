#pragma once

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
/**
 * Fractional sample-and-hold clock accumulator.
 * Emulates asynchronous vintage hardware sample clocks (e.g., SP-1200 26.04 kHz,
 * MPC60 40 kHz, S950 variable 7.5-48 kHz) with zero-order hold and optional jitter.
 */
class SampleClock
{
public:
    void prepare(double hostSampleRate) noexcept
    {
        hostSampleRate_ = std::max(1.0, hostSampleRate);
        reset();
    }

    void reset() noexcept
    {
        phase_ = 1.0; // Trigger sample latch on first incoming sample
    }

    /** Advances clock by one host sample. Returns true on a sample-latch tick. */
    [[nodiscard]] bool tick(double targetClockHz, double jitterRatio = 0.0) noexcept
    {
        const double safeTarget = std::clamp(targetClockHz, 500.0, hostSampleRate_);
        const double jittered = safeTarget * std::clamp(1.0 + jitterRatio, 0.5, 1.5);
        phase_ += jittered / hostSampleRate_;
        if (phase_ >= 1.0)
        {
            phase_ -= std::floor(phase_);
            return true;
        }
        return false;
    }

private:
    double hostSampleRate_ = 48000.0;
    double phase_ = 1.0;
};
} // namespace cratewarmer::dsp
