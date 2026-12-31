#include "ui/PluginEditor.h"
#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

#include <cmath>

namespace chonkbox
{
namespace
{
constexpr int kBaseWidth = 1080;
constexpr int kBaseHeight = 626;

void configureKnobBehavior(juce::Slider& s, bool showText)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    if (showText)
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 13);
    else
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
}
} // namespace

ChonkboxAudioProcessorEditor::ChonkboxAudioProcessorEditor(ChonkboxAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    setLookAndFeel(&lookAndFeel_);
    steelTexture_ = ui::makeGrittySteelTexture(512, 256);

    auto& apvts = processor_.getAPVTS();

    // Top bar preset browser & utility buttons
    for (auto* b : { &prevPresetBtn_, &nextPresetBtn_, &savePresetBtn_, &dupPresetBtn_,
                     &resetBtn_, &slotABtn_, &slotBBtn_, &copySlotBtn_, &scaleBtn_, &helpBtn_ })
    {
        b->setColour(juce::TextButton::buttonColourId, ui::Palette::kPanelRecessed);
        b->setColour(juce::TextButton::textColourOffId, ui::Palette::kIvory);
        addAndMakeVisible(*b);
    }

    presetDisplayBtn_.setColour(juce::TextButton::buttonColourId, ui::Palette::kLcdBg);
    presetDisplayBtn_.setColour(juce::TextButton::textColourOffId, ui::Palette::kPhosphorBright);
    presetDisplayBtn_.onClick = [this] {
        togglePresetBrowser(!presetOverlay_->isVisible());
    };
    addAndMakeVisible(presetDisplayBtn_);

    prevPresetBtn_.onClick = [this] {
        processor_.getPresetManager().loadPrev();
        updatePresetLabel();
    };
    nextPresetBtn_.onClick = [this] {
        processor_.getPresetManager().loadNext();
        updatePresetLabel();
    };
    savePresetBtn_.onClick = [this] {
        auto* window = new juce::AlertWindow("Save Preset", "Enter preset name:", juce::MessageBoxIconType::NoIcon);
        window->addTextEditor("name", processor_.getPresetManager().getCurrentName() + " Custom", "Name:");
        window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        window->enterModalState(true, juce::ModalCallbackFunction::create([this, window](int res) {
            if (res == 1)
            {
                processor_.getPresetManager().saveUserPreset(window->getTextEditorContents("name"), "User");
                updatePresetLabel();
                if (presetOverlay_) presetOverlay_->refreshList();
            }
        }), true);
    };
    dupPresetBtn_.onClick = [this] {
        processor_.getPresetManager().saveUserPreset(
            processor_.getPresetManager().getCurrentName() + " Copy", "User");
        updatePresetLabel();
        if (presetOverlay_) presetOverlay_->refreshList();
    };
    resetBtn_.onClick = [this] {
        processor_.getPresetManager().resetToInit();
        updatePresetLabel();
    };

    slotABtn_.onClick = [this] {
        processor_.selectSlotA();
        slotABtn_.setToggleState(true, juce::dontSendNotification);
        slotBBtn_.setToggleState(false, juce::dontSendNotification);
    };
    slotBBtn_.onClick = [this] {
        processor_.selectSlotB();
        slotABtn_.setToggleState(false, juce::dontSendNotification);
        slotBBtn_.setToggleState(true, juce::dontSendNotification);
    };
    copySlotBtn_.onClick = [this] { processor_.copyActiveSlotToOther(); };
    slotABtn_.setToggleState(!processor_.isSlotBActive(), juce::dontSendNotification);
    slotBBtn_.setToggleState(processor_.isSlotBActive(), juce::dontSendNotification);

    bypassAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kBypass, bypassBtn_);
    addAndMakeVisible(bypassBtn_);

    // Upper independent always-active post-chain global strip
    const std::array<const char*, 7> topIds{
        params::kMacroTexture, params::kMacroWarmth, params::kMacroCrunch,
        params::kMacroFxAmount, params::kMacroWeight, params::kMacroTone, params::kMix
    };
    const std::array<const char*, 7> topNames{
        "TEXTURE", "WARMTH", "CRUNCH", "FX", "WEIGHT", "TONE", "MIX"
    };
    for (size_t i = 0; i < 7; ++i)
    {
        topSliders_[i] = std::make_unique<juce::Slider>();
        configureKnobBehavior(*topSliders_[i], false);
        topSliders_[i]->setPopupDisplayEnabled(true, true, this);
        topSliders_[i]->setDoubleClickReturnValue(true, (i == 0 || i == 5) ? 0.5 : (i == 6 ? 1.0 : 0.0));
        topLabels_[i] = std::make_unique<juce::Label>(juce::String(), topNames[i]);
        topLabels_[i]->setJustificationType(juce::Justification::centred);
        topLabels_[i]->setColour(juce::Label::textColourId, i == 0 ? ui::Palette::kPhosphorBright : ui::Palette::kIvory);
        topLabels_[i]->setFont(ui::makeRetroFont(i == 0 ? 10.5f : 9.2f, true));
        topAtts_[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, topIds[i], *topSliders_[i]);
        addAndMakeVisible(*topSliders_[i]);
        if (i != 3)
            addAndMakeVisible(*topLabels_[i]);
    }
    fxModeCombo_ = makeCombo(params::kMacroFxMode, { "GHOST", "RING", "WARP", "SUB" });

    // Dual analog VU meters + I/O + peak LED bar
    addAndMakeVisible(vuL_);
    addAndMakeVisible(vuR_);
    addAndMakeVisible(ledMeter_);

    configureKnobBehavior(inputTrimSlider_, true);
    configureKnobBehavior(outputGainSlider_, true);
    inputTrimSlider_.setPopupDisplayEnabled(true, true, this);
    outputGainSlider_.setPopupDisplayEnabled(true, true, this);
    inputTrimSlider_.setDoubleClickReturnValue(true, 0.0);
    outputGainSlider_.setDoubleClickReturnValue(true, 0.0);
    inputTrimLabel_.setJustificationType(juce::Justification::centred);
    inputTrimLabel_.setColour(juce::Label::textColourId, ui::Palette::kIvoryMuted);
    inputTrimLabel_.setFont(ui::makeRetroFont(8.5f, true));
    outputGainLabel_.setJustificationType(juce::Justification::centred);
    outputGainLabel_.setColour(juce::Label::textColourId, ui::Palette::kIvory);
    outputGainLabel_.setFont(ui::makeRetroFont(8.5f, true));
    inputAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, params::kInputGainDb, inputTrimSlider_);
    outputAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, params::kOutputGainDb, outputGainSlider_);
    addAndMakeVisible(inputTrimSlider_);
    addAndMakeVisible(outputGainSlider_);
    addAndMakeVisible(inputTrimLabel_);
    addAndMakeVisible(outputGainLabel_);

    // Module power LEDs
    moduleLeds_[0] = makePowerLed(params::kTapeEnabled);
    moduleLeds_[1] = makePowerLed(params::kSamplerEnabled);
    moduleLeds_[2] = makePowerLed(params::kSatEnabled);
    moduleLeds_[3] = makePowerLed(params::kToneEnabled);
    moduleLeds_[4] = makePowerLed(params::kDynEnabled);
    moduleLeds_[5] = makePowerLed(params::kMovEnabled);

    // Module micro-displays
    addAndMakeVisible(tapeReelDisplay_);
    addAndMakeVisible(samplerLcdDisplay_);
    addAndMakeVisible(tubeGlowDisplay_);
    addAndMakeVisible(eqCurveDisplay_);
    addAndMakeVisible(grMeter_);
    addAndMakeVisible(movementWaveDisplay_);

    // Direct manipulation: drag LOW / MID / HIGH nodes right on the TONE CRT!
    eqCurveDisplay_.onBandDragged = [this](int bandIdx, float newDb) {
        const char* id = (bandIdx == 0) ? params::kToneLowDb
                       : (bandIdx == 1) ? params::kToneMidDb
                                        : params::kToneHighDb;
        if (auto* p = processor_.getAPVTS().getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(newDb));
    };

    // Module combo boxes
    tapePersCombo_ = makeCombo(params::kTapePersonality, { "Studio Tape", "Vintage Tape", "Saturated Tape" });
    tapeSpeedCombo_ = makeCombo(params::kTapeSpeed, { "7.5 ips", "15 ips", "30 ips" });
    samplerModelCombo_ = makeCombo(params::kSamplerModel, { "SP-1200", "MPC60", "S950" });
    samplerQuantCombo_ = makeCombo(params::kSamplerQuantMode, { "Classic", "Mid-Rise", "Dithered", "Hard Clip" });
    spOutCombo_ = makeCombo(params::kSp1200OutMode, { "Out 1-2", "Out 3-6", "Out 7-8" });
    satModelCombo_ = makeCombo(params::kSatModel, { "Tube", "Transformer", "Transistor", "Console" });
    tonePlaceCombo_ = makeCombo(params::kTonePlacement, { "Pre", "Post", "Split" });
    routingCombo_ = makeCombo(params::kRouting, {
        "Classic Console", "Sampler First", "Warm Bus Glue",
        "Analog Punch", "Lo-Fi Tape Print", "Clean Color"
    });

    // Interactive click-to-toggle routing flowchart
    routingFlow_.onModuleClicked = [this](int modIdx) {
        static const char* kIds[6] = {
            params::kTapeEnabled, params::kSamplerEnabled, params::kSatEnabled,
            params::kToneEnabled, params::kDynEnabled, params::kMovEnabled
        };
        if (modIdx >= 0 && modIdx < 6)
        {
            if (auto* p = processor_.getAPVTS().getParameter(kIds[modIdx]))
                p->setValueNotifyingHost(p->getValue() >= 0.5f ? 0.0f : 1.0f);
        }
    };
    addAndMakeVisible(routingFlow_);

    // Module knobs
    // TAPE [0..6]
    makeKnob(params::kTapeBias, "BIAS");
    makeKnob(params::kTapeDrive, "DRIVE");
    makeKnob(params::kTapeLowEmph, "LOW");
    makeKnob(params::kTapeHighEmph, "HIGH");
    makeKnob(params::kTapeHarmonics, "HARM");
    makeKnob(params::kTapeComp, "COMP");
    makeKnob(params::kTapeMix, "MIX");

    // SAMPLER [7..10]
    makeKnob(params::kSamplerBitDepth, "BITS", true);
    makeKnob(params::kSamplerRateHz, "RATE", true);
    makeKnob(params::kSamplerRecon, "RECON");
    makeKnob(params::kSamplerAlias, "ALIAS");

    // SATURATION [11..15]
    makeKnob(params::kSatDrive, "DRIVE");
    makeKnob(params::kSatCharacter, "CHAR");
    makeKnob(params::kSatEven, "EVEN");
    makeKnob(params::kSatOdd, "ODD");
    makeKnob(params::kSatMix, "MIX");

    // TONE [16..22]
    makeKnob(params::kToneLowDb, "LOW");
    makeKnob(params::kToneMidDb, "MID");
    makeKnob(params::kToneHighDb, "HIGH");
    makeKnob(params::kToneHpfHz, "HPF", true);
    makeKnob(params::kToneLpfHz, "LPF", true);
    makeKnob(params::kToneLowEmph, "LO EMPH");
    makeKnob(params::kToneHfSoften, "HF SOFT");

    // DYNAMICS [23..27]
    makeKnob(params::kDynComp, "COMP");
    makeKnob(params::kDynAttackMs, "ATTACK", true);
    makeKnob(params::kDynReleaseMs, "RELEASE", true);
    makeKnob(params::kDynDensity, "DENSITY");
    makeKnob(params::kDynMix, "MIX");

    // MOVEMENT [28..34]
    makeKnob(params::kMovWow, "WOW");
    makeKnob(params::kMovFlutter, "FLUTTER");
    makeKnob(params::kMovDrift, "DRIFT");
    makeKnob(params::kMovNoise, "NOISE");
    makeKnob(params::kMovClockInstab, "JITTER");
    makeKnob(params::kMovWidth, "WIDTH");
    makeKnob(params::kMovSeed, "SEED", true);

    // Bottom utility buttons
    scaleBtn_.onClick = [this] {
        scaleMode_ = (scaleMode_ + 1) % 3;
        const float factor = (scaleMode_ == 0) ? 0.85f : (scaleMode_ == 2 ? 1.15f : 1.0f);
        scaleBtn_.setButtonText(scaleMode_ == 0 ? "85%" : (scaleMode_ == 2 ? "115%" : "100%"));
        setScaleFactor(factor);
    };
    helpBtn_.onClick = [] {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::InfoIcon,
            "CRATEWARMER — Quick Tips",
            "• Click the preset display to browse categories & search.\n"
            "• Upper strip controls are ALWAYS ACTIVE post-chain FX (even if all 6 modules are OFF).\n"
            "• FX selector (GHOST/RING/WARP/SUB) is zero-latency & grid-locked for sample chopping.\n"
            "• Click blocks in the bottom ROUTING bar to toggle modules ON/OFF.\n"
            "• Drag nodes directly on the TONE CRT graph to sculpt LOW/MID/HIGH.\n"
            "• Double-click any knob to reset it; Shift-drag for fine tuning.");
    };

    // Preset Browser Overlay (hidden initially)
    presetOverlay_ = std::make_unique<ui::PresetBrowserOverlay>(processor_.getPresetManager());
    presetOverlay_->onPresetLoaded = [this] {
        updatePresetLabel();
    };
    presetOverlay_->onCloseRequested = [this] {
        togglePresetBrowser(false);
    };
    addChildComponent(*presetOverlay_);

    updatePresetLabel();
    setSize(kBaseWidth, kBaseHeight);
    startTimerHz(30);
}

ChonkboxAudioProcessorEditor::~ChonkboxAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

ChonkboxAudioProcessorEditor::MiniKnob& ChonkboxAudioProcessorEditor::makeKnob(const char* paramId,
                                                                               const juce::String& title,
                                                                               bool showTextBox)
{
    auto k = std::make_unique<MiniKnob>();
    k->slider = std::make_unique<juce::Slider>();
    configureKnobBehavior(*k->slider, showTextBox);
    k->slider->setPopupDisplayEnabled(true, true, this);
    if (auto* p = processor_.getAPVTS().getParameter(paramId))
        k->slider->setDoubleClickReturnValue(true, static_cast<double>(p->convertFrom0to1(p->getDefaultValue())));

    k->label = std::make_unique<juce::Label>(juce::String(), title);
    k->label->setJustificationType(juce::Justification::centred);
    k->label->setColour(juce::Label::textColourId, ui::Palette::kIvoryMuted);
    k->label->setFont(ui::makeRetroFont(8.2f, true));
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor_.getAPVTS(), paramId, *k->slider);
    addAndMakeVisible(*k->label);
    addAndMakeVisible(*k->slider);
    moduleKnobs_.push_back(std::move(k));
    return *moduleKnobs_.back();
}

ChonkboxAudioProcessorEditor::ComboItem ChonkboxAudioProcessorEditor::makeCombo(const char* paramId,
                                                                                 const juce::StringArray& items)
{
    ComboItem item;
    item.box = std::make_unique<juce::ComboBox>();
    item.box->addItemList(items, 1);
    item.box->setColour(juce::ComboBox::textColourId, ui::Palette::kPhosphorBright);
    item.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor_.getAPVTS(), paramId, *item.box);
    addAndMakeVisible(*item.box);
    return item;
}

ChonkboxAudioProcessorEditor::PowerLed ChonkboxAudioProcessorEditor::makePowerLed(const char* paramId)
{
    PowerLed led;
    led.button = std::make_unique<juce::ToggleButton>();
    led.button->setComponentID("powerLed");
    led.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor_.getAPVTS(), paramId, *led.button);
    addAndMakeVisible(*led.button);
    return led;
}

void ChonkboxAudioProcessorEditor::placeKnob(MiniKnob& k, int x, int y, int w, int h)
{
    k.label->setBounds(x, y, w, 12);
    k.slider->setBounds(x, y + 11, w, h - 11);
}

void ChonkboxAudioProcessorEditor::updatePresetLabel()
{
    presetDisplayBtn_.setButtonText(processor_.getPresetManager().getCurrentName());
}

void ChonkboxAudioProcessorEditor::togglePresetBrowser(bool show)
{
    if (!presetOverlay_)
        return;
    if (show)
    {
        presetOverlay_->refreshList();
        presetOverlay_->setBounds(getLocalBounds());
        presetOverlay_->toFront(true);
    }
    presetOverlay_->setVisible(show);
}

void ChonkboxAudioProcessorEditor::timerCallback()
{
    const auto meters = processor_.getMeters();
    vuL_.setLevel(meters.vuL);
    vuR_.setLevel(meters.vuR);
    ledMeter_.setLevels(meters.peakL, meters.peakR);

    const auto& apvts = processor_.getAPVTS();
    const bool bypassed = apvts.getRawParameterValue(params::kBypass)->load() >= 0.5f;

    const std::array<bool, 6> newEnabled{
        !bypassed && apvts.getRawParameterValue(params::kTapeEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kSamplerEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kSatEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kToneEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kDynEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kMovEnabled)->load() >= 0.5f
    };

    if (newEnabled != moduleEnabledState_)
    {
        moduleEnabledState_ = newEnabled;
        repaint();
    }

    // Visual alpha dimming on inactive module controls for instant glanceable clarity.
    auto setGroupAlpha = [&](size_t first, size_t count, bool on) {
        const float a = on ? 1.0f : 0.42f;
        for (size_t i = first; i < first + count && i < moduleKnobs_.size(); ++i)
        {
            moduleKnobs_[i]->slider->setAlpha(a);
            moduleKnobs_[i]->label->setAlpha(a);
        }
    };
    setGroupAlpha(0, 7, moduleEnabledState_[0]);
    setGroupAlpha(7, 4, moduleEnabledState_[1]);
    setGroupAlpha(11, 5, moduleEnabledState_[2]);
    setGroupAlpha(16, 7, moduleEnabledState_[3]);
    setGroupAlpha(23, 5, moduleEnabledState_[4]);
    setGroupAlpha(28, 7, moduleEnabledState_[5]);

    const int tapeSpeedIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTapeSpeed)->load()));
    const float reelSpeed = (tapeSpeedIdx == 0) ? 0.65f : (tapeSpeedIdx == 2 ? 1.65f : 1.0f);
    tapeReelDisplay_.advance(meters.peakL + meters.peakR > 0.004f, reelSpeed, moduleEnabledState_[0]);

    const int smplIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSamplerModel)->load())));
    const char* smplNames[] = { "SP-1200", "MPC60", "S950" };
    samplerLcdDisplay_.setState(smplNames[smplIdx],
                                apvts.getRawParameterValue(params::kSamplerBitDepth)->load(),
                                apvts.getRawParameterValue(params::kSamplerRateHz)->load() / 1000.0f,
                                moduleEnabledState_[1]);
    spOutCombo_.box->setEnabled(smplIdx == 0);

    tubeGlowDisplay_.setState(apvts.getRawParameterValue(params::kSatDrive)->load(),
                              static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSatModel)->load())),
                              moduleEnabledState_[2]);

    eqCurveDisplay_.setState(apvts.getRawParameterValue(params::kToneLowDb)->load(),
                             apvts.getRawParameterValue(params::kToneMidDb)->load(),
                             apvts.getRawParameterValue(params::kToneHighDb)->load(),
                             apvts.getRawParameterValue(params::kToneHpfHz)->load(),
                             apvts.getRawParameterValue(params::kToneLpfHz)->load(),
                             moduleEnabledState_[3]);

    grMeter_.setState(meters.grDb, moduleEnabledState_[4]);

    movementWaveDisplay_.advance(apvts.getRawParameterValue(params::kMovWow)->load(),
                                 apvts.getRawParameterValue(params::kMovFlutter)->load(),
                                 apvts.getRawParameterValue(params::kMovDrift)->load(),
                                 moduleEnabledState_[5]);

    routingFlow_.setState(static_cast<int>(std::lround(apvts.getRawParameterValue(params::kRouting)->load())),
                          moduleEnabledState_);
}

void ChonkboxAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::Palette::kChassisDark);

    // Top utility bar
    const auto topBar = juce::Rectangle<float>(10.0f, 8.0f, static_cast<float>(getWidth() - 20), 44.0f);
    ui::drawHardwarePanel(g, topBar, 5.0f, false, &steelTexture_, false, false);

    // 3D angled slatted milk crate icon + uppercase retro computer CRATEWARMER (NO tagline!)
    ui::drawMilkCrateLogo(g, { 22.0f, 12.0f, 36.0f, 36.0f });
    g.setColour(ui::Palette::kIvory);
    g.setFont(ui::makeRetroFont(22.0f, true));
    g.drawText("CRATEWARMER", 66, 15, 230, 30, juce::Justification::centredLeft, false);

    // Unified upper global post-chain strip (slightly lighter steel plate for clear hierarchy)
    ui::drawHardwarePanel(g, upperStripBounds_, 6.0f, true, &steelTexture_, false, true);

    // Arc labels around hero TEXTURE knob
    const auto texBounds = topSliders_[0]->getBounds();
    g.setColour(ui::Palette::kIvoryMuted);
    g.setFont(ui::makeRetroFont(8.2f, true));
    g.drawText("WARM", texBounds.getX() - 16, texBounds.getBottom() - 20, 44, 12, juce::Justification::centred, false);
    g.drawText("GRIT", texBounds.getRight() - 24, texBounds.getBottom() - 20, 40, 12, juce::Justification::centred, false);
    g.setColour(ui::Palette::kPhosphor);
    g.drawText("VINTAGE", texBounds.getCentreX() - 28, texBounds.getY() - 11, 56, 11, juce::Justification::centred, false);

    // 6 Module bays (gracefully dimmed when OFF!)
    const char* titles[6] = { "TAPE", "SAMPLER", "SATURATION", "TONE", "DYNAMICS", "MOVEMENT" };
    for (size_t i = 0; i < 6; ++i)
    {
        const bool isOn = moduleEnabledState_[i];
        ui::drawHardwarePanel(g, moduleBounds_[i], 6.0f, true, &steelTexture_, !isOn, false);
        g.setColour(isOn ? ui::Palette::kIvory : ui::Palette::kIvoryDim);
        g.setFont(ui::makeRetroFont(12.0f, true));
        g.drawText(titles[i],
                   static_cast<int>(moduleBounds_[i].getX() + 34.0f),
                   static_cast<int>(moduleBounds_[i].getY() + 7.0f),
                   static_cast<int>(moduleBounds_[i].getWidth() - 44.0f),
                   20, juce::Justification::centredLeft, false);

        g.setColour(ui::Palette::kPanelBevelDark.withAlpha(0.8f));
        g.drawHorizontalLine(static_cast<int>(moduleBounds_[i].getY() + 30.0f),
                             moduleBounds_[i].getX() + 10.0f,
                             moduleBounds_[i].getRight() - 10.0f);
    }

    // Bottom full-width routing bar
    ui::drawHardwarePanel(g, bottomBarBounds_, 5.0f, false, &steelTexture_, false, false);
    g.setColour(ui::Palette::kIvoryMuted);
    g.setFont(ui::makeRetroFont(9.5f, true));
    g.drawText("ROUTING", 24, 567, 68, 22, juce::Justification::centredLeft, false);
}

void ChonkboxAudioProcessorEditor::resized()
{
    // Top bar
    prevPresetBtn_.setBounds(342, 17, 26, 26);
    presetDisplayBtn_.setBounds(372, 17, 238, 26);
    nextPresetBtn_.setBounds(614, 17, 26, 26);
    savePresetBtn_.setBounds(650, 17, 48, 26);
    dupPresetBtn_.setBounds(702, 17, 42, 26);
    resetBtn_.setBounds(748, 17, 54, 26);

    slotABtn_.setBounds(838, 17, 28, 26);
    slotBBtn_.setBounds(868, 17, 28, 26);
    copySlotBtn_.setBounds(900, 17, 38, 26);
    bypassBtn_.setBounds(970, 17, 88, 26);

    // Unified upper post-chain global + metering strip
    upperStripBounds_ = { 10.0f, 58.0f, static_cast<float>(getWidth() - 20), 146.0f };

    topSliders_[0]->setBounds(40, 77, 102, 102);
    topLabels_[0]->setBounds(40, 180, 102, 14);

    const int mStartX = 166;
    const int mW = 74;
    const int mGap = 11;
    for (size_t i = 1; i < 7; ++i)
    {
        const int x = mStartX + static_cast<int>(i - 1) * (mW + mGap);
        topSliders_[i]->setBounds(x, 86, mW, 76);
        if (i == 3)
            fxModeCombo_.box->setBounds(x - 1, 165, mW + 2, 20);
        else
            topLabels_[i]->setBounds(x, 166, mW, 14);
    }

    // Metering deck (right side of upper strip)
    vuL_.setBounds(690, 74, 112, 86);
    vuR_.setBounds(810, 74, 112, 86);

    inputTrimLabel_.setBounds(934, 68, 68, 11);
    inputTrimSlider_.setBounds(934, 79, 68, 52);

    outputGainLabel_.setBounds(934, 134, 68, 11);
    outputGainSlider_.setBounds(934, 145, 68, 52);

    ledMeter_.setBounds(1012, 74, 42, 120);

    // 6-Module bay geometry
    constexpr int numMods = 6;
    const int gap = 8;
    const int totalW = getWidth() - 20;
    const int colW = (totalW - (numMods - 1) * gap) / numMods;
    const int modY = 212;
    const int modH = 338;

    for (size_t i = 0; i < numMods; ++i)
    {
        const int mx = 10 + static_cast<int>(i) * (colW + gap);
        moduleBounds_[i] = { static_cast<float>(mx), static_cast<float>(modY),
                             static_cast<float>(colW), static_cast<float>(modH) };
        moduleLeds_[i].button->setBounds(mx + 10, modY + 6, 20, 20);
    }

    auto colX = [&](size_t i) { return static_cast<int>(moduleBounds_[i].getX()); };
    const int innerW = colW - 20;
    const int dispY = modY + 36;
    const int dispH = 58;

    // 0 — TAPE
    {
        const int x = colX(0) + 10;
        tapeReelDisplay_.setBounds(x, dispY, innerW, dispH);
        tapePersCombo_.box->setBounds(x, dispY + 64, innerW, 22);
        tapeSpeedCombo_.box->setBounds(x, dispY + 90, innerW, 21);

        placeKnob(*moduleKnobs_[0], x, dispY + 118, 46, 56);      // BIAS
        placeKnob(*moduleKnobs_[1], x + 51, dispY + 118, 46, 56); // DRIVE
        placeKnob(*moduleKnobs_[5], x + 102, dispY + 118, 46, 56);// COMP

        placeKnob(*moduleKnobs_[2], x, dispY + 180, 46, 56);      // LOW
        placeKnob(*moduleKnobs_[3], x + 51, dispY + 180, 46, 56); // HIGH
        placeKnob(*moduleKnobs_[4], x + 102, dispY + 180, 46, 56);// HARM
        placeKnob(*moduleKnobs_[6], x + 48, dispY + 239, 52, 54); // MIX
    }

    // 1 — SAMPLER
    {
        const int x = colX(1) + 10;
        samplerLcdDisplay_.setBounds(x, dispY, innerW, dispH);
        samplerModelCombo_.box->setBounds(x, dispY + 64, innerW, 22);

        placeKnob(*moduleKnobs_[7], x + 2, dispY + 94, 68, 66);   // BITS
        placeKnob(*moduleKnobs_[8], x + 78, dispY + 94, 68, 66);  // RATE

        placeKnob(*moduleKnobs_[9], x + 6, dispY + 168, 62, 58);  // RECON
        placeKnob(*moduleKnobs_[10], x + 80, dispY + 168, 62, 58);// ALIAS

        samplerQuantCombo_.box->setBounds(x, dispY + 238, innerW, 22);
        spOutCombo_.box->setBounds(x, dispY + 266, innerW, 22);
    }

    // 2 — SATURATION
    {
        const int x = colX(2) + 10;
        tubeGlowDisplay_.setBounds(x, dispY, innerW, dispH);
        satModelCombo_.box->setBounds(x, dispY + 64, innerW, 22);

        placeKnob(*moduleKnobs_[11], x + 6, dispY + 104, 62, 66);  // DRIVE
        placeKnob(*moduleKnobs_[12], x + 80, dispY + 104, 62, 66); // CHAR

        placeKnob(*moduleKnobs_[13], x, dispY + 190, 46, 62);      // EVEN
        placeKnob(*moduleKnobs_[14], x + 51, dispY + 190, 46, 62); // ODD
        placeKnob(*moduleKnobs_[15], x + 102, dispY + 190, 46, 62);// MIX
    }

    // 3 — TONE
    {
        const int x = colX(3) + 10;
        eqCurveDisplay_.setBounds(x, dispY, innerW, dispH);
        tonePlaceCombo_.box->setBounds(x, dispY + 64, innerW, 22);

        placeKnob(*moduleKnobs_[16], x, dispY + 94, 46, 60);       // LOW
        placeKnob(*moduleKnobs_[17], x + 51, dispY + 94, 46, 60);  // MID
        placeKnob(*moduleKnobs_[18], x + 102, dispY + 94, 46, 60); // HIGH

        placeKnob(*moduleKnobs_[19], x + 2, dispY + 164, 68, 62);  // HPF
        placeKnob(*moduleKnobs_[20], x + 78, dispY + 164, 68, 62); // LPF

        placeKnob(*moduleKnobs_[21], x + 8, dispY + 234, 60, 56);  // LO EMPH
        placeKnob(*moduleKnobs_[22], x + 80, dispY + 234, 60, 56); // HF SOFT
    }

    // 4 — DYNAMICS
    {
        const int x = colX(4) + 10;
        grMeter_.setBounds(x, dispY, innerW, dispH + 8);

        placeKnob(*moduleKnobs_[23], x + 43, dispY + 78, 62, 62);  // COMP
        placeKnob(*moduleKnobs_[24], x + 2, dispY + 148, 68, 64);  // ATTACK
        placeKnob(*moduleKnobs_[25], x + 78, dispY + 148, 68, 64); // RELEASE
        placeKnob(*moduleKnobs_[26], x + 8, dispY + 224, 60, 60);  // DENSITY
        placeKnob(*moduleKnobs_[27], x + 80, dispY + 224, 60, 60); // MIX
    }

    // 5 — MOVEMENT
    {
        const int x = colX(5) + 10;
        movementWaveDisplay_.setBounds(x, dispY, innerW, dispH);

        placeKnob(*moduleKnobs_[28], x + 6, dispY + 70, 62, 60);   // WOW
        placeKnob(*moduleKnobs_[29], x + 80, dispY + 70, 62, 60);  // FLUTTER
        placeKnob(*moduleKnobs_[30], x + 6, dispY + 138, 62, 60);  // DRIFT
        placeKnob(*moduleKnobs_[31], x + 80, dispY + 138, 62, 60); // NOISE
        placeKnob(*moduleKnobs_[32], x, dispY + 210, 46, 62);      // JITTER
        placeKnob(*moduleKnobs_[33], x + 51, dispY + 210, 46, 62); // WIDTH
        placeKnob(*moduleKnobs_[34], x + 98, dispY + 210, 52, 68); // SEED
    }

    // Clean full-width bottom routing bar
    bottomBarBounds_ = { 10.0f, 558.0f, static_cast<float>(getWidth() - 20), 52.0f };
    routingCombo_.box->setBounds(94, 571, 152, 26);
    routingFlow_.setBounds(268, 566, 620, 36);
    scaleBtn_.setBounds(getWidth() - 108, 571, 52, 26);
    helpBtn_.setBounds(getWidth() - 50, 571, 30, 26);

    if (presetOverlay_)
        presetOverlay_->setBounds(getLocalBounds());
}
} // namespace chonkbox
