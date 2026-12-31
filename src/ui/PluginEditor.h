#pragma once

#include "ui/CratewarmerLookAndFeel.h"
#include "ui/HardwareDisplays.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

namespace chonkbox
{
class ChonkboxAudioProcessor;

/**
 * Full Phase 5 vintage brushed-charcoal hardware UI for CRATEWARMER (by Crates).
 * Always displays "CRATEWARMER" uppercase with NO tagline.
 */
class ChonkboxAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit ChonkboxAudioProcessorEditor(ChonkboxAudioProcessor& proc);
    ~ChonkboxAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct MiniKnob
    {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        juce::Rectangle<int> bounds;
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

    MiniKnob& makeKnob(const char* paramId, const juce::String& title, bool showTextBox = true);
    ComboItem makeCombo(const char* paramId, const juce::StringArray& items);
    PowerLed makePowerLed(const char* paramId);
    void placeKnob(MiniKnob& k, int x, int y, int w, int h);
    void updatePresetLabel();
    void updateCategoryPillStates();
    void timerCallback() override;

    ChonkboxAudioProcessor& processor_;
    ui::CratewarmerLookAndFeel lookAndFeel_;
    juce::Image brushedTexture_;

    // Top bar
    juce::TextButton prevPresetBtn_{ "<" };
    juce::TextButton nextPresetBtn_{ ">" };
    juce::Label presetNameLabel_;
    juce::TextButton savePresetBtn_{ "SAVE" };
    juce::TextButton dupPresetBtn_{ "DUP" };
    juce::TextButton slotABtn_{ "A" };
    juce::TextButton slotBBtn_{ "B" };
    juce::TextButton copySlotBtn_{ "A>B" };
    juce::ToggleButton bypassBtn_{ "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt_;

    // Upper macro & metering strip
    std::array<std::unique_ptr<juce::Slider>, 7> topSliders_; // Texture, Warmth, Crunch, Weight, Mov, Tone, Mix
    std::array<std::unique_ptr<juce::Label>, 7> topLabels_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 7> topAtts_;

    ui::VuMeterComponent vuL_{ "L" };
    ui::VuMeterComponent vuR_{ "R" };
    ui::LedBarMeterComponent ledMeter_;
    juce::Slider inputTrimSlider_;
    juce::Slider outputGainSlider_;
    juce::Label inputTrimLabel_{ {}, "INPUT" };
    juce::Label outputGainLabel_{ {}, "OUTPUT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAtt_;

    // 6 Module bays
    std::array<PowerLed, 6> moduleLeds_;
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

    // Bottom bar
    ui::RoutingFlowDisplay routingFlow_;
    juce::String activeCategory_{ "All" };
    std::vector<std::unique_ptr<juce::TextButton>> categoryPills_;

    // Cached panel geometry for paint()
    juce::Rectangle<float> macroPanelBounds_;
    juce::Rectangle<float> meterPanelBounds_;
    std::array<juce::Rectangle<float>, 6> moduleBounds_{};
    juce::Rectangle<float> routingPanelBounds_;
    juce::Rectangle<float> categoryPanelBounds_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChonkboxAudioProcessorEditor)
};
} // namespace chonkbox
