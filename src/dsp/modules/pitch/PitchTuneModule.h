#pragma once

#include "dsp/core/BiquadFilter.h"
#include "dsp/core/ParameterSmoother.h"

#include <array>
#include <atomic>
#include <complex>
#include <cstdint>
#include <vector>

namespace cratewarmer::dsp
{
enum class PitchMode
{
    Grain = 0, // WSOLA cross-correlated vintage sampler shifter (~24 ms latency, zero splice pops)
    Clean = 1, // 2048-pt Identity Phase-Locked STFT vocoder with formant preservation/shift (~42 ms)
    Tune  = 2  // Monophonic YIN Auto-Tune snapping vocals, chops & 808s to Key + Scale (~24 ms)
};

enum class PitchScale
{
    Chromatic = 0,
    Major     = 1,
    Minor     = 2,
    PentMin   = 3 // Minor Pentatonic (hip-hop / R&B staple)
};

struct PitchTuneParams
{
    bool enabled = false;           // OFF by default -> 0% CPU & 0 samples latency!
    PitchMode mode = PitchMode::Grain;
    float semitones = 0.0f;         // -12 .. +12 st
    float cents = 0.0f;             // -50 .. +50 cents (vinyl fine tuning)
    float formant = 0.0f;           // -12 .. +12 st (vocal/chipmunk/screwed formant shift)
    int key = 0;                    // 0=C .. 11=B
    PitchScale scale = PitchScale::Minor;
    float retune = 0.75f;           // 0 = smooth (95 ms) .. 1 = hard snap (4 ms)
};

struct PitchTelemetry
{
    int detectedKey = -1;     // 0=C .. 11=B, -1 = silence/unknown
    bool detectedMinor = true;
    int tuneInMidi = -1;      // live detected MIDI note (Tune mode)
    int tuneOutMidi = -1;     // live snapped MIDI note (Tune mode)
    float tuneCentsErr = 0.0f;// cents error before snap (-50..+50)
};

/**
 * Vintage Pitch & Tune Section (pure C++20, zero RT heap allocations):
 * - Grain mode: WSOLA cross-correlated dual-head cubic Hann shifter + formant tilt.
 * - Clean mode: 2048-pt Identity Phase-Locked STFT vocoder with spectral-envelope formant shifting.
 * - Tune mode:  YIN monophonic pitch detector + Key/Scale retuner.
 * - Click-free enable/disable and mode-switch crossfades + continuous phase continuity across 0 st.
 * - Live Key Detector via 4x-decimated 12-pitch-class chroma + Krumhansl-Schmuckler templates.
 */
class PitchTuneModule
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kFftSize = 2048;
    static constexpr int kHopSize = 512;
    static constexpr int kChromaFftSize = 1024;

    void prepare(double sampleRate);
    void reset() noexcept;
    void setParams(const PitchTuneParams& params) noexcept;

    /** Processes one frame in-place. Zero-cost transparent pass-through when disabled. */
    void processFrame(std::array<float, 2>& frame, int numChannels) noexcept;

    [[nodiscard]] int getLatencySamples() const noexcept;

    [[nodiscard]] PitchTelemetry getTelemetry() const noexcept
    {
        return {
            detectedKey_.load(std::memory_order_relaxed),
            detectedMinor_.load(std::memory_order_relaxed),
            tuneInMidi_.load(std::memory_order_relaxed),
            tuneOutMidi_.load(std::memory_order_relaxed),
            tuneCentsErr_.load(std::memory_order_relaxed)
        };
    }

private:
    void processGrainFrame(std::array<float, 2>& frame, int numChannels, double ratio, double formantSt) noexcept;
    void processSpectralFrame(std::array<float, 2>& frame, int numChannels, double ratio, double formantSt) noexcept;
    void runSpectralHop(int numChannels, double ratio, double formantSt) noexcept;
    void runYinDetector() noexcept;
    void updateChromaFromSpectrum(const std::array<double, kChromaFftSize / 2 + 1>& mag, double analysisRate) noexcept;
    void runPeriodicChroma() noexcept;
    [[nodiscard]] double readGrainCubic(size_t ch, double delaySamples) const noexcept;
    [[nodiscard]] double findBestWsolaOffset(double baseDelay, double refDelay, int searchRad) const noexcept;
    [[nodiscard]] static int snapMidiToScale(double midiNote, int rootKey, PitchScale scale) noexcept;

    template <size_t N>
    static void fftInPlace(std::array<std::complex<double>, N>& data, bool inverse) noexcept;

    double sampleRate_ = 48000.0;
    PitchTuneParams params_{};
    PitchMode activeMode_ = PitchMode::Grain;
    PitchMode pendingMode_ = PitchMode::Grain;
    bool modeTransitionActive_ = false;

    // WSOLA Grain pitch shifter circular buffers (stereo-linked, cubic interpolation)
    std::array<std::vector<float>, kMaxChannels> grainBuf_{};
    std::vector<float> grainMonoBuf_{};
    int grainMask_ = 0;
    int grainWritePos_ = 0;
    int grainWindowLen_ = 2304; // ~48 ms -> 24 ms nominal latency
    int wsolaSearchRad_ = 160;  // ~3.3 ms cross-correlation search window
    double grainPhase_ = 0.0;
    double wsolaOffsetA_ = 0.0;
    double wsolaOffsetB_ = 0.0;
    std::array<BiquadFilter, kMaxChannels> formantLowBell_{};
    std::array<BiquadFilter, kMaxChannels> formantHighBell_{};
    int formantFilterCounter_ = 0;

    // 2048-pt Identity Phase-Locked STFT Phase Vocoder buffers (all pre-allocated)
    std::array<double, kFftSize> hannWin_{};
    std::array<std::array<float, kFftSize>, kMaxChannels> stftInRing_{};
    std::array<std::array<float, kFftSize * 2>, kMaxChannels> stftOutRing_{};
    int stftInWrite_ = 0;
    int stftOutRead_ = 0;
    int stftOutWrite_ = 0;
    int stftHopCounter_ = 0;

    std::array<std::complex<double>, kFftSize> fftWork_{};
    std::array<std::array<double, kFftSize / 2 + 1>, kMaxChannels> lastAnaPhase_{};
    std::array<std::array<double, kFftSize / 2 + 1>, kMaxChannels> sumSynPhase_{};
    std::array<double, kFftSize / 2 + 1> anaMag_{};
    std::array<double, kFftSize / 2 + 1> anaPhase_{};
    std::array<double, kFftSize / 2 + 1> anaFreq_{};
    std::array<double, kFftSize / 2 + 1> specEnv_{};
    std::array<int, kFftSize / 2 + 1> peakBin_{};
    std::array<std::complex<double>, kFftSize / 2 + 1> synAccum_{};

    // YIN monophonic pitch detector buffers (band-limited analysis + 3-frame median + note hysteresis)
    static constexpr int kYinSize = 1024;
    std::array<float, kYinSize> yinRing_{};
    std::array<double, kYinSize / 2> yinDiff_{};
    int yinWrite_ = 0;
    int yinHopCounter_ = 0;
    double yinLpState_ = 0.0;
    double yinHpState_ = 0.0;
    std::array<double, 3> yinMidiHist_{ 0.0, 0.0, 0.0 };
    int yinHistCount_ = 0;
    int lastSnappedMidi_ = -1;
    int unvoicedFrames_ = 0;
    double detectedF0Hz_ = 0.0;
    double targetTuneShiftSt_ = 0.0;
    double currentTuneShiftSt_ = 0.0;
    ParameterSmoother grainWetSmooth_{};

    // Live 12-pitch-class chroma key detector (4x decimated -> ~11.7 Hz FFT bin spacing!)
    std::array<double, kChromaFftSize> chromaWin_{};
    std::array<std::complex<double>, kChromaFftSize> chromaFftWork_{};
    std::array<float, kChromaFftSize> chromaRing_{};
    int chromaWrite_ = 0;
    int chromaDecimCounter_ = 0;
    double chromaLpState_ = 0.0;
    std::array<double, 12> chromaSmooth_{};
    int chromaHopCounter_ = 0;

    ParameterSmoother activeSmooth_{};
    ParameterSmoother modeFadeSmooth_{};
    ParameterSmoother semiSmooth_{};
    ParameterSmoother centsSmooth_{};
    ParameterSmoother formantSmooth_{};

    std::atomic<int> detectedKey_{ -1 };
    std::atomic<bool> detectedMinor_{ true };
    std::atomic<int> tuneInMidi_{ -1 };
    std::atomic<int> tuneOutMidi_{ -1 };
    std::atomic<float> tuneCentsErr_{ 0.0f };
};
} // namespace cratewarmer::dsp
