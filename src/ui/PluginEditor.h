#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace chonkbox
{
class ChonkboxAudioProcessor;

/**
 * Phase 2 hardware-themed editor: global gain/mix/bypass + full SAMPLER module bay.
 * Strictly displays "CHONKBOX" uppercase with no tagline.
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
    void timerCallback() override;
    void updateLcdState();

    ChonkboxAudioProcessor& processor_;

    // Global controls
    juce::Slider inputGainSlider_;
    juce::Slider mixSlider_;
    juce::Slider outputGainSlider_;
    juce::ToggleButton bypassButton_{ "BYPASS" };

    juce::Label inputLabel_{ {}, "INPUT" };
    juce::Label mixLabel_{ {}, "MIX" };
    juce::Label outputLabel_{ {}, "OUTPUT" };

    // Sampler module controls
    juce::ToggleButton samplerEnabledButton_{ "ON" };
    juce::ComboBox modelBox_;
    juce::Slider bitDepthSlider_;
    juce::Slider sampleRateSlider_;
    juce::Slider reconSlider_;
    juce::Slider aliasSlider_;
    juce::ComboBox quantModeBox_;
    juce::ComboBox spOutModeBox_;

    juce::Label bitDepthLabel_{ {}, "BIT DEPTH" };
    juce::Label sampleRateLabel_{ {}, "SAMPLE RATE" };
    juce::Label reconLabel_{ {}, "RECON" };
    juce::Label aliasLabel_{ {}, "ALIAS" };
    juce::Label quantLabel_{ {}, "QUANTIZATION" };
    juce::Label spOutLabel_{ {}, "SP-1200 OUT" };

    juce::String lcdModelText_{ "SP-1200" };
    juce::String lcdSubText_{ "12-bit linear • 26.04 kHz" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<SliderAttachment> inputAttachment_;
    std::unique_ptr<SliderAttachment> mixAttachment_;
    std::unique_ptr<SliderAttachment> outputAttachment_;
    std::unique_ptr<ButtonAttachment> bypassAttachment_;

    std::unique_ptr<ButtonAttachment> samplerEnabledAttachment_;
    std::unique_ptr<ComboAttachment> modelAttachment_;
    std::unique_ptr<SliderAttachment> bitDepthAttachment_;
    std::unique_ptr<SliderAttachment> sampleRateAttachment_;
    std::unique_ptr<SliderAttachment> reconAttachment_;
    std::unique_ptr<SliderAttachment> aliasAttachment_;
    std::unique_ptr<ComboAttachment> quantModeAttachment_;
    std::unique_ptr<ComboAttachment> spOutModeAttachment_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChonkboxAudioProcessorEditor)
};
} // namespace chonkbox
