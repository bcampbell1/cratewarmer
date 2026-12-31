#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>

namespace cratewarmer::ui
{
/**
 * Studio-calibrated dusty sage-phosphor backlit analog VU meter (-20..+3 VU, red clip zone).
 * Calibrated to 0 VU = -18 dBFS by default (click to cycle -18 / -14 / -12 dBFS reference).
 */
class VuMeterComponent final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit VuMeterComponent(juce::String channelLabel);

    void setLevel(float rmsLinearLevel);
    void setReferenceDb(float refDb);
    [[nodiscard]] float getReferenceDb() const noexcept { return refDb_; }
    std::function<void()> onCalibrationClicked;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    juce::String channelLabel_;
    float needlePos_ = 0.0f;
    float refDb_ = -18.0f;
};

/**
 * Dual vertical stereo RMS + Peak + Peak-Hold LED bar meter with top clip latch.
 * Solid bright inner bars = RMS loudness; translucent upper extension = Peak;
 * crisp tick = Peak Hold (click to reset peak hold & clip indicator).
 */
class LedBarMeterComponent final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setLevels(float peakL, float peakR, float rmsL, float rmsR, float clipAmount);
    void resetHold();
    std::function<void()> onResetClicked;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    float peakL_ = 0.0f;
    float peakR_ = 0.0f;
    float rmsL_ = 0.0f;
    float rmsR_ = 0.0f;
    float holdL_ = 0.0f;
    float holdR_ = 0.0f;
    int holdTimerL_ = 0;
    int holdTimerR_ = 0;
    float clipAmt_ = 0.0f;
    bool clipLatched_ = false;
};

/**
 * Dusty phosphor green CRT digital output telemetry bar showing live
 * pk (hold), rms loudness, crest factor (punch), and auto / soft ceil status.
 * Click to reset peak-hold and clip latch.
 */
class OutputTelemetryDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setTelemetry(float peakLinear,
                      float rmsLinear,
                      float autoGainDb,
                      float clipAmount,
                      bool autoGainOn,
                      bool softClipOn);
    void resetHold();
    std::function<void()> onResetClicked;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    float peakHoldDb_ = -60.0f;
    int peakHoldTimer_ = 0;
    float peakInstDb_ = -60.0f;
    float rmsDb_ = -60.0f;
    float autoGainDb_ = 0.0f;
    float clipAmt_ = 0.0f;
    bool autoGainOn_ = true;
    bool softClipOn_ = true;
    bool clipLatched_ = false;
};

/** Backlit dusty phosphor green Dynamics Gain Reduction (GR) arc meter (0..20 dB). */
class GrArcMeterComponent final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(float grDb, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float grDb_ = 0.0f;
    bool enabled_ = false;
};

/** Twin brushed-metal spinning tape reels + magnetic ribbon & head glow for tape module. */
class TapeReelDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void advance(bool running, float speedFactor, float signalLevel, float drive01, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    void drawReel(juce::Graphics& g, float cx, float cy, float radius) const;
    float angle_ = 0.0f;
    float headGlow_ = 0.0f;
    float flutterPhase_ = 0.0f;
    bool enabled_ = false;
};

/** Dusty phosphor green dot-matrix CRT showing real live post-sampler waveform. */
class SamplerLcdDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(const juce::String& modelName,
                  float bits,
                  float rateKhz,
                  float resample01,
                  bool enabled,
                  const std::array<float, 256>& waveform);
    void paint(juce::Graphics& g) override;

private:
    juce::String modelName_{ "sp-1200" };
    float bits_ = 12.0f;
    float rateKhz_ = 26.04f;
    float resample_ = 0.0f;
    bool enabled_ = false;
    std::array<float, 256> wave_{};
};

/** Glass vacuum-tube bay with audio-reactive phosphor filament breathing. */
class TubeGlowDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(float drive01, int modelIdx, float signalLevel, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float drive_ = 0.20f;
    float liveGlow_ = 0.0f;
    int modelIdx_ = 0;
    bool enabled_ = false;
};

/**
 * Interactive phosphor CRT EQ curve with live 24-band post-EQ spectrum overlay.
 * Dragging the low / mid / high nodes updates the plugin parameters live!
 */
class EqCurveDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(float lowDb, float midDb, float midHz, float highDb,
                  float hpfHz, float lpfHz, float lpfRes, bool enabled);
    void updateSpectrum(const std::array<float, 512>& audioSamples, double sampleRate);
    std::function<void(int bandIdx, float newDb)> onBandDragged;
    std::function<void(float newMidHz)> onMidFreqDragged;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent&) override { activeNode_ = -1; }

private:
    static constexpr size_t kNumSpecBins = 24;
    juce::Point<float> getNodePos(int bandIdx) const noexcept;

    float lowDb_ = 0.0f;
    float midDb_ = 0.0f;
    float midHz_ = 950.0f;
    float highDb_ = 0.0f;
    float hpfHz_ = 20.0f;
    float lpfHz_ = 20000.0f;
    float lpfRes_ = 0.0f;
    bool enabled_ = false;
    int activeNode_ = -1;
    std::array<float, kNumSpecBins> specBins_{};
};

/** Live animated phosphor CRT oscilloscope wave + dust sparkle glints for movement module. */
class MovementWaveDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void advance(float wow, float flutter, float drift, float width, float dustSparkle, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float phase_ = 0.0f;
    float wow_ = 0.0f;
    float flutter_ = 0.0f;
    float drift_ = 0.0f;
    float width_ = 0.5f;
    float sparkle_ = 0.0f;
    bool enabled_ = false;
};

/**
 * Live phosphor CRT readout for the pre-chain Vintage Pitch & Tune rack strip:
 * - Shows estimated musical key ("est: c min") via live 12-bin chroma detection
 * - Shows semitones / cents / formant in Grain & Clean modes
 * - Shows live note snap ("a4 -> a4") + horizontal tuning cents meter in Auto-Tune mode
 */
class PitchTunerDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(bool enabled,
                  int modeIdx,
                  float semi,
                  float cents,
                  float formant,
                  int detectedKey,
                  bool detectedMinor,
                  int tuneInMidi,
                  int tuneOutMidi,
                  float tuneCentsErr);
    void paint(juce::Graphics& g) override;

private:
    bool enabled_ = false;
    int modeIdx_ = 0;
    float semi_ = 0.0f;
    float cents_ = 0.0f;
    float formant_ = 0.0f;
    int detectedKey_ = -1;
    bool detectedMinor_ = true;
    int tuneInMidi_ = -1;
    int tuneOutMidi_ = -1;
    float tuneCentsErr_ = 0.0f;
};
} // namespace cratewarmer::ui
