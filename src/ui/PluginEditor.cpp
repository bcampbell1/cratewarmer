#include "ui/PluginEditor.h"
#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

namespace chonkbox
{
namespace
{
const juce::Colour kPanelBg{ 0xff161618 };
const juce::Colour kPanelInner{ 0xff1e1e21 };
const juce::Colour kAmber{ 0xfff09a36 };
const juce::Colour kIvory{ 0xffece6da };
const juce::Colour kMuted{ 0xff8d8880 };
const juce::Colour kBorder{ 0xff343336 };

void configureRotarySlider(juce::Slider& slider, juce::Label& label)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 20);
    slider.setColour(juce::Slider::rotarySliderFillColourId, kAmber);
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, kBorder);
    slider.setColour(juce::Slider::thumbColourId, kIvory);
    slider.setColour(juce::Slider::textBoxTextColourId, kIvory);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, kIvory);
    label.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
}
} // namespace

ChonkboxAudioProcessorEditor::ChonkboxAudioProcessorEditor(ChonkboxAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    configureRotarySlider(inputGainSlider_, inputLabel_);
    configureRotarySlider(mixSlider_, mixLabel_);
    configureRotarySlider(outputGainSlider_, outputLabel_);

    bypassButton_.setColour(juce::ToggleButton::textColourId, kIvory);
    bypassButton_.setColour(juce::ToggleButton::tickColourId, kAmber);
    bypassButton_.setColour(juce::ToggleButton::tickDisabledColourId, kMuted);

    addAndMakeVisible(inputGainSlider_);
    addAndMakeVisible(mixSlider_);
    addAndMakeVisible(outputGainSlider_);
    addAndMakeVisible(bypassButton_);

    addAndMakeVisible(inputLabel_);
    addAndMakeVisible(mixLabel_);
    addAndMakeVisible(outputLabel_);

    auto& apvts = processor_.getAPVTS();
    inputAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kInputGainDb, inputGainSlider_);
    mixAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kMix, mixSlider_);
    outputAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kOutputGainDb, outputGainSlider_);
    bypassAttachment_ = std::make_unique<ButtonAttachment>(apvts, params::kBypass, bypassButton_);

    setSize(480, 250);
}

void ChonkboxAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kPanelBg);

    const auto panelBounds = getLocalBounds().reduced(14).toFloat();
    g.setColour(kPanelInner);
    g.fillRoundedRectangle(panelBounds, 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(panelBounds, 6.0f, 1.0f);

    // Header brand title — always uppercase, no tagline.
    g.setColour(kIvory);
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawText("CHONKBOX", 30, 24, 260, 32, juce::Justification::centredLeft, false);

    // Warm amber accent divider rule
    g.setColour(kAmber);
    g.fillRect(30, 62, getWidth() - 60, 2);
}

void ChonkboxAudioProcessorEditor::resized()
{
    bypassButton_.setBounds(getWidth() - 122, 26, 92, 28);

    const int topY = 88;
    const int labelH = 20;
    const int knobW = 110;
    const int knobH = 112;
    const int spacing = 36;
    const int totalW = 3 * knobW + 2 * spacing;
    const int startX = (getWidth() - totalW) / 2;

    inputLabel_.setBounds(startX, topY, knobW, labelH);
    inputGainSlider_.setBounds(startX, topY + labelH, knobW, knobH);

    mixLabel_.setBounds(startX + knobW + spacing, topY, knobW, labelH);
    mixSlider_.setBounds(startX + knobW + spacing, topY + labelH, knobW, knobH);

    outputLabel_.setBounds(startX + 2 * (knobW + spacing), topY, knobW, labelH);
    outputGainSlider_.setBounds(startX + 2 * (knobW + spacing), topY + labelH, knobW, knobH);
}
} // namespace chonkbox
