#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>

namespace cratewarmer::ui
{
/** Warm dusty sage-phosphor backlit analog VU meter (-20..+3 dB, red clip zone). */
class VuMeterComponent final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit VuMeterComponent(juce::String channelLabel);

    void setLevel(float linearLevel);
    void paint(juce::Graphics& g) override;

private:
    juce::String channelLabel_;
    float needlePos_ = 0.0f;
};

/**
 * Dual vertical stereo RMS + Peak + Peak-Hold LED bar meter with top CLIP latch.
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
 * PEAK (hold), RMS loudness, CREST factor (punch), and AUTO GAIN / SOFT CLIP status.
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

/** Twin brushed-metal spinning tape reels window for TAPE module. */
class TapeReelDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void advance(bool running, float speedFactor, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    void drawReel(juce::Graphics& g, float cx, float cy, float radius) const;
    float angle_ = 0.0f;
    bool enabled_ = false;
};

/** Dusty phosphor green dot-matrix CRT/LCD window for SAMPLER module. */
class SamplerLcdDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(const juce::String& modelName, float bits, float rateKhz, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    juce::String modelName_{ "SP-1200" };
    float bits_ = 12.0f;
    float rateKhz_ = 26.04f;
    bool enabled_ = false;
};

/** Glass vacuum-tube bay for SATURATION module (dim/dark when OFF). */
class TubeGlowDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(float drive01, int modelIdx, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float drive_ = 0.20f;
    int modelIdx_ = 0;
    bool enabled_ = false;
};

/**
 * Interactive phosphor CRT EQ curve for TONE module.
 * Dragging the LOW / MID / HIGH round nodes updates the plugin parameters live!
 */
class EqCurveDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(float lowDb, float midDb, float highDb, float hpfHz, float lpfHz, bool enabled);
    std::function<void(int bandIdx, float newDb)> onBandDragged;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent&) override { activeNode_ = -1; }

private:
    juce::Point<float> getNodePos(int bandIdx) const noexcept;

    float lowDb_ = 0.0f;
    float midDb_ = 0.0f;
    float highDb_ = 0.0f;
    float hpfHz_ = 20.0f;
    float lpfHz_ = 20000.0f;
    bool enabled_ = false;
    int activeNode_ = -1;
};

/** Live animated phosphor CRT oscilloscope wave for MOVEMENT module. */
class MovementWaveDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void advance(float wow, float flutter, float drift, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float phase_ = 0.0f;
    float wow_ = 0.0f;
    float flutter_ = 0.0f;
    float drift_ = 0.0f;
    bool enabled_ = false;
};

/**
 * Interactive full-width routing flowchart mirroring live module ON/OFF states.
 * Clicking any module block toggles that module ON/OFF directly!
 */
class RoutingFlowDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setState(int routingIdx, const std::array<bool, 6>& moduleEnabled);
    std::function<void(int moduleIdx)> onModuleClicked;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    int routingIdx_ = 0;
    std::array<bool, 6> moduleEnabled_{};
    std::array<juce::Rectangle<float>, 6> chipBounds_{};
    std::array<int, 6> chipOrder_{ 0, 1, 2, 3, 4, 5 };
};
} // namespace cratewarmer::ui
