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
 * Dusty phosphor green 1988 drum-sampler UI for CRATEWARMER (by Crates).
 * - Always uppercase "CRATEWARMER" + 3D angled milk crate logo, NO tagline.
 * - All-lowercase Menlo monospace typography across controls, meters, and overlays.
 * - True top-to-bottom signal flow:
 *     6 draggable module bays (left -> right) -> chain bridge -> master / post-chain & metering deck.
 * - Drag any module bay header left/right to reorder the live DSP chain with click-free crossfading.
 * - Clean INIT load (all 6 modules OFF, dimmed clearly) + reset button.
 * - Always-active post-chain global strip with 4 independent stackable FX (ghost/ring/warp/sub),
 *   auto gain, soft clip, and RMS/Peak/Crest CRT telemetry.
 */
class CratewarmerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit CratewarmerAudioProcessorEditor(CratewarmerAudioProcessor& proc);
    ~CratewarmerAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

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
    void layoutModuleBays();
    [[nodiscard]] int hitTestModuleHeaderSlot(juce::Point<float> pos) const noexcept;
    void updatePresetLabel();
    void togglePresetBrowser(bool show);
    void toggleAboutOverlay(bool show);
    void timerCallback() override;

    CratewarmerAudioProcessor& processor_;
    ui::CratewarmerLookAndFeel lookAndFeel_;
    juce::Image steelTexture_;

    // Top bar
    juce::TextButton prevPresetBtn_{ "<" };
    juce::TextButton presetDisplayBtn_{ "init - clean" };
    juce::TextButton nextPresetBtn_{ ">" };
    juce::TextButton savePresetBtn_{ "save" };
    juce::TextButton dupPresetBtn_{ "dup" };
    juce::TextButton resetBtn_{ "reset" };
    juce::TextButton slotABtn_{ "a" };
    juce::TextButton slotBBtn_{ "b" };
    juce::TextButton copySlotBtn_{ "a>b" };
    juce::ToggleButton bypassBtn_{ "bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt_;

    // Master / post-chain global strip (bottom deck):
    // [0] texture, [1..5] warmth, crunch, weight, tone, mix, [6..9] ghost, ring, warp, sub
    std::array<std::unique_ptr<juce::Slider>, 10> topSliders_;
    std::array<std::unique_ptr<juce::Label>, 10> topLabels_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> topAtts_;

    ui::VuMeterComponent vuL_{ "l" };
    ui::VuMeterComponent vuR_{ "r" };
    ui::OutputTelemetryDisplay outputTelemetry_;
    ui::LedBarMeterComponent ledMeter_;
    juce::ToggleButton autoGainBtn_{ "auto gain" };
    juce::ToggleButton softClipBtn_{ "soft clip" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> softClipAtt_;
    juce::Slider inputTrimSlider_;
    juce::Slider outputGainSlider_;
    juce::Label inputTrimLabel_{ {}, "input" };
    juce::Label outputGainLabel_{ {}, "output" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAtt_;

    // 6 Draggable Module bays
    std::array<PowerLed, 6> moduleLeds_;
    std::array<bool, 6> moduleEnabledState_{};
    std::array<int, 6> displayedOrder_{ 0, 1, 2, 3, 4, 5 };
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

    // Slim signal-bridge bar utility buttons
    juce::TextButton scaleBtn_{ "100%" };
    juce::TextButton aboutBtn_{ "about" };
    int scaleMode_ = 1; // 0=85%, 1=100%, 2=115%

    // Full Preset Browser & About overlays
    std::unique_ptr<ui::PresetBrowserOverlay> presetOverlay_;
    std::unique_ptr<ui::AboutOverlay> aboutOverlay_;

    // Hover helper text window (parented inside the editor for clean DAW compatibility)
    juce::TooltipWindow tooltipWindow_{ this, 380 };

    // Cached panel geometry
    std::array<juce::Rectangle<float>, 6> slotBounds_{};   // indexed by visual slot 0..5
    std::array<juce::Rectangle<float>, 6> moduleBounds_{}; // indexed by module id 0..5
    juce::Rectangle<float> bridgeBarBounds_;
    juce::Rectangle<float> masterDeckBounds_;
    juce::Rectangle<float> fxDeckBounds_;

    // Drag-to-reorder state for the 6 module bays
    int dragSourceSlot_ = -1;
    int dragTargetSlot_ = -1;
    float dragStartX_ = 0.0f;
    float dragCurrentX_ = 0.0f;
    bool dragActive_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CratewarmerAudioProcessorEditor)
};
} // namespace cratewarmer
