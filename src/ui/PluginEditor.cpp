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

void styleRotary(juce::Slider& slider)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 15);
    slider.setColour(juce::Slider::rotarySliderFillColourId, kAmber);
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, kBorder);
    slider.setColour(juce::Slider::thumbColourId, kIvory);
    slider.setColour(juce::Slider::textBoxTextColourId, kIvory);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

void styleSmallButton(juce::TextButton& btn)
{
    btn.setColour(juce::TextButton::buttonColourId, kPanelInner);
    btn.setColour(juce::TextButton::buttonOnColourId, kAmberDim);
    btn.setColour(juce::TextButton::textColourOffId, kIvory);
    btn.setColour(juce::TextButton::textColourOnId, kIvory);
}
} // namespace

ChonkboxAudioProcessorEditor::ChonkboxAudioProcessorEditor(ChonkboxAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    auto& apvts = processor_.getAPVTS();

    // Top bar preset browser & A/B compare
    styleSmallButton(prevPresetButton_);
    styleSmallButton(nextPresetButton_);
    styleSmallButton(slotAButton_);
    styleSmallButton(slotBButton_);
    styleSmallButton(copySlotButton_);

    prevPresetButton_.onClick = [this] {
        processor_.getPresetManager().loadPrevInCategory(categoryBox_.getText());
        updatePresetLabel();
    };
    nextPresetButton_.onClick = [this] {
        processor_.getPresetManager().loadNextInCategory(categoryBox_.getText());
        updatePresetLabel();
    };
    slotAButton_.onClick = [this] {
        processor_.selectSlotA();
        slotAButton_.setColour(juce::TextButton::buttonColourId, kAmberDim);
        slotBButton_.setColour(juce::TextButton::buttonColourId, kPanelInner);
    };
    slotBButton_.onClick = [this] {
        processor_.selectSlotB();
        slotBButton_.setColour(juce::TextButton::buttonColourId, kAmberDim);
        slotAButton_.setColour(juce::TextButton::buttonColourId, kPanelInner);
    };
    copySlotButton_.onClick = [this] { processor_.copyActiveSlotToOther(); };

    slotAButton_.setColour(juce::TextButton::buttonColourId, processor_.isSlotBActive() ? kPanelInner : kAmberDim);
    slotBButton_.setColour(juce::TextButton::buttonColourId, processor_.isSlotBActive() ? kAmberDim : kPanelInner);

    presetNameLabel_.setJustificationType(juce::Justification::centred);
    presetNameLabel_.setColour(juce::Label::backgroundColourId, kLcdBg);
    presetNameLabel_.setColour(juce::Label::outlineColourId, kAmberDim);
    presetNameLabel_.setColour(juce::Label::textColourId, kAmber);
    presetNameLabel_.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));

    categoryBox_.addItemList(processor_.getPresetManager().getCategories(), 1);
    categoryBox_.setSelectedId(1, juce::dontSendNotification);
    categoryBox_.setColour(juce::ComboBox::backgroundColourId, kPanelInner);
    categoryBox_.setColour(juce::ComboBox::textColourId, kIvory);
    categoryBox_.setColour(juce::ComboBox::outlineColourId, kBorder);
    categoryBox_.setColour(juce::ComboBox::arrowColourId, kAmber);

    for (auto* c : std::initializer_list<juce::Component*>{
             &prevPresetButton_, &nextPresetButton_, &presetNameLabel_,
             &categoryBox_, &slotAButton_, &slotBButton_, &copySlotButton_ })
        addAndMakeVisible(*c);

    // Global controls
    styleRotary(inputGainSlider_);
    styleRotary(mixSlider_);
    styleRotary(outputGainSlider_);

    for (auto* lbl : { &inputLabel_, &mixLabel_, &outputLabel_ })
    {
        lbl->setJustificationType(juce::Justification::centred);
        lbl->setColour(juce::Label::textColourId, kIvory);
        lbl->setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        addAndMakeVisible(*lbl);
    }

    bypassButton_.setColour(juce::ToggleButton::textColourId, kIvory);
    bypassButton_.setColour(juce::ToggleButton::tickColourId, kAmber);
    bypassButton_.setColour(juce::ToggleButton::tickDisabledColourId, kMuted);

    addAndMakeVisible(inputGainSlider_);
    addAndMakeVisible(mixSlider_);
    addAndMakeVisible(outputGainSlider_);
    addAndMakeVisible(bypassButton_);

    inputAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kInputGainDb, inputGainSlider_);
    mixAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kMix, mixSlider_);
    outputAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kOutputGainDb, outputGainSlider_);
    bypassAttachment_ = std::make_unique<ButtonAttachment>(apvts, params::kBypass, bypassButton_);

    // 6 Macros
    addMacroKnob(params::kMacroTexture, "TEXTURE", 0);
    addMacroKnob(params::kMacroWarmth, "WARMTH", 1);
    addMacroKnob(params::kMacroCrunch, "CRUNCH", 2);
    addMacroKnob(params::kMacroWeight, "WEIGHT", 3);
    addMacroKnob(params::kMacroMovement, "MOVEMENT", 4);
    addMacroKnob(params::kMacroTone, "TONE", 5);

    // Routing selector
    routingLabel_.setJustificationType(juce::Justification::centredLeft);
    routingLabel_.setColour(juce::Label::textColourId, kMuted);
    routingLabel_.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    routingBox_.addItemList({
        "Classic Console", "Sampler First", "Warm Bus Glue",
        "Analog Punch", "Lo-Fi Tape Print", "Clean Color"
    }, 1);
    routingBox_.setColour(juce::ComboBox::backgroundColourId, kPanelInner);
    routingBox_.setColour(juce::ComboBox::textColourId, kAmber);
    routingBox_.setColour(juce::ComboBox::outlineColourId, kBorder);
    routingBox_.setColour(juce::ComboBox::arrowColourId, kAmber);
    routingAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, params::kRouting, routingBox_);
    addAndMakeVisible(routingLabel_);
    addAndMakeVisible(routingBox_);

    // Tabs
    const std::array<const char*, 6> tabNames{ "TAPE", "SAMPLER", "SATURATION", "TONE", "DYNAMICS", "MOVEMENT" };
    for (size_t i = 0; i < tabButtons_.size(); ++i)
    {
        auto& btn = tabButtons_[i];
        btn.setButtonText(tabNames[i]);
        btn.setColour(juce::TextButton::buttonColourId, kPanelInner);
        btn.setColour(juce::TextButton::buttonOnColourId, kAmberDim);
        btn.setColour(juce::TextButton::textColourOffId, kMuted);
        btn.setColour(juce::TextButton::textColourOnId, kIvory);
        btn.onClick = [this, i] { setActiveTab(static_cast<ModuleTab>(i)); };
        addAndMakeVisible(btn);
    }

    // Module 01 — TAPE
    addToggle(ModuleTab::Tape, params::kTapeEnabled, "ON");
    addChoice(ModuleTab::Tape, params::kTapePersonality, "PERSONALITY", { "Studio Tape", "Vintage Tape", "Saturated Tape" });
    addChoice(ModuleTab::Tape, params::kTapeSpeed, "SPEED", { "7.5 ips", "15 ips", "30 ips" });
    addKnob(ModuleTab::Tape, params::kTapeDrive, "DRIVE");
    addKnob(ModuleTab::Tape, params::kTapeBias, "BIAS");
    addKnob(ModuleTab::Tape, params::kTapeHarmonics, "HARMONICS");
    addKnob(ModuleTab::Tape, params::kTapeLowEmph, "LOW EMPH");
    addKnob(ModuleTab::Tape, params::kTapeHighEmph, "HIGH EMPH");
    addKnob(ModuleTab::Tape, params::kTapeComp, "COMP");
    addKnob(ModuleTab::Tape, params::kTapeMix, "TAPE MIX");

    // Module 02 — SAMPLER
    addToggle(ModuleTab::Sampler, params::kSamplerEnabled, "ON");
    addChoice(ModuleTab::Sampler, params::kSamplerModel, "MODEL", { "SP-1200", "MPC60", "S950" });
    addChoice(ModuleTab::Sampler, params::kSamplerQuantMode, "QUANTIZATION", { "Classic", "Mid-Rise", "Dithered", "Hard Clip" });
    addChoice(ModuleTab::Sampler, params::kSp1200OutMode, "SP-1200 OUT", { "Out 1-2 (SSM2044)", "Out 3-6 (Static)", "Out 7-8 (Raw)" });
    addKnob(ModuleTab::Sampler, params::kSamplerBitDepth, "BIT DEPTH");
    addKnob(ModuleTab::Sampler, params::kSamplerRateHz, "SAMPLE RATE");
    addKnob(ModuleTab::Sampler, params::kSamplerRecon, "RECON");
    addKnob(ModuleTab::Sampler, params::kSamplerAlias, "ALIAS");

    // Module 03 — SATURATION
    addToggle(ModuleTab::Saturation, params::kSatEnabled, "ON");
    addChoice(ModuleTab::Saturation, params::kSatModel, "TOPOLOGY", { "Tube", "Transformer", "Transistor", "Console" });
    addKnob(ModuleTab::Saturation, params::kSatDrive, "DRIVE");
    addKnob(ModuleTab::Saturation, params::kSatCharacter, "CHARACTER");
    addKnob(ModuleTab::Saturation, params::kSatEven, "EVEN");
    addKnob(ModuleTab::Saturation, params::kSatOdd, "ODD");
    addKnob(ModuleTab::Saturation, params::kSatMix, "SAT MIX");

    // Module 04 — TONE
    addToggle(ModuleTab::Tone, params::kToneEnabled, "ON");
    addChoice(ModuleTab::Tone, params::kTonePlacement, "PLACEMENT", { "Pre", "Post", "Split" });
    addKnob(ModuleTab::Tone, params::kToneLowDb, "LOW");
    addKnob(ModuleTab::Tone, params::kToneMidDb, "MID");
    addKnob(ModuleTab::Tone, params::kToneHighDb, "HIGH");
    addKnob(ModuleTab::Tone, params::kToneHpfHz, "HPF");
    addKnob(ModuleTab::Tone, params::kToneLpfHz, "LPF");
    addKnob(ModuleTab::Tone, params::kToneLowEmph, "LOW EMPH");
    addKnob(ModuleTab::Tone, params::kToneHfSoften, "HF SOFT");

    // Module 05 — DYNAMICS
    addToggle(ModuleTab::Dynamics, params::kDynEnabled, "ON");
    addKnob(ModuleTab::Dynamics, params::kDynComp, "COMP");
    addKnob(ModuleTab::Dynamics, params::kDynAttackMs, "ATTACK");
    addKnob(ModuleTab::Dynamics, params::kDynReleaseMs, "RELEASE");
    addKnob(ModuleTab::Dynamics, params::kDynDensity, "DENSITY");
    addKnob(ModuleTab::Dynamics, params::kDynMix, "DYN MIX");

    // Module 06 — MOVEMENT
    addToggle(ModuleTab::Movement, params::kMovEnabled, "ON");
    addKnob(ModuleTab::Movement, params::kMovWow, "WOW");
    addKnob(ModuleTab::Movement, params::kMovFlutter, "FLUTTER");
    addKnob(ModuleTab::Movement, params::kMovDrift, "DRIFT");
    addKnob(ModuleTab::Movement, params::kMovNoise, "NOISE");
    addKnob(ModuleTab::Movement, params::kMovClockInstab, "CLOCK JITTER");
    addKnob(ModuleTab::Movement, params::kMovWidth, "WIDTH");
    addKnob(ModuleTab::Movement, params::kMovSeed, "SEED");

    updatePresetLabel();
    setSize(860, 560);
    setActiveTab(ModuleTab::Tape);
    startTimerHz(25);
}

ChonkboxAudioProcessorEditor::~ChonkboxAudioProcessorEditor()
{
    stopTimer();
}

void ChonkboxAudioProcessorEditor::addMacroKnob(const char* paramId, const juce::String& title, size_t idx)
{
    auto& slider = macroSliders_[idx];
    auto& label = macroLabels_[idx];
    styleRotary(slider);
    label.setText(title, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, idx == 0 ? kAmber : kIvory);
    label.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    macroAttachments_[idx] = std::make_unique<SliderAttachment>(processor_.getAPVTS(), paramId, slider);
    addAndMakeVisible(label);
    addAndMakeVisible(slider);
}

void ChonkboxAudioProcessorEditor::addKnob(ModuleTab tab, const char* paramId, const juce::String& title)
{
    ControlSlot slot;
    slot.tab = tab;
    slot.label = std::make_unique<juce::Label>(juce::String(), title);
    slot.label->setJustificationType(juce::Justification::centred);
    slot.label->setColour(juce::Label::textColourId, kIvory);
    slot.label->setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    slot.slider = std::make_unique<juce::Slider>();
    styleRotary(*slot.slider);
    slot.sliderAtt = std::make_unique<SliderAttachment>(processor_.getAPVTS(), paramId, *slot.slider);
    addAndMakeVisible(*slot.label);
    addAndMakeVisible(*slot.slider);
    controls_.push_back(std::move(slot));
}

void ChonkboxAudioProcessorEditor::addChoice(ModuleTab tab, const char* paramId, const juce::String& title, const juce::StringArray& items)
{
    ControlSlot slot;
    slot.tab = tab;
    slot.label = std::make_unique<juce::Label>(juce::String(), title);
    slot.label->setJustificationType(juce::Justification::centredLeft);
    slot.label->setColour(juce::Label::textColourId, kMuted);
    slot.label->setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    slot.combo = std::make_unique<juce::ComboBox>();
    slot.combo->addItemList(items, 1);
    slot.combo->setColour(juce::ComboBox::backgroundColourId, kPanelInner);
    slot.combo->setColour(juce::ComboBox::textColourId, kAmber);
    slot.combo->setColour(juce::ComboBox::outlineColourId, kBorder);
    slot.combo->setColour(juce::ComboBox::arrowColourId, kAmber);
    slot.comboAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor_.getAPVTS(), paramId, *slot.combo);
    addAndMakeVisible(*slot.label);
    addAndMakeVisible(*slot.combo);
    controls_.push_back(std::move(slot));
}

void ChonkboxAudioProcessorEditor::addToggle(ModuleTab tab, const char* paramId, const juce::String& title)
{
    ControlSlot slot;
    slot.tab = tab;
    slot.toggle = std::make_unique<juce::ToggleButton>(title);
    slot.toggle->setColour(juce::ToggleButton::textColourId, kAmber);
    slot.toggle->setColour(juce::ToggleButton::tickColourId, kAmber);
    slot.toggle->setColour(juce::ToggleButton::tickDisabledColourId, kMuted);
    slot.buttonAtt = std::make_unique<ButtonAttachment>(processor_.getAPVTS(), paramId, *slot.toggle);
    addAndMakeVisible(*slot.toggle);
    controls_.push_back(std::move(slot));
}

void ChonkboxAudioProcessorEditor::updatePresetLabel()
{
    presetNameLabel_.setText(processor_.getPresetManager().getCurrentName(), juce::dontSendNotification);
}

void ChonkboxAudioProcessorEditor::setActiveTab(ModuleTab tab)
{
    activeTab_ = tab;
    for (size_t i = 0; i < tabButtons_.size(); ++i)
    {
        const bool isCurrent = (static_cast<int>(i) == static_cast<int>(tab));
        tabButtons_[i].setColour(juce::TextButton::buttonColourId, isCurrent ? kAmberDim : kPanelInner);
        tabButtons_[i].setColour(juce::TextButton::textColourOffId, isCurrent ? kIvory : kMuted);
    }
    layoutActiveTab();
    timerCallback();
    repaint();
}

void ChonkboxAudioProcessorEditor::layoutActiveTab()
{
    for (auto& slot : controls_)
    {
        const bool vis = (slot.tab == activeTab_);
        if (slot.label) slot.label->setVisible(vis);
        if (slot.slider) slot.slider->setVisible(vis);
        if (slot.combo) slot.combo->setVisible(vis);
        if (slot.toggle) slot.toggle->setVisible(vis);
    }

    const int bayLeft = 40;
    const int bayRight = getWidth() - 40;
    const int topRowY = 266;
    int choiceX = 122;
    int knobCount = 0;

    for (auto& slot : controls_)
    {
        if (slot.tab != activeTab_) continue;
        if (slot.toggle) slot.toggle->setBounds(bayLeft, topRowY + 12, 62, 26);
        else if (slot.combo)
        {
            slot.label->setBounds(choiceX, topRowY - 2, 152, 14);
            slot.combo->setBounds(choiceX, topRowY + 14, 152, 26);
            choiceX += 168;
        }
        else if (slot.slider) ++knobCount;
    }

    if (knobCount > 0)
    {
        const int maxPerRow = (knobCount <= 5) ? knobCount : 4;
        const int knobW = 104;
        const int knobH = 82;
        const int labelH = 14;
        const int gapX = 32;
        const int rowGap = 8;
        const int totalRows = (knobCount + maxPerRow - 1) / maxPerRow;
        const int gridStartY = (totalRows == 1) ? 350 : 318;

        int idx = 0;
        for (auto& slot : controls_)
        {
            if (slot.tab != activeTab_ || !slot.slider) continue;
            const int row = idx / maxPerRow;
            const int col = idx % maxPerRow;
            const int itemsInRow = std::min(maxPerRow, knobCount - row * maxPerRow);
            const int rowW = itemsInRow * knobW + (itemsInRow - 1) * gapX;
            const int startX = bayLeft + ((bayRight - bayLeft) - rowW) / 2;

            const int x = startX + col * (knobW + gapX);
            const int y = gridStartY + row * (labelH + knobH + rowGap);
            slot.label->setBounds(x, y, knobW, labelH);
            slot.slider->setBounds(x, y + labelH, knobW, knobH);
            ++idx;
        }
    }
}

void ChonkboxAudioProcessorEditor::timerCallback()
{
    const auto meters = processor_.getMeters();
    currentGrDb_ = meters.grDb;
    currentVuL_ = meters.vuL;
    currentVuR_ = meters.vuR;

    const auto& apvts = processor_.getAPVTS();
    juce::String title, sub;
    switch (activeTab_)
    {
        case ModuleTab::Tape:
        {
            const char* pNames[] = { "STUDIO TAPE", "VINTAGE TAPE", "SATURATED TAPE" };
            const char* sNames[] = { "7.5 ips", "15 ips", "30 ips" };
            const int pIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTapePersonality)->load())));
            const int sIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTapeSpeed)->load())));
            title = pNames[pIdx];
            sub = juce::String("Hysteresis 2x OS | ") + sNames[sIdx];
            break;
        }
        case ModuleTab::Sampler:
        {
            const char* mNames[] = { "SP-1200", "MPC60", "S950" };
            const int mIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSamplerModel)->load())));
            const float bits = apvts.getRawParameterValue(params::kSamplerBitDepth)->load();
            const float rateKhz = apvts.getRawParameterValue(params::kSamplerRateHz)->load() / 1000.0f;
            title = mNames[mIdx];
            sub = juce::String(bits, 1) + " bit | " + juce::String(rateKhz, 2) + " kHz";
            break;
        }
        case ModuleTab::Saturation:
        {
            const char* names[] = { "TUBE", "TRANSFORMER", "TRANSISTOR", "CONSOLE" };
            const int mIdx = juce::jlimit(0, 3, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSatModel)->load())));
            title = names[mIdx];
            sub = "2x OS saturation";
            break;
        }
        case ModuleTab::Tone:
        {
            const char* names[] = { "PRE", "POST", "SPLIT" };
            const int pIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTonePlacement)->load())));
            title = juce::String("TONE [") + names[pIdx] + "]";
            sub = "Vintage EQ & filters";
            break;
        }
        case ModuleTab::Dynamics:
            title = "DYNAMICS";
            sub = "GR -" + juce::String(currentGrDb_, 1) + " dB";
            break;
        case ModuleTab::Movement:
            title = "MOVEMENT";
            sub = "Seed " + juce::String(static_cast<int>(std::lround(apvts.getRawParameterValue(params::kMovSeed)->load())));
            break;
    }

    lcdTitle_ = title;
    lcdSub_ = sub;
    repaint();
}

void ChonkboxAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kPanelBg);

    const auto outerPanel = getLocalBounds().reduced(12).toFloat();
    g.setColour(kPanelInner);
    g.fillRoundedRectangle(outerPanel, 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(outerPanel, 6.0f, 1.0f);

    // Brand header — ALWAYS uppercase, NO tagline.
    g.setColour(kIvory);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("CHONKBOX", 26, 18, 160, 28, juce::Justification::centredLeft, false);

    g.setColour(kAmber);
    g.fillRect(26, 52, getWidth() - 52, 2);

    // Simple dual stereo VU bar indicators next to OUTPUT
    const float vuX = static_cast<float>(getWidth() - 102);
    const float vuY = 76.0f;
    const float barW = 72.0f;
    const auto drawBar = [&](float y, float level, const char* label) {
        g.setColour(kMuted);
        g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
        g.drawText(label, static_cast<int>(vuX - 14), static_cast<int>(y - 1), 12, 12, juce::Justification::centred, false);
        g.setColour(kLcdBg);
        g.fillRoundedRectangle(vuX, y, barW, 10.0f, 2.0f);
        const float fill = juce::jlimit(0.0f, 1.0f, level * 1.4f);
        g.setColour(fill > 0.85f ? juce::Colours::orangered : kAmber);
        g.fillRoundedRectangle(vuX, y, barW * fill, 10.0f, 2.0f);
    };
    drawBar(vuY, currentVuL_, "L");
    drawBar(vuY + 18.0f, currentVuR_, "R");
    drawBar(vuY + 36.0f, juce::jlimit(0.0f, 1.0f, currentGrDb_ / 18.0f), "G");

    // Module bay
    const auto bay = juce::Rectangle<float>(26.0f, 250.0f, static_cast<float>(getWidth() - 52), 266.0f);
    g.setColour(kBayBg);
    g.fillRoundedRectangle(bay, 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(bay, 6.0f, 1.0f);

    // Active module LCD pill above bay
    const auto lcd = juce::Rectangle<float>(470.0f, 212.0f, static_cast<float>(getWidth() - 496), 30.0f);
    g.setColour(kLcdBg);
    g.fillRoundedRectangle(lcd, 4.0f);
    g.setColour(kAmberDim);
    g.drawRoundedRectangle(lcd, 4.0f, 1.0f);
    g.setColour(kAmber);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText(lcdTitle_ + "  •  " + lcdSub_, lcd.toNearestInt().reduced(8, 0), juce::Justification::centredRight, false);
}

void ChonkboxAudioProcessorEditor::resized()
{
    // Top bar: Preset browser, A/B, Bypass
    prevPresetButton_.setBounds(190, 20, 26, 24);
    presetNameLabel_.setBounds(220, 20, 210, 24);
    nextPresetButton_.setBounds(434, 20, 26, 24);
    categoryBox_.setBounds(468, 20, 112, 24);
    slotAButton_.setBounds(590, 20, 28, 24);
    slotBButton_.setBounds(620, 20, 28, 24);
    copySlotButton_.setBounds(650, 20, 42, 24);
    bypassButton_.setBounds(getWidth() - 108, 19, 82, 26);

    // Macro strip (left) + Global strip (right)
    const int stripY = 64;
    const int mW = 78;
    const int mH = 74;
    const int labelH = 14;
    for (size_t i = 0; i < macroSliders_.size(); ++i)
    {
        const int x = 26 + static_cast<int>(i) * (mW + 2);
        macroLabels_[i].setBounds(x, stripY, mW, labelH);
        macroSliders_[i].setBounds(x, stripY + labelH, mW, mH);
    }

    const int gStart = 516;
    const int gW = 74;
    inputLabel_.setBounds(gStart, stripY, gW, labelH);
    inputGainSlider_.setBounds(gStart, stripY + labelH, gW, mH);
    mixLabel_.setBounds(gStart + gW + 2, stripY, gW, labelH);
    mixSlider_.setBounds(gStart + gW + 2, stripY + labelH, gW, mH);
    outputLabel_.setBounds(gStart + 2 * (gW + 2), stripY, gW, labelH);
    outputGainSlider_.setBounds(gStart + 2 * (gW + 2), stripY + labelH, gW, mH);

    // Tabs row
    const int tabY = 214;
    const int tabH = 26;
    const int tabW = 70;
    const int tabGap = 3;
    for (size_t i = 0; i < tabButtons_.size(); ++i)
        tabButtons_[i].setBounds(26 + static_cast<int>(i) * (tabW + tabGap), tabY, tabW, tabH);

    // Bottom routing bar
    routingLabel_.setBounds(28, 526, 70, 20);
    routingBox_.setBounds(96, 524, 190, 24);

    layoutActiveTab();
}
} // namespace chonkbox
