#pragma once

#include "dsp/core/BiquadFilter.h"
#include "dsp/core/ParameterSmoother.h"
#include "dsp/core/TptFilters.h"

#include <array>

namespace cratewarmer::dsp
{
enum class TonePlacement
{
    Pre = 0,   // Full Tone before Tape/Sampler/Saturation
    Post = 1,  // Full Tone after Tape/Sampler/Saturation
    Split = 2  // HPF/LPF before coloration; Vintage EQ & HF Softening after
};

struct ToneParams
{
    bool enabled = true;
    TonePlacement placement = TonePlacement::Post;
    float lowDb = 0.0f;       // -12 .. +12 dB
    float midDb = 0.0f;       // -12 .. +12 dB
    float midHz = 950.0f;     // 200 .. 4500 Hz (sweepable mid center frequency)
    float highDb = 0.0f;      // -12 .. +12 dB
    float hpfHz = 20.0f;      // 20 .. 2000 Hz
    float lpfHz = 20000.0f;   // 200 .. 20000 Hz
    float lpfRes = 0.0f;      // 0 .. 1 (0 = Butterworth 0.707, 1 = juicy resonant filter Q ~6.2)
    float lowEmph = 0.0f;     // 0 .. 1 (subtle vintage punch around 65 Hz)
    float hfSoften = 0.0f;    // 0 .. 1 (passive high-frequency softening)
};

/**
 * Module 04 — TONE: Vintage EQ, HPF/LPF, low-frequency emphasis, and HF softening.
 * Supports Pre, Post, and Split signal placement.
 */
class ToneModule
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare(double sampleRate);
    void reset() noexcept;
    void setParams(const ToneParams& params) noexcept;

    [[nodiscard]] float processPre(int channel, float input) noexcept;
    [[nodiscard]] float processPost(int channel, float input) noexcept;

private:
    void updateFilters() noexcept;
    [[nodiscard]] double applyFilterStage(size_t ch, double x) noexcept;
    [[nodiscard]] double applyEqStage(size_t ch, double x) noexcept;

    double sampleRate_ = 48000.0;
    ToneParams params_{};

    std::array<TptSvf, kMaxChannels> hpf_{};
    std::array<TptSvf, kMaxChannels> lpf_{};
    std::array<BiquadFilter, kMaxChannels> lowShelf_{};
    std::array<BiquadFilter, kMaxChannels> lowEmphBell_{};
    std::array<BiquadFilter, kMaxChannels> midBell_{};
    std::array<BiquadFilter, kMaxChannels> highShelf_{};
    std::array<TptOnePole, kMaxChannels> hfSoftFilter_{};

    ParameterSmoother lowDbSmooth_{};
    ParameterSmoother midDbSmooth_{};
    ParameterSmoother midHzSmooth_{};
    ParameterSmoother highDbSmooth_{};
    ParameterSmoother hpfSmooth_{};
    ParameterSmoother lpfSmooth_{};
    ParameterSmoother lpfResSmooth_{};
    ParameterSmoother lowEmphSmooth_{};
    ParameterSmoother hfSoftSmooth_{};
    int updateCounter_ = 0;
};
} // namespace cratewarmer::dsp
