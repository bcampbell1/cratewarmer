#include "ui/PluginEditor.h"
#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

#include <cmath>

namespace chonkbox
{
namespace
{
const juce::Colour kPanelBg{ 0xff141416 };
const juce::Colour kPanelInner{ 0xff1d1d20 };
const juce::Colour kBayBg{ 0xff17171a };
const juce::Colour kLcdBg{ 0xff1a1207 };
const juce::Colour kAmber{ 0xfff09a36 };
const juce::Colour kAmberDim{ 0xff8c5a1f };
const juce::Colour kIvory{ 0xffece6da };
const juce::Colour kMuted{ 0xff8d8880 };
const juce::Colour kBorder{ 0xff343336 };

void configureRotarySlider(juce::Slider& slider, juce::Label& label)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 18);
    slider.setColour(juce::Slider::rotarySliderFillColourId, kAmber);
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, kBorder);
    slider.setColour(juce::Slider::thumbColourId, kIvory);
    slider.setColour(juce::Slider::textBoxTextColourId, kIvory);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, kIvory);
    label.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
}

void configureComboBox(juce::ComboBox& box, juce::Label& label, const juce::StringArray& items)
{
    for (int i = 0; i < items.size(); ++i)
        box.addItem(items[i], i + 1);

    box.setColour(juce::ComboBox::backgroundColourId, kPanelInner);
    box.setColour(juce::ComboBox::textColourId, kIvory);
    box.setColour(juce::ComboBox::outlineColourId, kBorder);
    box.setColour(juce::ComboBox::arrowColourId, kAmber);

    label.setJustificationType(juce::Justification::centredLeft);
    label.setColour(juce::Label::textColourId, kMuted);
    label.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
}
} // namespace

ChonkboxAudioProcessorEditor::ChonkboxAudioProcessorEditor(ChonkboxAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    configureRotarySlider(inputGainSlider_, inputLabel_);
    configureRotarySlider(mixSlider_, mixLabel_);
    configureRotarySlider(outputGainSlider_, outputLabel_);

    configureRotarySlider(bitDepthSlider_, bitDepthLabel_);
    configureRotarySlider(sampleRateSlider_, sampleRateLabel_);
    configureRotarySlider(reconSlider_, reconLabel_);
    configureRotarySlider(aliasSlider_, aliasLabel_);

    modelBox_.addItemList({ "SP-1200", "MPC60", "S950" }, 1);
    modelBox_.setColour(juce::ComboBox::backgroundColourId, kPanelInner);
    modelBox_.setColour(juce::ComboBox::textColourId, kAmber);
    modelBox_.setColour(juce::ComboBox::outlineColourId, kAmberDim);
    modelBox_.setColour(juce::ComboBox::arrowColourId, kAmber);

    configureComboBox(quantModeBox_, quantLabel_, { "Classic", "Mid-Rise", "Dithered", "Hard Clip" });
    configureComboBox(spOutModeBox_, spOutLabel_, { "Out 1-2 (SSM2044)", "Out 3-6 (Static)", "Out 7-8 (Raw)" });

    bypassButton_.setColour(juce::ToggleButton::textColourId, kIvory);
    bypassButton_.setColour(juce::ToggleButton::tickColourId, kAmber);
    bypassButton_.setColour(juce::ToggleButton::tickDisabledColourId, kMuted);

    samplerEnabledButton_.setColour(juce::ToggleButton::textColourId, kAmber);
    samplerEnabledButton_.setColour(juce::ToggleButton::tickColourId, kAmber);
    samplerEnabledButton_.setColour(juce::ToggleButton::tickDisabledColourId, kMuted);

    for (auto* c : std::initializer_list<juce::Component*>{
             &inputGainSlider_, &mixSlider_, &outputGainSlider_, &bypassButton_,
             &inputLabel_, &mixLabel_, &outputLabel_,
             &samplerEnabledButton_, &modelBox_,
             &bitDepthSlider_, &sampleRateSlider_, &reconSlider_, &aliasSlider_,
             &bitDepthLabel_, &sampleRateLabel_, &reconLabel_, &aliasLabel_,
             &quantModeBox_, &spOutModeBox_, &quantLabel_, &spOutLabel_ })
    {
        addAndMakeVisible(*c);
    }

    auto& apvts = processor_.getAPVTS();
    inputAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kInputGainDb, inputGainSlider_);
    mixAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kMix, mixSlider_);
    outputAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kOutputGainDb, outputGainSlider_);
    bypassAttachment_ = std::make_unique<ButtonAttachment>(apvts, params::kBypass, bypassButton_);

    samplerEnabledAttachment_ = std::make_unique<ButtonAttachment>(apvts, params::kSamplerEnabled, samplerEnabledButton_);
    modelAttachment_ = std::make_unique<ComboAttachment>(apvts, params::kSamplerModel, modelBox_);
    bitDepthAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kSamplerBitDepth, bitDepthSlider_);
    sampleRateAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kSamplerRateHz, sampleRateSlider_);
    reconAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kSamplerRecon, reconSlider_);
    aliasAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kSamplerAlias, aliasSlider_);
    quantModeAttachment_ = std::make_unique<ComboAttachment>(apvts, params::kSamplerQuantMode, quantModeBox_);
    spOutModeAttachment_ = std::make_unique<ComboAttachment>(apvts, params::kSp1200OutMode, spOutModeBox_);

    updateLcdState();
    startTimerHz(15);
    setSize(680, 440);
}

ChonkboxAudioProcessorEditor::~ChonkboxAudioProcessorEditor()
{
    stopTimer();
}

void ChonkboxAudioProcessorEditor::timerCallback()
{
    updateLcdState();
}

void ChonkboxAudioProcessorEditor::updateLcdState()
{
    const auto& apvts = processor_.getAPVTS();
    const int modelIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSamplerModel)->load()));
    const float bits = apvts.getRawParameterValue(params::kSamplerBitDepth)->load();
    const float rateKhz = apvts.getRawParameterValue(params::kSamplerRateHz)->load() / 1000.0f;

    juce::String newModel;
    juce::String archLabel;
    switch (modelIdx)
    {
        case 0:
            newModel = "SP-1200";
            archLabel = "linear PCM";
            break;
        case 1:
            newModel = "MPC60";
            archLabel = "non-linear companded";
            break;
        case 2:
            newModel = "S950";
            archLabel = "6th-order Butterworth";
            break;
        default:
            newModel = "SP-1200";
            archLabel = "linear PCM";
            break;
    }

    const juce::String newSub = juce::String(bits, 1) + " bit " + archLabel + "  |  " + juce::String(rateKhz, 2) + " kHz";
    const bool spSelected = (modelIdx == 0);
    spOutModeBox_.setEnabled(spSelected);
    spOutLabel_.setColour(juce::Label::textColourId, spSelected ? kIvory : kMuted.withAlpha(0.5f));

    if (newModel != lcdModelText_ || newSub != lcdSubText_)
    {
        lcdModelText_ = newModel;
        lcdSubText_ = newSub;
        repaint();
    }
}

void ChonkboxAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kPanelBg);

    const auto outerPanel = getLocalBounds().reduced(12).toFloat();
    g.setColour(kPanelInner);
    g.fillRoundedRectangle(outerPanel, 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(outerPanel, 6.0f, 1.0f);

    // Brand header — always uppercase, no tagline.
    g.setColour(kIvory);
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawText("CHONKBOX", 28, 22, 260, 30, juce::Justification::centredLeft, false);

    // Amber accent line under header
    g.setColour(kAmber);
    g.fillRect(28, 58, getWidth() - 56, 2);

    // Module 02 — SAMPLER bay
    const auto bay = juce::Rectangle<float>(28.0f, 182.0f, static_cast<float>(getWidth() - 56), 230.0f);
    g.setColour(kBayBg);
    g.fillRoundedRectangle(bay, 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(bay, 6.0f, 1.0f);

    g.setColour(kIvory);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText("SAMPLER", 44, 192, 120, 22, juce::Justification::centredLeft, false);

    // Vintage amber LCD readout inside sampler bay
    const auto lcd = juce::Rectangle<float>(44.0f, 222.0f, 286.0f, 56.0f);
    g.setColour(kLcdBg);
    g.fillRoundedRectangle(lcd, 4.0f);
    g.setColour(kAmberDim);
    g.drawRoundedRectangle(lcd, 4.0f, 1.0f);

    g.setColour(kAmber);
    g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    g.drawText(lcdModelText_, 56, 228, 262, 24, juce::Justification::centredLeft, false);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::plain)));
    g.drawText(lcdSubText_, 56, 254, 262, 16, juce::Justification::centredLeft, false);
}

void ChonkboxAudioProcessorEditor::resized()
{
    bypassButton_.setBounds(getWidth() - 118, 24, 90, 26);

    // Global gain/mix strip
    const int stripY = 68;
    const int knobW = 104;
    const int knobH = 84;
    const int labelH = 16;
    const int stripSpacing = 64;
    const int stripStartX = (getWidth() - (3 * knobW + 2 * stripSpacing)) / 2;

    inputLabel_.setBounds(stripStartX, stripY, knobW, labelH);
    inputGainSlider_.setBounds(stripStartX, stripY + labelH, knobW, knobH);

    mixLabel_.setBounds(stripStartX + knobW + stripSpacing, stripY, knobW, labelH);
    mixSlider_.setBounds(stripStartX + knobW + stripSpacing, stripY + labelH, knobW, knobH);

    outputLabel_.setBounds(stripStartX + 2 * (knobW + stripSpacing), stripY, knobW, labelH);
    outputGainSlider_.setBounds(stripStartX + 2 * (knobW + stripSpacing), stripY + labelH, knobW, knobH);

    // Sampler bay header controls
    samplerEnabledButton_.setBounds(132, 190, 56, 24);
    modelBox_.setBounds(346, 236, 150, 28);

    // Sampler rotary row
    const int rowY = 290;
    const int sKnobW = 94;
    const int sKnobH = 86;
    const int sGap = 18;
    const int sStartX = 44;

    bitDepthLabel_.setBounds(sStartX, rowY, sKnobW, labelH);
    bitDepthSlider_.setBounds(sStartX, rowY + labelH, sKnobW, sKnobH);

    sampleRateLabel_.setBounds(sStartX + (sKnobW + sGap), rowY, sKnobW, labelH);
    sampleRateSlider_.setBounds(sStartX + (sKnobW + sGap), rowY + labelH, sKnobW, sKnobH);

    reconLabel_.setBounds(sStartX + 2 * (sKnobW + sGap), rowY, sKnobW, labelH);
    reconSlider_.setBounds(sStartX + 2 * (sKnobW + sGap), rowY + labelH, sKnobW, sKnobH);

    aliasLabel_.setBounds(sStartX + 3 * (sKnobW + sGap), rowY, sKnobW, labelH);
    aliasSlider_.setBounds(sStartX + 3 * (sKnobW + sGap), rowY + labelH, sKnobW, sKnobH);

    // Sampler selector dropdowns (right column)
    const int dropX = 496;
    const int dropW = 140;
    quantLabel_.setBounds(dropX, 294, dropW, 14);
    quantModeBox_.setBounds(dropX, 310, dropW, 24);

    spOutLabel_.setBounds(dropX, 344, dropW, 14);
    spOutModeBox_.setBounds(dropX, 360, dropW, 24);
}
} // namespace chonkbox
