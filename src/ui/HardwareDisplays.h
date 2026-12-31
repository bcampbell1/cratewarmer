#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace chonkbox::ui
{
/** Warm backlit analog VU meter with curved scale (-20..+3 dB) and smooth needle. */
class VuMeterComponent final : public juce::Component
{
public:
    explicit VuMeterComponent(juce::String channelLabel);

    void setLevel(float linearLevel);
    void paint(juce::Graphics& g) override;

private:
    juce::String channelLabel_;
    float needlePos_ = 0.0f; // 0..1
};

/** Dual vertical stereo peak LED bar meter (green -> amber -> red segments). */
class LedBarMeterComponent final : public juce::Component
{
public:
    void setLevels(float peakL, float peakR);
    void paint(juce::Graphics& g) override;

private:
    float levelL_ = 0.0f;
    float levelR_ = 0.0f;
};

/** Backlit amber Dynamics Gain Reduction (GR) arc meter (0..20 dB). */
class GrArcMeterComponent final : public juce::Component
{
public:
    void setGainReductionDb(float grDb);
    void paint(juce::Graphics& g) override;

private:
    float grDb_ = 0.0f;
};

/** Procedural twin brushed-metal spinning tape reels window for TAPE module. */
class TapeReelDisplay final : public juce::Component
{
public:
    void advance(bool running, float speedFactor);
    void paint(juce::Graphics& g) override;

private:
    void drawReel(juce::Graphics& g, float cx, float cy, float radius) const;
    float angle_ = 0.0f;
};

/** Amber CRT/LCD window for SAMPLER module displaying model and waveform. */
class SamplerLcdDisplay final : public juce::Component
{
public:
    void setState(const juce::String& modelName, float bits, float rateKhz, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    juce::String modelName_{ "SP-1200" };
    float bits_ = 12.0f;
    float rateKhz_ = 26.04f;
    bool enabled_ = true;
};

/** Warm glowing glass vacuum-tube bay for SATURATION module. */
class TubeGlowDisplay final : public juce::Component
{
public:
    void setState(float drive01, int modelIdx, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float drive_ = 0.25f;
    int modelIdx_ = 0;
    bool enabled_ = true;
};

/** Live amber EQ & HPF/LPF frequency-response curve for TONE module. */
class EqCurveDisplay final : public juce::Component
{
public:
    void setState(float lowDb, float midDb, float highDb, float hpfHz, float lpfHz, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float lowDb_ = 0.0f;
    float midDb_ = 0.0f;
    float highDb_ = 0.0f;
    float hpfHz_ = 20.0f;
    float lpfHz_ = 20000.0f;
    bool enabled_ = true;
};

/** Live animated amber wobble LFO waveform display for MOVEMENT module. */
class MovementWaveDisplay final : public juce::Component
{
public:
    void advance(float wow, float flutter, float drift, bool enabled);
    void paint(juce::Graphics& g) override;

private:
    float phase_ = 0.0f;
    float wow_ = 0.0f;
    float flutter_ = 0.0f;
    float drift_ = 0.0f;
    bool enabled_ = true;
};

/** Compact amber routing flow strip showing active 6-module order. */
class RoutingFlowDisplay final : public juce::Component
{
public:
    void setRoutingIndex(int routingIdx);
    void paint(juce::Graphics& g) override;

private:
    int routingIdx_ = 0;
};
} // namespace chonkbox::ui
