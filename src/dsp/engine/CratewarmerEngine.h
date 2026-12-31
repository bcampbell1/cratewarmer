#pragma once

#include "dsp/core/Oversampler.h"
#include "dsp/core/ParameterSmoother.h"
#include "dsp/modules/dynamics/DynamicsModule.h"
#include "dsp/modules/movement/MovementModule.h"
#include "dsp/modules/pitch/PitchTuneModule.h"
#include "dsp/modules/post/GlobalPostStage.h"
#include "dsp/modules/sampler/SamplerModule.h"
#include "dsp/modules/saturation/SaturationModule.h"
#include "dsp/modules/tape/TapeModule.h"
#include "dsp/modules/tone/ToneModule.h"

#include <array>
#include <atomic>

namespace cratewarmer::dsp
{
enum class RoutingConfig
{
    ClassicConsole = 0, // Tape -> Sampler -> Saturation -> Tone -> Dynamics -> Movement
    SamplerFirst = 1,   // Sampler -> Tape -> Saturation -> Tone -> Dynamics -> Movement
    WarmBusGlue = 2,    // Tone -> Dynamics -> Tape -> Saturation -> Sampler -> Movement
    AnalogPunch = 3,    // Saturation -> Dynamics -> Tone -> Tape -> Sampler -> Movement
    LoFiTapePrint = 4,  // Sampler -> Movement -> Tape -> Tone -> Dynamics -> Saturation
    CleanColor = 5,     // Tone -> Tape -> Saturation -> Dynamics -> Movement -> Sampler
    Custom = 6          // User drag-and-drop module order
};

inline constexpr std::array<int, 6> getPresetRoutingOrder(RoutingConfig cfg) noexcept
{
    constexpr std::array<std::array<int, 6>, 6> kOrders{ {
        { 0, 1, 2, 3, 4, 5 }, // Classic Console
        { 1, 0, 2, 3, 4, 5 }, // Sampler First
        { 3, 4, 0, 2, 1, 5 }, // Warm Bus Glue
        { 2, 4, 3, 0, 1, 5 }, // Analog Punch
        { 1, 5, 0, 3, 4, 2 }, // Lo-Fi Tape Print
        { 3, 0, 2, 4, 5, 1 }  // Clean Color
    } };
    const int idx = static_cast<int>(cfg);
    if (idx >= 0 && idx < 6)
        return kOrders[static_cast<size_t>(idx)];
    return kOrders[0];
}

inline bool isValidModuleOrder(const std::array<int, 6>& order) noexcept
{
    std::array<bool, 6> seen{};
    for (int id : order)
    {
        if (id < 0 || id >= 6 || seen[static_cast<size_t>(id)])
            return false;
        seen[static_cast<size_t>(id)] = true;
    }
    return true;
}

struct MacroParams
{
    float texture = 0.50f; // 0 = Warm, 0.5 = Neutral, 1 = Grit
    float warmth = 0.0f;   // 0 = Off
    float crunch = 0.0f;   // 0 = Off
    float ghost = 0.0f;    // 0 = Off (zero-latency micro-reverse swells)
    float ring = 0.0f;     // 0 = Off (zero-latency warm sine ring-mod)
    float warp = 0.0f;     // 0 = Off (zero-latency allpass + wavefolder)
    float sub = 0.0f;      // 0 = Off (zero-latency -1 octave sub-ghost)
    float weight = 0.0f;   // 0 = Off
    float tone = 0.50f;    // 0.5 = Flat
};

enum class StereoMode
{
    Stereo = 0,
    BassMono = 1, // High-pass Side channel at 140 Hz (dead-center sub bass)
    Mono = 2      // Full L+R mono compatibility check
};

enum class AutoGainMode
{
    Off = 0,   // Raw gain staging (no automatic RMS trim)
    Punch = 1, // Musical ~68% RMS compensation + ~+1.5 dB perceptual lift without clipping (default)
    Unity = 2  // Strict 0.0 dB RMS loudness match for honest mastering A/B
};

struct MeterSnapshot
{
    float peakL = 0.0f;
    float peakR = 0.0f;
    float rmsL = 0.0f;
    float rmsR = 0.0f;
    float vuL = 0.0f;
    float vuR = 0.0f;
    float grDb = 0.0f;
    float autoGainDb = 0.0f;
    float clipAmount = 0.0f;
    float satLevel = 0.0f;
    float tapeLevel = 0.0f;
    float dustSparkle = 0.0f;
};

/**
 * Main CRATEWARMER real-time DSP engine.
 *
 * - Default state is 100% clean pass-through (all 6 modules OFF, post-chain neutral).
 * - Global post-chain stage (TEXTURE, WARMTH, CRUNCH, GHOST, RING, WARP, SUB,
 *   WEIGHT, TONE) is ALWAYS active and completely independent of module bypasses!
 * - Zero heap allocations in process(), zero latency.
 */
class CratewarmerEngine
{
public:
    struct Params
    {
        float inputGainDb = 0.0f;
        float outputGainDb = 0.0f;
        float mix = 1.0f;
        bool bypassed = false;
        AutoGainMode autoGainMode = AutoGainMode::Punch;
        bool softClip = true;
        StereoMode stereoMode = StereoMode::Stereo;
        HqMode hqMode = HqMode::Off1x;
        FxSyncMode fxSync = FxSyncMode::Free;
        float fxFreeMs = 220.0f;
        double hostBpm = 120.0;

        RoutingConfig routing = RoutingConfig::ClassicConsole;
        std::array<int, 6> customOrder{ 0, 1, 2, 3, 4, 5 };
        MacroParams macros{};

        TapeParams tape{};
        SamplerParams sampler{};
        SaturationParams saturation{};
        ToneParams tone{};
        DynamicsParams dynamics{};
        MovementParams movement{};
        PitchTuneParams pitchTune{};
    };

    void prepare(double sampleRate, int maxBlockSize, int maxChannels);
    void reset() noexcept;
    void setParams(const Params& params) noexcept;

    void process(float* const* channelData,
                 int numChannels,
                 int numSamples,
                 const float* const* sidechainData = nullptr,
                 int sidechainChannels = 0) noexcept;

    [[nodiscard]] int getLatencySamples() const noexcept
    {
        return pitchTune_.getLatencySamples() + movement_.getLatencySamples();
    }
    [[nodiscard]] PitchTelemetry getPitchTelemetry() const noexcept { return pitchTune_.getTelemetry(); }
    [[nodiscard]] bool isPrepared() const noexcept { return prepared_; }
    [[nodiscard]] float getGainReductionDb() const noexcept { return dynamics_.getGainReductionDb(); }

    static constexpr size_t kScopeSize = 256;
    static constexpr size_t kSpecSize = 512;

    void copySamplerWaveform(std::array<float, kScopeSize>& out) const noexcept;
    void copyToneSpectrumBuffer(std::array<float, kSpecSize>& out) const noexcept;

    [[nodiscard]] MeterSnapshot getMeters() const noexcept
    {
        return {
            peakL_.load(std::memory_order_relaxed),
            peakR_.load(std::memory_order_relaxed),
            rmsL_.load(std::memory_order_relaxed),
            rmsR_.load(std::memory_order_relaxed),
            vuL_.load(std::memory_order_relaxed),
            vuR_.load(std::memory_order_relaxed),
            dynamics_.getGainReductionDb(),
            autoGainDb_.load(std::memory_order_relaxed),
            clipAmount_.load(std::memory_order_relaxed),
            satLevel_.load(std::memory_order_relaxed),
            tapeLevel_.load(std::memory_order_relaxed),
            movement_.getDustSparkle()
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

    void processSlot(ModuleSlot slot,
                     std::array<float, 2>& frame,
                     int numChannels,
                     const float* const* sidechainData,
                     int sidechainChannels,
                     int sampleIndex) noexcept;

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
    PitchTuneModule pitchTune_;
    GlobalPostStage globalPost_;
    TptOnePole sideBassHpf1_;
    TptOnePole sideBassHpf2_;
    std::array<Oversampler2x, 2> clipOs2_{};
    std::array<Oversampler4x, 2> clipOs4_{};
    std::array<std::vector<float>, 2> dryDelayBuf_{};
    int dryDelayMask_ = 0;
    int dryWritePos_ = 0;

    Params currentParams_{};
    std::array<int, 6> activeOrder_{ 0, 1, 2, 3, 4, 5 };
    std::array<int, 6> pendingOrder_{ 0, 1, 2, 3, 4, 5 };
    bool routingTransitionActive_ = false;
    bool tonePreRan_ = false;

    bool prepared_ = false;
    int maxChannels_ = 0;
    int maxBlockSize_ = 0;

    double vuCoeff_ = 0.99;
    double peakDecayCoeff_ = 0.999;
    double rmsCoeff_ = 0.999;
    double autoGainEnvCoeff_ = 0.999;
    double autoGainSmoothCoeff_ = 0.999;
    double clipDecayCoeff_ = 0.999;

    double vuStateL_ = 0.0;
    double vuStateR_ = 0.0;
    double peakStateL_ = 0.0;
    double peakStateR_ = 0.0;
    double rmsPowerL_ = 0.0;
    double rmsPowerR_ = 0.0;
    double inPowerState_ = 0.0;
    double wetPowerState_ = 0.0;
    double autoGainLinear_ = 1.0;
    double clipState_ = 0.0;
    double satEnvState_ = 0.0;
    double tapeEnvState_ = 0.0;

    std::array<float, kScopeSize> samplerWaveRing_{};
    std::atomic<uint32_t> samplerWaveWrite_{ 0 };
    std::array<float, kSpecSize> toneSpecRing_{};
    std::atomic<uint32_t> toneSpecWrite_{ 0 };

    std::atomic<float> peakL_{ 0.0f };
    std::atomic<float> peakR_{ 0.0f };
    std::atomic<float> rmsL_{ 0.0f };
    std::atomic<float> rmsR_{ 0.0f };
    std::atomic<float> vuL_{ 0.0f };
    std::atomic<float> vuR_{ 0.0f };
    std::atomic<float> autoGainDb_{ 0.0f };
    std::atomic<float> clipAmount_{ 0.0f };
    std::atomic<float> satLevel_{ 0.0f };
    std::atomic<float> tapeLevel_{ 0.0f };
};
} // namespace cratewarmer::dsp
