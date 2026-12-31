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
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 17);
    slider.setColour(juce::Slider::rotarySliderFillColourId, kAmber);
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, kBorder);
    slider.setColour(juce::Slider::thumbColourId, kIvory);
    slider.setColour(juce::Slider::textBoxTextColourId, kIvory);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}
} // namespace

ChonkboxAudioProcessorEditor::ChonkboxAudioProcessorEditor(ChonkboxAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    styleRotary(inputGainSlider_);
    styleRotary(mixSlider_);
    styleRotary(outputGainSlider_);

    for (auto* lbl : { &inputLabel_, &mixLabel_, &outputLabel_ })
    {
        lbl->setJustificationType(juce::Justification::centred);
        lbl->setColour(juce::Label::textColourId, kIvory);
        lbl->setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        addAndMakeVisible(*lbl);
    }

    bypassButton_.setColour(juce::ToggleButton::textColourId, kIvory);
    bypassButton_.setColour(juce::ToggleButton::tickColourId, kAmber);
    bypassButton_.setColour(juce::ToggleButton::tickDisabledColourId, kMuted);

    addAndMakeVisible(inputGainSlider_);
    addAndMakeVisible(mixSlider_);
    addAndMakeVisible(outputGainSlider_);
    addAndMakeVisible(bypassButton_);

    auto& apvts = processor_.getAPVTS();
    inputAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kInputGainDb, inputGainSlider_);
    mixAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kMix, mixSlider_);
    outputAttachment_ = std::make_unique<SliderAttachment>(apvts, params::kOutputGainDb, outputGainSlider_);
    bypassAttachment_ = std::make_unique<ButtonAttachment>(apvts, params::kBypass, bypassButton_);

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

    setSize(760, 480);
    setActiveTab(ModuleTab::Tape);
    startTimerHz(20);
}

ChonkboxAudioProcessorEditor::~ChonkboxAudioProcessorEditor()
{
    stopTimer();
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

void ChonkboxAudioProcessorEditor::setActiveTab(ModuleTab tab)
{
    activeTab_ = tab;
    for (size_t i = 0; i < tabButtons_.size(); ++i)
    {
        const bool isCurrent = (static_cast<int>(i) == static_cast<int>(tab));
        tabButtons_[i].setToggleState(isCurrent, juce::dontSendNotification);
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
    const int topRowY = 238;
    int choiceX = 120;
    int knobCount = 0;

    // Position toggle & choices across top bar of module bay
    for (auto& slot : controls_)
    {
        if (slot.tab != activeTab_) continue;
        if (slot.toggle)
        {
            slot.toggle->setBounds(bayLeft, topRowY + 12, 62, 26);
        }
        else if (slot.combo)
        {
            slot.label->setBounds(choiceX, topRowY - 2, 148, 14);
            slot.combo->setBounds(choiceX, topRowY + 14, 148, 26);
            choiceX += 164;
        }
        else if (slot.slider)
        {
            ++knobCount;
        }
    }

    // Position knobs evenly in a clean centered grid (max 4 per row)
    if (knobCount > 0)
    {
        const int maxPerRow = (knobCount <= 5) ? knobCount : 4;
        const int knobW = 104;
        const int knobH = 86;
        const int labelH = 15;
        const int gapX = 28;
        const int rowGap = 10;
        const int totalRows = (knobCount + maxPerRow - 1) / maxPerRow;
        const int gridStartY = (totalRows == 1) ? 316 : 290;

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
    const auto& apvts = processor_.getAPVTS();
    const float gr = processor_.getGainReductionDb();
    bool needsRepaint = (std::abs(gr - currentGrDb_) > 0.05f);
    currentGrDb_ = gr;

    juce::String title, sub;
    switch (activeTab_)
    {
        case ModuleTab::Tape:
        {
            const int pIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTapePersonality)->load()));
            const int sIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTapeSpeed)->load()));
            const char* pNames[] = { "STUDIO TAPE", "VINTAGE TAPE", "SATURATED TAPE" };
            const char* sNames[] = { "7.5 ips", "15 ips", "30 ips" };
            title = pNames[juce::jlimit(0, 2, pIdx)];
            sub = juce::String("Hysteresis 2x OS  |  ") + sNames[juce::jlimit(0, 2, sIdx)];
            break;
        }
        case ModuleTab::Sampler:
        {
            const int mIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSamplerModel)->load()));
            const float bits = apvts.getRawParameterValue(params::kSamplerBitDepth)->load();
            const float rateKhz = apvts.getRawParameterValue(params::kSamplerRateHz)->load() / 1000.0f;
            const char* mNames[] = { "SP-1200", "MPC60", "S950" };
            const char* aNames[] = { "linear PCM", "companded", "Butterworth-6" };
            title = mNames[juce::jlimit(0, 2, mIdx)];
            sub = juce::String(bits, 1) + " bit " + aNames[juce::jlimit(0, 2, mIdx)] + " | " + juce::String(rateKhz, 2) + " kHz";
            break;
        }
        case ModuleTab::Saturation:
        {
            const int mIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSatModel)->load()));
            const char* names[] = { "TUBE", "TRANSFORMER", "TRANSISTOR", "CONSOLE" };
            title = names[juce::jlimit(0, 3, mIdx)];
            sub = "2x OS harmonic coloration";
            break;
        }
        case ModuleTab::Tone:
        {
            const int pIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTonePlacement)->load()));
            const char* names[] = { "PRE", "POST", "SPLIT" };
            title = juce::String("TONE  [") + names[juce::jlimit(0, 2, pIdx)] + "]";
            sub = "Vintage EQ & TPT filters";
            break;
        }
        case ModuleTab::Dynamics:
            title = "DYNAMICS";
            sub = "GR: -" + juce::String(currentGrDb_, 1) + " dB";
            break;
        case ModuleTab::Movement:
        {
            const int seed = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kMovSeed)->load()));
            title = "MOVEMENT";
            sub = "Seed: " + juce::String(seed) + "  |  cubic wow/flutter";
            break;
        }
    }

    if (title != lcdTitle_ || sub != lcdSub_)
    {
        lcdTitle_ = title;
        lcdSub_ = sub;
        needsRepaint = true;
    }

    if (needsRepaint)
        repaint(28, 178, getWidth() - 56, 56);
}

void ChonkboxAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kPanelBg);

    const auto outerPanel = getLocalBounds().reduced(12).toFloat();
    g.setColour(kPanelInner);
    g.fillRoundedRectangle(outerPanel, 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(outerPanel, 6.0f, 1.0f);

    // Brand header — always uppercase, NO tagline.
    g.setColour(kIvory);
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawText("CHONKBOX", 28, 20, 260, 30, juce::Justification::centredLeft, false);

    g.setColour(kAmber);
    g.fillRect(28, 56, getWidth() - 56, 2);

    // Live amber GR readout in top bar
    g.setColour(kLcdBg);
    g.fillRoundedRectangle(static_cast<float>(getWidth() - 238), 22.0f, 108.0f, 26.0f, 4.0f);
    g.setColour(kAmberDim);
    g.drawRoundedRectangle(static_cast<float>(getWidth() - 238), 22.0f, 108.0f, 26.0f, 4.0f, 1.0f);
    g.setColour(kAmber);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("GR  -" + juce::String(currentGrDb_, 1) + " dB", getWidth() - 234, 22, 100, 26, juce::Justification::centred, false);

    // Main active module bay
    const auto bay = juce::Rectangle<float>(28.0f, 222.0f, static_cast<float>(getWidth() - 56), 232.0f);
    g.setColour(kBayBg);
    g.fillRoundedRectangle(bay, 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(bay, 6.0f, 1.0f);

    // Module status LCD strip above bay
    const auto lcd = juce::Rectangle<float>(440.0f, 184.0f, static_cast<float>(getWidth() - 468), 32.0f);
    g.setColour(kLcdBg);
    g.fillRoundedRectangle(lcd, 4.0f);
    g.setColour(kAmberDim);
    g.drawRoundedRectangle(lcd, 4.0f, 1.0f);
    g.setColour(kAmber);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText(lcdTitle_ + "   •   " + lcdSub_, lcd.toNearestInt().reduced(8, 0), juce::Justification::centredRight, false);
}

void ChonkboxAudioProcessorEditor::resized()
{
    bypassButton_.setBounds(getWidth() - 118, 22, 90, 26);

    // Global gain/mix strip
    const int stripY = 66;
    const int knobW = 104;
    const int knobH = 82;
    const int labelH = 15;
    const int stripSpacing = 84;
    const int stripStartX = (getWidth() - (3 * knobW + 2 * stripSpacing)) / 2;

    inputLabel_.setBounds(stripStartX, stripY, knobW, labelH);
    inputGainSlider_.setBounds(stripStartX, stripY + labelH, knobW, knobH);

    mixLabel_.setBounds(stripStartX + knobW + stripSpacing, stripY, knobW, labelH);
    mixSlider_.setBounds(stripStartX + knobW + stripSpacing, stripY + labelH, knobW, knobH);

    outputLabel_.setBounds(stripStartX + 2 * (knobW + stripSpacing), stripY, knobW, labelH);
    outputGainSlider_.setBounds(stripStartX + 2 * (knobW + stripSpacing), stripY + labelH, knobW, knobH);

    // Tab bar row
    const int tabY = 186;
    const int tabH = 28;
    const int tabW = 66;
    const int tabGap = 3;
    for (size_t i = 0; i < tabButtons_.size(); ++i)
        tabButtons_[i].setBounds(28 + static_cast<int>(i) * (tabW + tabGap), tabY, tabW, tabH);

    layoutActiveTab();
}
} // namespace chonkbox
