#include "ui/PluginEditor.h"
#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

#include <cmath>

namespace chonkbox
{
namespace
{
constexpr int kBaseWidth = 1060;
constexpr int kBaseHeight = 620;

void styleMiniSlider(juce::Slider& s, bool showText)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    if (showText)
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 13);
    else
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
}
} // namespace

ChonkboxAudioProcessorEditor::ChonkboxAudioProcessorEditor(ChonkboxAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    setLookAndFeel(&lookAndFeel_);
    brushedTexture_ = ui::makeBrushedMetalTexture(512, 256);

    auto& apvts = processor_.getAPVTS();

    // Top bar preset browser & A/B compare
    for (auto* b : { &prevPresetBtn_, &nextPresetBtn_, &savePresetBtn_, &dupPresetBtn_,
                     &slotABtn_, &slotBBtn_, &copySlotBtn_ })
    {
        b->setColour(juce::TextButton::buttonColourId, ui::Palette::kPanelRecessed);
        b->setColour(juce::TextButton::textColourOffId, ui::Palette::kIvory);
        addAndMakeVisible(*b);
    }

    prevPresetBtn_.onClick = [this] {
        processor_.getPresetManager().loadPrevInCategory(activeCategory_);
        updatePresetLabel();
    };
    nextPresetBtn_.onClick = [this] {
        processor_.getPresetManager().loadNextInCategory(activeCategory_);
        updatePresetLabel();
    };
    savePresetBtn_.onClick = [this] {
        auto* window = new juce::AlertWindow("Save Preset", "Enter a preset name:", juce::MessageBoxIconType::NoIcon);
        window->addTextEditor("name", processor_.getPresetManager().getCurrentName() + " Custom", "Preset Name:");
        window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        window->enterModalState(true, juce::ModalCallbackFunction::create([this, window](int res) {
            if (res == 1)
            {
                const auto name = window->getTextEditorContents("name");
                processor_.getPresetManager().saveUserPreset(name, activeCategory_ == "All" ? "User" : activeCategory_);
                updatePresetLabel();
            }
        }), true);
    };
    dupPresetBtn_.onClick = [this] {
        const auto name = processor_.getPresetManager().getCurrentName() + " Copy";
        processor_.getPresetManager().saveUserPreset(name, activeCategory_ == "All" ? "User" : activeCategory_);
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

    presetNameLabel_.setJustificationType(juce::Justification::centred);
    presetNameLabel_.setColour(juce::Label::backgroundColourId, ui::Palette::kLcdBg);
    presetNameLabel_.setColour(juce::Label::outlineColourId, ui::Palette::kAmberDim);
    presetNameLabel_.setColour(juce::Label::textColourId, ui::Palette::kAmberBright);
    presetNameLabel_.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
    addAndMakeVisible(presetNameLabel_);

    bypassAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kBypass, bypassBtn_);
    addAndMakeVisible(bypassBtn_);

    // Upper macro strip (Texture hero + 5 macros + Mix)
    const std::array<const char*, 7> topIds{
        params::kMacroTexture, params::kMacroWarmth, params::kMacroCrunch,
        params::kMacroWeight, params::kMacroMovement, params::kMacroTone, params::kMix
    };
    const std::array<const char*, 7> topNames{
        "TEXTURE", "WARMTH", "CRUNCH", "WEIGHT", "MOVEMENT", "TONE", "MIX"
    };
    for (size_t i = 0; i < 7; ++i)
    {
        topSliders_[i] = std::make_unique<juce::Slider>();
        styleMiniSlider(*topSliders_[i], false);
        topLabels_[i] = std::make_unique<juce::Label>(juce::String(), topNames[i]);
        topLabels_[i]->setJustificationType(juce::Justification::centred);
        topLabels_[i]->setColour(juce::Label::textColourId, i == 0 ? ui::Palette::kAmberBright : ui::Palette::kIvory);
        topLabels_[i]->setFont(juce::Font(juce::FontOptions(i == 0 ? 11.0f : 10.0f, juce::Font::bold)));
        topAtts_[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, topIds[i], *topSliders_[i]);
        addAndMakeVisible(*topSliders_[i]);
        addAndMakeVisible(*topLabels_[i]);
    }

    // Metering & I/O trim
    addAndMakeVisible(vuL_);
    addAndMakeVisible(vuR_);
    addAndMakeVisible(ledMeter_);

    styleMiniSlider(inputTrimSlider_, true);
    styleMiniSlider(outputGainSlider_, true);
    inputTrimLabel_.setJustificationType(juce::Justification::centred);
    inputTrimLabel_.setColour(juce::Label::textColourId, ui::Palette::kIvoryMuted);
    inputTrimLabel_.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
    outputGainLabel_.setJustificationType(juce::Justification::centred);
    outputGainLabel_.setColour(juce::Label::textColourId, ui::Palette::kIvory);
    outputGainLabel_.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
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

    // Module combo boxes
    tapePersCombo_ = makeCombo(params::kTapePersonality, { "Studio Tape", "Vintage Tape", "Saturated Tape" });
    tapeSpeedCombo_ = makeCombo(params::kTapeSpeed, { "7.5 ips", "15 ips", "30 ips" });
    samplerModelCombo_ = makeCombo(params::kSamplerModel, { "SP-1200", "MPC60", "S950" });
    samplerQuantCombo_ = makeCombo(params::kSamplerQuantMode, { "Classic", "Mid-Rise", "Dithered", "Hard Clip" });
    spOutCombo_ = makeCombo(params::kSp1200OutMode, { "Out 1-2 (SSM2044)", "Out 3-6 (Static)", "Out 7-8 (Raw)" });
    satModelCombo_ = makeCombo(params::kSatModel, { "Tube", "Transformer", "Transistor", "Console" });
    tonePlaceCombo_ = makeCombo(params::kTonePlacement, { "Pre", "Post", "Split" });
    routingCombo_ = makeCombo(params::kRouting, {
        "Classic Console", "Sampler First", "Warm Bus Glue",
        "Analog Punch", "Lo-Fi Tape Print", "Clean Color"
    });
    addAndMakeVisible(routingFlow_);

    // Create module knobs in exact index order (stored in moduleKnobs_).
    // TAPE [0..6]
    makeKnob(params::kTapeBias, "BIAS", false);
    makeKnob(params::kTapeDrive, "DRIVE", false);
    makeKnob(params::kTapeLowEmph, "LOW EMPH", false);
    makeKnob(params::kTapeHighEmph, "HIGH EMPH", false);
    makeKnob(params::kTapeHarmonics, "HARM", false);
    makeKnob(params::kTapeComp, "COMP", false);
    makeKnob(params::kTapeMix, "MIX", false);

    // SAMPLER [7..10]
    makeKnob(params::kSamplerBitDepth, "BITS", true);
    makeKnob(params::kSamplerRateHz, "RATE", true);
    makeKnob(params::kSamplerRecon, "RECON", false);
    makeKnob(params::kSamplerAlias, "ALIAS", false);

    // SATURATION [11..15]
    makeKnob(params::kSatDrive, "DRIVE", false);
    makeKnob(params::kSatCharacter, "CHAR", false);
    makeKnob(params::kSatEven, "EVEN", false);
    makeKnob(params::kSatOdd, "ODD", false);
    makeKnob(params::kSatMix, "MIX", false);

    // TONE [16..22]
    makeKnob(params::kToneLowDb, "LOW", true);
    makeKnob(params::kToneMidDb, "MID", true);
    makeKnob(params::kToneHighDb, "HIGH", true);
    makeKnob(params::kToneHpfHz, "HPF", true);
    makeKnob(params::kToneLpfHz, "LPF", true);
    makeKnob(params::kToneLowEmph, "LO EMPH", false);
    makeKnob(params::kToneHfSoften, "HF SOFT", false);

    // DYNAMICS [23..27]
    makeKnob(params::kDynComp, "COMP", false);
    makeKnob(params::kDynAttackMs, "ATTACK", true);
    makeKnob(params::kDynReleaseMs, "RELEASE", true);
    makeKnob(params::kDynDensity, "DENSITY", false);
    makeKnob(params::kDynMix, "MIX", false);

    // MOVEMENT [28..34]
    makeKnob(params::kMovWow, "WOW", false);
    makeKnob(params::kMovFlutter, "FLUTTER", false);
    makeKnob(params::kMovDrift, "DRIFT", false);
    makeKnob(params::kMovNoise, "NOISE", false);
    makeKnob(params::kMovClockInstab, "JITTER", false);
    makeKnob(params::kMovWidth, "WIDTH", false);
    makeKnob(params::kMovSeed, "SEED", true);

    // Preset category pills
    const auto cats = processor_.getPresetManager().getCategories();
    for (const auto& c : cats)
    {
        auto btn = std::make_unique<juce::TextButton>(c);
        btn->setComponentID("pill");
        btn->setColour(juce::TextButton::buttonColourId, ui::Palette::kPanelRecessed);
        btn->setColour(juce::TextButton::textColourOffId, ui::Palette::kIvoryMuted);
        btn->onClick = [this, c] {
            activeCategory_ = c;
            updateCategoryPillStates();
        };
        addAndMakeVisible(*btn);
        categoryPills_.push_back(std::move(btn));
    }

    updateCategoryPillStates();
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
    styleMiniSlider(*k->slider, showTextBox);
    k->slider->setTextValueSuffix("");
    k->label = std::make_unique<juce::Label>(juce::String(), title);
    k->label->setJustificationType(juce::Justification::centred);
    k->label->setColour(juce::Label::textColourId, ui::Palette::kIvoryMuted);
    k->label->setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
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
    item.box->setColour(juce::ComboBox::textColourId, ui::Palette::kAmberBright);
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
    presetNameLabel_.setText(processor_.getPresetManager().getCurrentName(), juce::dontSendNotification);
}

void ChonkboxAudioProcessorEditor::updateCategoryPillStates()
{
    for (auto& pill : categoryPills_)
        pill->setToggleState(pill->getButtonText() == activeCategory_, juce::dontSendNotification);
}

void ChonkboxAudioProcessorEditor::timerCallback()
{
    const auto meters = processor_.getMeters();
    vuL_.setLevel(meters.vuL);
    vuR_.setLevel(meters.vuR);
    ledMeter_.setLevels(meters.peakL, meters.peakR);
    grMeter_.setGainReductionDb(meters.grDb);

    const auto& apvts = processor_.getAPVTS();
    const bool bypassed = apvts.getRawParameterValue(params::kBypass)->load() >= 0.5f;

    // Tape reels
    const bool tapeOn = !bypassed && apvts.getRawParameterValue(params::kTapeEnabled)->load() >= 0.5f;
    const int tapeSpeedIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTapeSpeed)->load()));
    const float reelSpeed = (tapeSpeedIdx == 0) ? 0.65f : (tapeSpeedIdx == 2 ? 1.65f : 1.0f);
    tapeReelDisplay_.advance(tapeOn && (meters.peakL + meters.peakR > 0.005f), reelSpeed);

    // Sampler LCD
    const bool samplerOn = !bypassed && apvts.getRawParameterValue(params::kSamplerEnabled)->load() >= 0.5f;
    const int smplIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSamplerModel)->load())));
    const char* smplNames[] = { "SP-1200", "MPC60", "S950" };
    samplerLcdDisplay_.setState(smplNames[smplIdx],
                                apvts.getRawParameterValue(params::kSamplerBitDepth)->load(),
                                apvts.getRawParameterValue(params::kSamplerRateHz)->load() / 1000.0f,
                                samplerOn);
    spOutCombo_.box->setEnabled(smplIdx == 0);

    // Saturation tubes
    const bool satOn = !bypassed && apvts.getRawParameterValue(params::kSatEnabled)->load() >= 0.5f;
    tubeGlowDisplay_.setState(apvts.getRawParameterValue(params::kSatDrive)->load(),
                              static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSatModel)->load())),
                              satOn);

    // Tone EQ curve
    const bool toneOn = !bypassed && apvts.getRawParameterValue(params::kToneEnabled)->load() >= 0.5f;
    eqCurveDisplay_.setState(apvts.getRawParameterValue(params::kToneLowDb)->load(),
                             apvts.getRawParameterValue(params::kToneMidDb)->load(),
                             apvts.getRawParameterValue(params::kToneHighDb)->load(),
                             apvts.getRawParameterValue(params::kToneHpfHz)->load(),
                             apvts.getRawParameterValue(params::kToneLpfHz)->load(),
                             toneOn);

    // Movement waveform
    const bool movOn = !bypassed && apvts.getRawParameterValue(params::kMovEnabled)->load() >= 0.5f;
    movementWaveDisplay_.advance(apvts.getRawParameterValue(params::kMovWow)->load(),
                                 apvts.getRawParameterValue(params::kMovFlutter)->load(),
                                 apvts.getRawParameterValue(params::kMovDrift)->load(),
                                 movOn);

    // Routing flow diagram
    routingFlow_.setRoutingIndex(static_cast<int>(std::lround(apvts.getRawParameterValue(params::kRouting)->load())));
}

void ChonkboxAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::Palette::kChassisDark);

    // Top bar recessed strip
    const auto topBar = juce::Rectangle<float>(10.0f, 8.0f, static_cast<float>(getWidth() - 20), 44.0f);
    ui::drawHardwarePanel(g, topBar, 5.0f, false, true, &brushedTexture_);

    // Minimal retro 3-stripe hardware mark (amber / bronze / ivory)
    auto drawStripe = [&](float x, juce::Colour col) {
        juce::Path p;
        p.startNewSubPath(x + 4.0f, 18.0f);
        p.lineTo(x + 9.0f, 18.0f);
        p.lineTo(x + 5.0f, 41.0f);
        p.lineTo(x, 41.0f);
        p.closeSubPath();
        g.setColour(col);
        g.fillPath(p);
    };
    drawStripe(24.0f, juce::Colour(0xffb5542c));
    drawStripe(31.0f, ui::Palette::kAmber);
    drawStripe(38.0f, ui::Palette::kIvory);

    // Brand name — ALWAYS uppercase CRATEWARMER, NO tagline!
    g.setColour(ui::Palette::kIvory);
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawText("CRATEWARMER", 54, 15, 250, 30, juce::Justification::centredLeft, false);

    // Upper panels
    ui::drawHardwarePanel(g, macroPanelBounds_, 6.0f, true, true, &brushedTexture_);
    ui::drawHardwarePanel(g, meterPanelBounds_, 6.0f, true, true, &brushedTexture_);

    // Arc labels around hero TEXTURE knob
    const auto texBounds = topSliders_[0]->getBounds();
    g.setColour(ui::Palette::kIvoryMuted);
    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    g.drawText("WARM", texBounds.getX() - 18, texBounds.getBottom() - 20, 44, 12, juce::Justification::centred, false);
    g.drawText("GRIT", texBounds.getRight() - 22, texBounds.getBottom() - 20, 40, 12, juce::Justification::centred, false);
    g.setColour(ui::Palette::kAmber);
    g.drawText("VINTAGE", texBounds.getCentreX() - 28, texBounds.getY() - 11, 56, 11, juce::Justification::centred, false);

    // 6 Module panels + titles
    const char* titles[6] = { "TAPE", "SAMPLER", "SATURATION", "TONE", "DYNAMICS", "MOVEMENT" };
    for (size_t i = 0; i < 6; ++i)
    {
        ui::drawHardwarePanel(g, moduleBounds_[i], 6.0f, true, true, &brushedTexture_);
        g.setColour(ui::Palette::kIvory);
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.drawText(titles[i],
                   static_cast<int>(moduleBounds_[i].getX() + 34.0f),
                   static_cast<int>(moduleBounds_[i].getY() + 6.0f),
                   static_cast<int>(moduleBounds_[i].getWidth() - 44.0f),
                   20, juce::Justification::centredLeft, false);

        g.setColour(ui::Palette::kPanelBevelDark.withAlpha(0.75f));
        g.drawHorizontalLine(static_cast<int>(moduleBounds_[i].getY() + 28.0f),
                             moduleBounds_[i].getX() + 10.0f,
                             moduleBounds_[i].getRight() - 10.0f);
    }

    // Bottom routing + preset category panels
    ui::drawHardwarePanel(g, routingPanelBounds_, 5.0f, false, true, &brushedTexture_);
    ui::drawHardwarePanel(g, categoryPanelBounds_, 5.0f, false, true, &brushedTexture_);

    g.setColour(ui::Palette::kIvoryMuted);
    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    g.drawText("ROUTING", static_cast<int>(routingPanelBounds_.getX() + 12),
               static_cast<int>(routingPanelBounds_.getY() + 5), 100, 12,
               juce::Justification::centredLeft, false);
    g.drawText("PRESET CATEGORY", static_cast<int>(categoryPanelBounds_.getX() + 12),
               static_cast<int>(categoryPanelBounds_.getY() + 5), 140, 12,
               juce::Justification::centredLeft, false);
}

void ChonkboxAudioProcessorEditor::resized()
{
    // Top bar
    prevPresetBtn_.setBounds(336, 17, 26, 26);
    presetNameLabel_.setBounds(366, 17, 250, 26);
    nextPresetBtn_.setBounds(620, 17, 26, 26);
    savePresetBtn_.setBounds(654, 17, 48, 26);
    dupPresetBtn_.setBounds(706, 17, 42, 26);

    slotABtn_.setBounds(818, 17, 28, 26);
    slotBBtn_.setBounds(848, 17, 28, 26);
    copySlotBtn_.setBounds(880, 17, 36, 26);
    bypassBtn_.setBounds(952, 17, 86, 26);

    // Upper macro & metering panels
    macroPanelBounds_ = { 10.0f, 58.0f, 766.0f, 146.0f };
    meterPanelBounds_ = { 784.0f, 58.0f, 266.0f, 146.0f };

    // Hero TEXTURE knob
    topSliders_[0]->setBounds(36, 77, 104, 104);
    topLabels_[0]->setBounds(36, 181, 104, 14);

    // 5 Macros + MIX
    const int mStartX = 166;
    const int mW = 84;
    const int mGap = 14;
    for (size_t i = 1; i < 7; ++i)
    {
        const int x = mStartX + static_cast<int>(i - 1) * (mW + mGap);
        topSliders_[i]->setBounds(x, 82, mW, 84);
        topLabels_[i]->setBounds(x, 168, mW, 14);
    }

    // Dual analog VU meters + I/O trim + LED bars
    vuL_.setBounds(798, 69, 114, 66);
    vuR_.setBounds(922, 69, 114, 66);

    inputTrimLabel_.setBounds(800, 139, 64, 12);
    inputTrimSlider_.setBounds(800, 149, 64, 48);

    outputGainLabel_.setBounds(884, 139, 72, 12);
    outputGainSlider_.setBounds(884, 149, 72, 48);

    ledMeter_.setBounds(982, 142, 48, 52);

    // 6-Module bay geometry
    constexpr int numMods = 6;
    const int gap = 8;
    const int totalW = getWidth() - 20;
    const int colW = (totalW - (numMods - 1) * gap) / numMods;
    const int modY = 212;
    const int modH = 330;

    for (size_t i = 0; i < numMods; ++i)
    {
        const int mx = 10 + static_cast<int>(i) * (colW + gap);
        moduleBounds_[i] = { static_cast<float>(mx), static_cast<float>(modY),
                             static_cast<float>(colW), static_cast<float>(modH) };
        moduleLeds_[i].button->setBounds(mx + 10, modY + 5, 22, 22);
    }

    // Helper lambdas for column inner coords
    auto colX = [&](size_t i) { return static_cast<int>(moduleBounds_[i].getX()); };
    auto innerW = colW - 20;
    const int dispY = modY + 34;
    const int dispH = 56;

    // 0 — TAPE
    {
        const int x = colX(0) + 10;
        tapeReelDisplay_.setBounds(x, dispY, innerW, dispH);
        tapePersCombo_.box->setBounds(x, dispY + 62, innerW, 22);
        tapeSpeedCombo_.box->setBounds(x, dispY + 89, innerW, 21);

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[0]), x, dispY + 116, 46, 56);      // BIAS
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[1]), x + 50, dispY + 116, 46, 56); // DRIVE
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[5]), x + 100, dispY + 116, 46, 56);// COMP

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[2]), x, dispY + 178, 46, 56);      // LOW EMPH
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[3]), x + 50, dispY + 178, 46, 56); // HIGH EMPH
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[4]), x + 100, dispY + 178, 46, 56);// HARM
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[6]), x + 46, dispY + 236, 54, 54); // MIX
    }

    // 1 — SAMPLER
    {
        const int x = colX(1) + 10;
        samplerLcdDisplay_.setBounds(x, dispY, innerW, dispH);
        samplerModelCombo_.box->setBounds(x, dispY + 62, innerW, 22);

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[7]), x + 2, dispY + 90, 68, 66);   // BITS
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[8]), x + 76, dispY + 90, 68, 66);  // RATE

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[9]), x + 6, dispY + 160, 62, 60);  // RECON
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[10]), x + 78, dispY + 160, 62, 60);// ALIAS

        samplerQuantCombo_.box->setBounds(x, dispY + 228, innerW, 22);
        spOutCombo_.box->setBounds(x, dispY + 256, innerW, 22);
    }

    // 2 — SATURATION
    {
        const int x = colX(2) + 10;
        tubeGlowDisplay_.setBounds(x, dispY, innerW, dispH);
        satModelCombo_.box->setBounds(x, dispY + 62, innerW, 22);

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[11]), x + 6, dispY + 96, 62, 66);  // DRIVE
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[12]), x + 78, dispY + 96, 62, 66); // CHAR

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[13]), x, dispY + 184, 46, 60);     // EVEN
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[14]), x + 50, dispY + 184, 46, 60);// ODD
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[15]), x + 100, dispY + 184, 46, 60);// MIX
    }

    // 3 — TONE
    {
        const int x = colX(3) + 10;
        eqCurveDisplay_.setBounds(x, dispY, innerW, dispH);
        tonePlaceCombo_.box->setBounds(x, dispY + 62, innerW, 22);

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[16]), x, dispY + 92, 46, 64);      // LOW
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[17]), x + 50, dispY + 92, 46, 64); // MID
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[18]), x + 100, dispY + 92, 46, 64);// HIGH

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[19]), x + 2, dispY + 166, 68, 62); // HPF
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[20]), x + 76, dispY + 166, 68, 62);// LPF

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[21]), x + 8, dispY + 232, 60, 56); // LO EMPH
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[22]), x + 78, dispY + 232, 60, 56);// HF SOFT
    }

    // 4 — DYNAMICS
    {
        const int x = colX(4) + 10;
        grMeter_.setBounds(x, dispY, innerW, dispH + 8);

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[23]), x + 42, dispY + 76, 62, 62);  // COMP
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[24]), x + 2, dispY + 146, 68, 64);  // ATTACK
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[25]), x + 76, dispY + 146, 68, 64); // RELEASE
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[26]), x + 8, dispY + 220, 60, 60);  // DENSITY
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[27]), x + 78, dispY + 220, 60, 60); // MIX
    }

    // 5 — MOVEMENT
    {
        const int x = colX(5) + 10;
        movementWaveDisplay_.setBounds(x, dispY, innerW, dispH);

        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[28]), x + 6, dispY + 68, 62, 60);   // WOW
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[29]), x + 78, dispY + 68, 62, 60);  // FLUTTER
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[30]), x + 6, dispY + 134, 62, 60);  // DRIFT
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[31]), x + 78, dispY + 134, 62, 60); // NOISE
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[32]), x, dispY + 204, 46, 62);      // JITTER
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[33]), x + 50, dispY + 204, 46, 62); // WIDTH
        placeKnob(const_cast<MiniKnob&>(*moduleKnobs_[34]), x + 98, dispY + 204, 50, 68); // SEED
    }

    // Bottom strip: routing + category pills
    routingPanelBounds_ = { 10.0f, 550.0f, 458.0f, 58.0f };
    categoryPanelBounds_ = { 476.0f, 550.0f, 574.0f, 58.0f };

    routingCombo_.box->setBounds(22, 571, 144, 24);
    routingFlow_.setBounds(174, 566, 286, 34);

    // Preset category filter pills
    int px = 488;
    const int py = 572;
    const int ph = 22;
    for (auto& pill : categoryPills_)
    {
        const int pw = std::max(36, pill->getButtonText().length() * 6 + 14);
        pill->setBounds(px, py, pw, ph);
        px += pw + 4;
    }
}
} // namespace chonkbox
