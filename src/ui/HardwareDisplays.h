#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <vector>

namespace cratewarmer::ui
{
/**
 * Reusable 2- or 3-way Tactile Minimalist MPC60 II segmented radio switch.
 * Supports light (stone-grey) & dark (charcoal header) variants, optional crimson
 * active highlight, custom value index mapping (e.g. pre|split|post -> {0,2,1}),
 * and optional custom vector icon painting per segment (used for st | sub | m).
 */
class SegmentedSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Style { LightTeal, DarkTeal, DarkCrimson };

    SegmentedSwitch(juce::StringArray labels,
                    Style style = Style::LightTeal,
                    std::vector<int> valueMap = {});

    void setSelectedValue(int value, bool notify = false);
    [[nodiscard]] int getSelectedValue() const noexcept { return selectedValue_; }

    std::function<void(int newValue)> onValueChanged;
    /** Optional per-segment vector icon painter (drawn to the left of the label). */
    std::function<void(juce::Graphics&, int segIndex, juce::Rectangle<float> iconBounds, juce::Colour col)> iconPainter;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    int segmentAtX(float x) const noexcept;
    int valueToSegment(int value) const noexcept;

    juce::StringArray labels_;
    std::vector<int> valueMap_;
    Style style_;
    int selectedValue_ = 0;
    int hoverSeg_ = -1;
};

/**
 * Tactile semitone stepper (`-  +0 st  +`) for Pitch/Tune transposition (-12..+12 st).
 * Click `-`/`+` for exact +/-1 semitone steps, drag center LCD vertically to sweep,
 * or double-click center LCD to reset to 0 st.
 */
class SemitoneStepper final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SemitoneStepper();

    void setSemitones(int st);
    [[nodiscard]] int getSemitones() const noexcept { return semitones_; }

    std::function<void(int newSemitones)> onChanged;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    int semitones_ = 0;
    int dragStartSt_ = 0;
    float dragStartY_ = 0.0f;
    bool draggingCenter_ = false;
    int hoverZone_ = 0; // 0=none, 1=minus, 2=center, 3=plus
};

/**
 * Deterministic Seed LCD readout + one-click re-roll button (`[ 1987 ] [ ↻ ]`).
 * Replaces the misleading continuous knob on Movement's integer seed parameter.
 */
class SeedRerollControl final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SeedRerollControl();

    void setSeed(int seed);
    [[nodiscard]] int getSeed() const noexcept { return seed_; }

    std::function<void(int newSeed)> onChanged;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> getLcdRect() const noexcept;
    juce::Rectangle<float> getRerollRect() const noexcept;

    int seed_ = 1987;
    int dragStartSeed_ = 1987;
    float dragStartY_ = 0.0f;
    bool draggingLcd_ = false;
    bool hoverReroll_ = false;
};

/** Context-aware muted hardware spec badge (e.g. `l4003 12-bit compander`, `mf6-50 6-pole filter`). */
class SpecBadgeDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setText(const juce::String& text);
    void paint(juce::Graphics& g) override;

private:
    juce::String text_{ "l4003 12-bit compander" };
};

/**
 * Studio-calibrated vintage cream analog VU meter (-20..+3 VU, Akai crimson +3 zone).
 * Calibrated to 0 VU = -18 dBFS by default (clickable `-18▾` badge cycles -18 / -14 / -12 dBFS).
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
 * Teal -> Amber -> Akai Crimson segments with crisp ivory peak-hold tick.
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
 * Backlit MPC60 II teal-slate digital output telemetry bar showing live
 * pk (hold), rms loudness, crest factor (punch), and auto / soft ceil status.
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

/** Sleek horizontal backlit MPC60 II teal/crimson Gain Reduction (GR) meter (20 .. 0 dB). */
class GrArcMeterComponent final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(float grDb, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float grDb_ = 0.0f;
    float grPeak_ = 0.0f;
    int peakHoldFrames_ = 0;
    bool enabled_ = false;
};

/** Twin backlit teal-slate spinning tape reels + magnetic ribbon & crimson head glow. */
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

/** Backlit MPC60 II teal-slate LCD showing active sampler engine, spec badge & live waveform. */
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

/** Backlit teal-slate glass vacuum-tube bay with crimson & amber audio-reactive filaments. */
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
 * Interactive MPC60 II teal-slate EQ curve with live 24-band post-EQ spectrum overlay.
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

/** Live animated MPC60 II teal-slate oscilloscope wave + dust sparkle glints for movement module. */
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
 * Live backlit MPC60 II teal-slate readout for the pre-chain Pitch & Tune strip:
 * - Estimated musical key ("est: f min"), semitones/cents/formant, and Auto-Tune cents needle.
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
