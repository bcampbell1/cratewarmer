#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

namespace chonkbox
{
class ChonkboxAudioProcessor;

/**
 * Functional Phase 3 audition editor with tabbed access to all 6 DSP modules.
 * Strictly displays "CHONKBOX" uppercase with no tagline.
 * (Full single-panel vintage hardware GUI is scheduled for Phase 5.)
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
    enum class ModuleTab
    {
        Tape = 0,
        Sampler = 1,
        Saturation = 2,
        Tone = 3,
        Dynamics = 4,
        Movement = 5
    };

    struct ControlSlot
    {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
        ModuleTab tab = ModuleTab::Tape;
    };

    void addKnob(ModuleTab tab, const char* paramId, const juce::String& title);
    void addChoice(ModuleTab tab, const char* paramId, const juce::String& title, const juce::StringArray& items);
    void addToggle(ModuleTab tab, const char* paramId, const juce::String& title);
    void setActiveTab(ModuleTab tab);
    void layoutActiveTab();
    void timerCallback() override;

    ChonkboxAudioProcessor& processor_;
    ModuleTab activeTab_ = ModuleTab::Tape;

    // Global top strip
    juce::Slider inputGainSlider_;
    juce::Slider mixSlider_;
    juce::Slider outputGainSlider_;
    juce::ToggleButton bypassButton_{ "BYPASS" };
    juce::Label inputLabel_{ {}, "INPUT" };
    juce::Label mixLabel_{ {}, "MIX" };
    juce::Label outputLabel_{ {}, "OUTPUT" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> inputAttachment_;
    std::unique_ptr<SliderAttachment> mixAttachment_;
    std::unique_ptr<SliderAttachment> outputAttachment_;
    std::unique_ptr<ButtonAttachment> bypassAttachment_;

    // 6 module tab buttons
    std::array<juce::TextButton, 6> tabButtons_;
    std::vector<ControlSlot> controls_;

    float currentGrDb_ = 0.0f;
    juce::String lcdTitle_{ "VINTAGE TAPE" };
    juce::String lcdSub_{ "Module 01" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChonkboxAudioProcessorEditor)
};
} // namespace chonkbox
