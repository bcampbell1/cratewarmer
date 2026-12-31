#pragma once

#include "ui/AboutOverlay.h"
#include "ui/CratewarmerLookAndFeel.h"
#include "ui/HardwareDisplays.h"
#include "ui/PresetBrowserOverlay.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

namespace cratewarmer
{
class CratewarmerAudioProcessor;

/**
 * Refined dusty phosphor green 1988 drum-sampler UI for CRATEWARMER (by Crates).
 * - Always uppercase "CRATEWARMER" + 3D angled milk crate logo, NO tagline.
 * - Old-school computer monospace typography throughout.
 * - Clean INIT load (all 6 modules OFF, dimmed clearly) + RESET button.
 * - Always-active independent post-chain global controls (incl. GHOST/RING/WARP/SUB FX).
 * - Full Preset Browser overlay with category sidebar & live search.
 * - Interactive TONE EQ nodes & click-to-toggle ROUTING strip.
 */
class CratewarmerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit CratewarmerAudioProcessorEditor(CratewarmerAudioProcessor& proc);
    ~CratewarmerAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct MiniKnob
    {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    struct ComboItem
    {
        std::unique_ptr<juce::ComboBox> box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };

    struct PowerLed
    {
        std::unique_ptr<juce::ToggleButton> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    };

    MiniKnob& makeKnob(const char* paramId, const juce::String& title, bool showTextBox = false);
    ComboItem makeCombo(const char* paramId, const juce::StringArray& items);
    PowerLed makePowerLed(const char* paramId);
    void placeKnob(MiniKnob& k, int x, int y, int w, int h);
    void updatePresetLabel();
    void togglePresetBrowser(bool show);
    void toggleAboutOverlay(bool show);
    void timerCallback() override;

    CratewarmerAudioProcessor& processor_;
    ui::CratewarmerLookAndFeel lookAndFeel_;
    juce::Image steelTexture_;

    // Top bar
    juce::TextButton prevPresetBtn_{ "<" };
    juce::TextButton presetDisplayBtn_{ "INIT - Clean" };
    juce::TextButton nextPresetBtn_{ ">" };
    juce::TextButton savePresetBtn_{ "SAVE" };
    juce::TextButton dupPresetBtn_{ "DUP" };
    juce::TextButton resetBtn_{ "RESET" };
    juce::TextButton slotABtn_{ "A" };
    juce::TextButton slotBBtn_{ "B" };
    juce::TextButton copySlotBtn_{ "A>B" };
    juce::ToggleButton bypassBtn_{ "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt_;

    // Upper independent post-chain global strip:
    // [0] Texture, [1..5] Warmth, Crunch, Weight, Tone, Mix, [6..9] Ghost, Ring, Warp, Sub
    std::array<std::unique_ptr<juce::Slider>, 10> topSliders_;
    std::array<std::unique_ptr<juce::Label>, 10> topLabels_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> topAtts_;

    ui::VuMeterComponent vuL_{ "L" };
    ui::VuMeterComponent vuR_{ "R" };
    ui::OutputTelemetryDisplay outputTelemetry_;
    ui::LedBarMeterComponent ledMeter_;
    juce::ToggleButton autoGainBtn_{ "AUTO GAIN" };
    juce::ToggleButton softClipBtn_{ "SOFT CLIP" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> softClipAtt_;
    juce::Slider inputTrimSlider_;
    juce::Slider outputGainSlider_;
    juce::Label inputTrimLabel_{ {}, "INPUT" };
    juce::Label outputGainLabel_{ {}, "OUTPUT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAtt_;

    // 6 Module bays
    std::array<PowerLed, 6> moduleLeds_;
    std::array<bool, 6> moduleEnabledState_{};
    ui::TapeReelDisplay tapeReelDisplay_;
    ui::SamplerLcdDisplay samplerLcdDisplay_;
    ui::TubeGlowDisplay tubeGlowDisplay_;
    ui::EqCurveDisplay eqCurveDisplay_;
    ui::GrArcMeterComponent grMeter_;
    ui::MovementWaveDisplay movementWaveDisplay_;

    ComboItem tapePersCombo_;
    ComboItem tapeSpeedCombo_;
    ComboItem samplerModelCombo_;
    ComboItem samplerQuantCombo_;
    ComboItem spOutCombo_;
    ComboItem satModelCombo_;
    ComboItem tonePlaceCombo_;
    ComboItem routingCombo_;

    std::vector<std::unique_ptr<MiniKnob>> moduleKnobs_;

    // Bottom clean routing bar + utility pills
    ui::RoutingFlowDisplay routingFlow_;
    juce::TextButton scaleBtn_{ "100%" };
    juce::TextButton aboutBtn_{ "ABOUT" };
    int scaleMode_ = 1; // 0=85%, 1=100%, 2=115%

    // Full Preset Browser & About overlays
    std::unique_ptr<ui::PresetBrowserOverlay> presetOverlay_;
    std::unique_ptr<ui::AboutOverlay> aboutOverlay_;

    // Hover helper text window (parented inside the editor for clean DAW compatibility)
    juce::TooltipWindow tooltipWindow_{ this, 380 };

    // Cached panel geometry
    juce::Rectangle<float> upperStripBounds_;
    juce::Rectangle<float> fxDeckBounds_;
    std::array<juce::Rectangle<float>, 6> moduleBounds_{};
    juce::Rectangle<float> bottomBarBounds_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CratewarmerAudioProcessorEditor)
};
} // namespace cratewarmer
