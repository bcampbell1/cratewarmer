#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace chonkbox
{
class ChonkboxAudioProcessor;

/**
 * Minimal Phase 1 hardware-themed editor for pass-through testing.
 * Strictly displays "CHONKBOX" uppercase with no tagline.
 */
class ChonkboxAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ChonkboxAudioProcessorEditor(ChonkboxAudioProcessor& proc);
    ~ChonkboxAudioProcessorEditor() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    ChonkboxAudioProcessor& processor_;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChonkboxAudioProcessorEditor)
};
} // namespace chonkbox
