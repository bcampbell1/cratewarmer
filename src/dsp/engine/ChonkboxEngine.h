#pragma once

#include "dsp/core/ParameterSmoother.h"
#include "dsp/modules/dynamics/DynamicsModule.h"
#include "dsp/modules/movement/MovementModule.h"
#include "dsp/modules/sampler/SamplerModule.h"
#include "dsp/modules/saturation/SaturationModule.h"
#include "dsp/modules/tape/TapeModule.h"
#include "dsp/modules/tone/ToneModule.h"

#include <array>
#include <atomic>

namespace chonkbox::dsp
{
enum class RoutingConfig
{
    ClassicConsole = 0, // Tape -> Sampler -> Saturation -> Tone -> Dynamics -> Movement
    SamplerFirst = 1,   // Sampler -> Tape -> Saturation -> Tone -> Dynamics -> Movement
    WarmBusGlue = 2,    // Tone -> Dynamics -> Tape -> Saturation -> Sampler -> Movement
    AnalogPunch = 3,    // Saturation -> Dynamics -> Tone -> Tape -> Sampler -> Movement
    LoFiTapePrint = 4,  // Sampler -> Movement -> Tape -> Tone -> Dynamics -> Saturation
    CleanColor = 5      // Tone -> Tape -> Saturation -> Dynamics -> Movement -> Sampler
};

struct MacroParams
{
    float texture = 0.50f;  // 0 = Warm, 0.5 = Vintage (neutral), 1 = Grit
    float warmth = 0.50f;   // 0.5 = neutral
    float crunch = 0.50f;   // 0.5 = neutral
    float weight = 0.50f;   // 0.5 = neutral
    float movement = 0.50f; // 0.5 = neutral
    float tone = 0.50f;     // 0.5 = neutral (dark <-> bright tilt)
};

struct MeterSnapshot
{
    float peakL = 0.0f;
    float peakR = 0.0f;
    float vuL = 0.0f;
    float vuR = 0.0f;
    float grDb = 0.0f;
};

/**
 * Main CHONKBOX real-time DSP engine (Phase 4).
 *
 * Features:
 * - 6 curated click-free signal routings
 * - 6 non-destructive global macros (all neutral at 0.50)
 * - All 6 independent modules with live Movement -> Sampler clock jitter bus
 * - Lock-free Peak, VU (300 ms integration), and GR metering taps
 * - Zero heap allocations in process(), zero latency
 */
class ChonkboxEngine
{
public:
    struct Params
    {
        float inputGainDb = 0.0f;
        float outputGainDb = 0.0f;
        float mix = 1.0f;
        bool bypassed = false;

        RoutingConfig routing = RoutingConfig::ClassicConsole;
        MacroParams macros{};

        TapeParams tape{};
        SamplerParams sampler{};
        SaturationParams saturation{};
        ToneParams tone{};
        DynamicsParams dynamics{};
        MovementParams movement{};
    };

    void prepare(double sampleRate, int maxBlockSize, int maxChannels);
    void reset() noexcept;
    void setParams(const Params& params) noexcept;

    void process(float* const* channelData, int numChannels, int numSamples) noexcept;

    [[nodiscard]] int getLatencySamples() const noexcept { return 0; }
    [[nodiscard]] bool isPrepared() const noexcept { return prepared_; }
    [[nodiscard]] float getGainReductionDb() const noexcept { return dynamics_.getGainReductionDb(); }

    [[nodiscard]] MeterSnapshot getMeters() const noexcept
    {
        return {
            peakL_.load(std::memory_order_relaxed),
            peakR_.load(std::memory_order_relaxed),
            vuL_.load(std::memory_order_relaxed),
            vuR_.load(std::memory_order_relaxed),
            dynamics_.getGainReductionDb()
        };
    }

private:
    enum class ModuleSlot
    {
        Tape = 0,
        Sampler = 1,
        Saturation = 2,
        Tone = 3,
        Dynamics = 4,
        Movement = 5
    };

    void applyMacrosToModules(const Params& base) noexcept;
    void processSlot(ModuleSlot slot, std::array<float, 2>& frame, int numChannels) noexcept;

    static constexpr double kGainSmoothSeconds = 0.005;
    static constexpr double kMixSmoothSeconds = 0.005;
    static constexpr double kBypassSmoothSeconds = 0.003;

    double sampleRate_ = 48000.0;
    ParameterSmoother inputGainSmoother_;
    ParameterSmoother outputGainSmoother_;
    ParameterSmoother mixSmoother_;
    ParameterSmoother activeSmoother_;
    ParameterSmoother routingFadeSmoother_;

    TapeModule tape_;
    SamplerModule sampler_;
    SaturationModule saturation_;
    ToneModule tone_;
    DynamicsModule dynamics_;
    MovementModule movement_;

    Params currentParams_{};
    RoutingConfig activeRouting_ = RoutingConfig::ClassicConsole;
    RoutingConfig pendingRouting_ = RoutingConfig::ClassicConsole;
    bool routingTransitionActive_ = false;
    bool tonePreRan_ = false;

    bool prepared_ = false;
    int maxChannels_ = 0;
    int maxBlockSize_ = 0;

    // Metering state (audio thread) + lock-free atomics (UI thread)
    double vuCoeff_ = 0.99;
    double peakDecayCoeff_ = 0.999;
    double vuStateL_ = 0.0;
    double vuStateR_ = 0.0;
    double peakStateL_ = 0.0;
    double peakStateR_ = 0.0;

    std::atomic<float> peakL_{ 0.0f };
    std::atomic<float> peakR_{ 0.0f };
    std::atomic<float> vuL_{ 0.0f };
    std::atomic<float> vuR_{ 0.0f };
};
} // namespace chonkbox::dsp
