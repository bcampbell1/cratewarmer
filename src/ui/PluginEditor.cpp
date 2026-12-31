#include "ui/PluginEditor.h"
#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

#include <cmath>

namespace cratewarmer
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

CratewarmerAudioProcessorEditor::CratewarmerAudioProcessorEditor(CratewarmerAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    setLookAndFeel(&lookAndFeel_);
    steelTexture_ = ui::makeGrittySteelTexture(512, 256);

    auto& apvts = processor_.getAPVTS();

    // Top bar preset browser & utility buttons
    for (auto* b : { &prevPresetBtn_, &nextPresetBtn_, &savePresetBtn_, &dupPresetBtn_,
                     &resetBtn_, &slotABtn_, &slotBBtn_, &copySlotBtn_, &scaleBtn_, &aboutBtn_ })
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

    presetDisplayBtn_.setTooltip("Opens the Preset Browser to filter by category, search, and read preset notes.");
    prevPresetBtn_.setTooltip("Loads the previous preset.");
    nextPresetBtn_.setTooltip("Loads the next preset.");
    savePresetBtn_.setTooltip("Saves the current settings as a new user preset.");
    dupPresetBtn_.setTooltip("Duplicates the current settings into a copy preset.");
    resetBtn_.setTooltip("Resets everything to INIT - Clean (all 6 modules OFF, neutral post-chain).");
    slotABtn_.setTooltip("Switches to comparison slot A.");
    slotBBtn_.setTooltip("Switches to comparison slot B.");
    copySlotBtn_.setTooltip("Copies the active A/B slot settings into the other slot.");
    bypassBtn_.setTooltip("Smoothly bypasses all processing for dry/wet comparison.");

    // Upper independent always-active post-chain global strip
    // [0] Hero TEXTURE, [1..5] Core row, [6..9] Simultaneous zero-latency FX row
    const std::array<const char*, 10> topIds{
        params::kMacroTexture,
        params::kMacroWarmth, params::kMacroCrunch, params::kMacroWeight, params::kMacroTone, params::kMix,
        params::kMacroGhost, params::kMacroRing, params::kMacroWarp, params::kMacroSub
    };
    const std::array<const char*, 10> topNames{
        "TEXTURE",
        "WARMTH", "CRUNCH", "WEIGHT", "TONE", "MIX",
        "GHOST", "RING", "WARP", "SUB"
    };
    const std::array<const char*, 10> topTips{
        "Post-chain tilt from smooth analog WARM (left) to crisp GRIT (right). Active even with all modules OFF.",
        "Adds even-harmonic bloom and gentle high-frequency softening after the module chain.",
        "Adds tight harmonic bite and subtle bit reduction after the module chain.",
        "Boosts punchy low-end body around 68 Hz after the module chain.",
        "Smooth tilt EQ from dark and mellow (left) to open and bright (right).",
        "Global dry/wet blend between the unprocessed input and the processed signal.",
        "GHOST: Blends crossfaded micro-reverse swells underneath the live chop (zero-latency, stackable).",
        "RING: Warm sine ring-modulator from slow dusty AM throb to hollow bells and sci-fi overtones (stackable).",
        "WARP: Liquid 4-stage allpass phase smear into a smooth sinusoidal wavefolder (stackable).",
        "SUB: Continuous -1 octave dark vinyl sub-ghost layered underneath the dry beat (stackable)."
    };
    for (size_t i = 0; i < 10; ++i)
    {
        topSliders_[i] = std::make_unique<juce::Slider>();
        configureKnobBehavior(*topSliders_[i], false);
        topSliders_[i]->setPopupDisplayEnabled(true, false, this);
        topSliders_[i]->setTooltip(topTips[i]);
        const double defVal = (i == 0 || i == 4) ? 0.5 : (i == 5 ? 1.0 : 0.0);
        topSliders_[i]->setDoubleClickReturnValue(true, defVal);
        topLabels_[i] = std::make_unique<juce::Label>(juce::String(), topNames[i]);
        topLabels_[i]->setJustificationType(juce::Justification::centred);
        topLabels_[i]->setColour(juce::Label::textColourId,
                                 (i == 0 || i >= 6) ? ui::Palette::kPhosphorBright : ui::Palette::kIvory);
        topLabels_[i]->setFont(ui::makeRetroFont(i == 0 ? 10.5f : 8.8f, true));
        topAtts_[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, topIds[i], *topSliders_[i]);
        addAndMakeVisible(*topSliders_[i]);
        addAndMakeVisible(*topLabels_[i]);
    }

    // Dual analog VU meters + CRT telemetry + RMS/Peak LED bar + AUTO GAIN / SOFT CLIP
    vuL_.setTooltip("Left channel output VU meter (-20 to +3 dB).");
    vuR_.setTooltip("Right channel output VU meter (-20 to +3 dB).");
    outputTelemetry_.setTooltip("Live output PEAK (hold), RMS loudness, CREST factor (punch), and AUTO GAIN / SOFT CLIP status. Click to reset peak hold.");
    ledMeter_.setTooltip("Stereo RMS (solid bar) + Peak (translucent cap) + Peak Hold tick + CLIP LED. Click to reset peak hold.");
    outputTelemetry_.onResetClicked = [this] { ledMeter_.resetHold(); };
    ledMeter_.onResetClicked = [this] { outputTelemetry_.resetHold(); };
    addAndMakeVisible(vuL_);
    addAndMakeVisible(vuR_);
    addAndMakeVisible(outputTelemetry_);
    addAndMakeVisible(ledMeter_);

    autoGainBtn_.setComponentID("greenPill");
    softClipBtn_.setComponentID("greenPill");
    autoGainBtn_.setTooltip("RMS Auto-Gain: smoothly matches wet output loudness to input level so stacked effects stay balanced without pumping.");
    softClipBtn_.setTooltip("Analog Output Soft-Clipper: 100% transparent below -2 dBFS, smoothly rounds hot peaks into a -0.3 dBFS ceiling.");
    autoGainAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kAutoGain, autoGainBtn_);
    softClipAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kSoftClip, softClipBtn_);
    addAndMakeVisible(autoGainBtn_);
    addAndMakeVisible(softClipBtn_);

    configureKnobBehavior(inputTrimSlider_, true);
    configureKnobBehavior(outputGainSlider_, true);
    inputTrimSlider_.setPopupDisplayEnabled(true, false, this);
    outputGainSlider_.setPopupDisplayEnabled(true, false, this);
    inputTrimSlider_.setTooltip("Sets the input level driving the module chain (in dB).");
    outputGainSlider_.setTooltip("Sets the final output trim after the dry/wet mix (in dB).");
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
    moduleLeds_[0].button->setTooltip("Turns the TAPE module ON or OFF.");
    moduleLeds_[1].button->setTooltip("Turns the SAMPLER module ON or OFF.");
    moduleLeds_[2].button->setTooltip("Turns the SATURATION module ON or OFF.");
    moduleLeds_[3].button->setTooltip("Turns the TONE EQ & filter module ON or OFF.");
    moduleLeds_[4].button->setTooltip("Turns the DYNAMICS compressor module ON or OFF.");
    moduleLeds_[5].button->setTooltip("Turns the MOVEMENT wow/flutter/drift module ON or OFF.");

    // Module micro-displays
    tapeReelDisplay_.setTooltip("Tape transport status and reel speed animation.");
    samplerLcdDisplay_.setTooltip("Shows the active sampler engine, bit depth, and sample rate.");
    tubeGlowDisplay_.setTooltip("Visualizes saturation drive level for the selected analog stage.");
    eqCurveDisplay_.setTooltip("Interactive EQ curve - drag the LOW, MID, or HIGH nodes vertically to adjust gain.");
    grMeter_.setTooltip("Shows real-time gain reduction from the DYNAMICS compressor (0 to 20 dB).");
    movementWaveDisplay_.setTooltip("Visualizes combined wow, flutter, and pitch drift modulation.");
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

    tapePersCombo_.box->setTooltip("Selects tape machine voicing: clean Studio, warm Vintage, or thick Saturated tape.");
    tapeSpeedCombo_.box->setTooltip("Sets tape speed (7.5 ips has stronger low bump and softer highs; 30 ips is cleaner).");
    samplerModelCombo_.box->setTooltip("Chooses the sampler DSP engine: E-mu SP-1200, Akai MPC60, or Akai S950.");
    samplerQuantCombo_.box->setTooltip("Selects quantization rounding style (Classic, Mid-Rise, Dithered, or Hard Clip).");
    spOutCombo_.box->setTooltip("SP-1200 output path: Out 1-2 (SSM2044 filter), Out 3-6 (static LPF), or Out 7-8 (raw).");
    satModelCombo_.box->setTooltip("Selects analog saturation character: Tube, Transformer, Transistor, or Console.");
    tonePlaceCombo_.box->setTooltip("Places the TONE filters Pre-chain, Post-chain, or Split across the chain.");
    routingCombo_.box->setTooltip("Selects the signal order of the 6 processing modules.");
    routingFlow_.setTooltip("Live signal chain - click any module block to toggle it ON or OFF.");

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
    makeKnob(params::kTapeBias, "BIAS").slider->setTooltip("Shifts magnetic bias to balance headroom, warmth, and even harmonics.");
    makeKnob(params::kTapeDrive, "DRIVE").slider->setTooltip("Pushes signal harder into tape saturation and soft compression.");
    makeKnob(params::kTapeLowEmph, "LOW").slider->setTooltip("Controls analog tape head-bump low-frequency weight.");
    makeKnob(params::kTapeHighEmph, "HIGH").slider->setTooltip("Adjusts high-frequency sheen vs gentle high-end roll-off.");
    makeKnob(params::kTapeHarmonics, "HARM").slider->setTooltip("Controls the richness of tape-generated harmonic overtones.");
    makeKnob(params::kTapeComp, "COMP").slider->setTooltip("Adds smooth magnetic tape transient rounding and compression.");
    makeKnob(params::kTapeMix, "MIX").slider->setTooltip("Parallel dry/wet blend for the TAPE module.");

    // SAMPLER [7..10]
    makeKnob(params::kSamplerBitDepth, "BITS", true).slider->setTooltip("Sets converter bit depth (lower bits add crunch, noise floor, and grit).");
    makeKnob(params::kSamplerRateHz, "RATE", true).slider->setTooltip("Sets internal sampling rate (lower rates narrow bandwidth and add aliasing).");
    makeKnob(params::kSamplerRecon, "RECON").slider->setTooltip("Controls the analog reconstruction filter smoothness (lower = rawer ringing).");
    makeKnob(params::kSamplerAlias, "ALIAS").slider->setTooltip("Blends in authentic clock aliasing and foldover shimmer.");

    // SATURATION [11..15]
    makeKnob(params::kSatDrive, "DRIVE").slider->setTooltip("Drives the selected analog saturation stage harder.");
    makeKnob(params::kSatCharacter, "CHAR").slider->setTooltip("Shapes tone and harmonic bite specific to the selected circuit model.");
    makeKnob(params::kSatEven, "EVEN").slider->setTooltip("Boosts even-order harmonics for warm, syrupy, tubey thickness.");
    makeKnob(params::kSatOdd, "ODD").slider->setTooltip("Boosts odd-order harmonics for punch, grit, and aggressive edge.");
    makeKnob(params::kSatMix, "MIX").slider->setTooltip("Parallel dry/wet blend for the SATURATION module.");

    // TONE [16..22]
    makeKnob(params::kToneLowDb, "LOW").slider->setTooltip("Low-band shelving EQ gain (-12 to +12 dB).");
    makeKnob(params::kToneMidDb, "MID").slider->setTooltip("Mid-band peaking EQ gain (-12 to +12 dB).");
    makeKnob(params::kToneHighDb, "HIGH").slider->setTooltip("High-band shelving EQ gain (-12 to +12 dB).");
    makeKnob(params::kToneHpfHz, "HPF", true).slider->setTooltip("High-pass filter cutoff to clear rumble and low-end mud.");
    makeKnob(params::kToneLpfHz, "LPF", true).slider->setTooltip("Low-pass filter cutoff for warm, dark vintage roll-off.");
    makeKnob(params::kToneLowEmph, "LO EMPH").slider->setTooltip("Adds extra resonant low-frequency vintage weight.");
    makeKnob(params::kToneHfSoften, "HF SOFT").slider->setTooltip("Gently rounds off harsh digital highs without sounding muffled.");

    // DYNAMICS [23..27]
    makeKnob(params::kDynComp, "COMP").slider->setTooltip("Increases compression depth and punchy transient glue.");
    makeKnob(params::kDynAttackMs, "ATTACK", true).slider->setTooltip("How fast compression catches transients (slower lets drums snap).");
    makeKnob(params::kDynReleaseMs, "RELEASE", true).slider->setTooltip("How fast compression recovers between hits.");
    makeKnob(params::kDynDensity, "DENSITY").slider->setTooltip("Adds soft upward body and thick harmonic glue.");
    makeKnob(params::kDynMix, "MIX").slider->setTooltip("Parallel dry/wet blend for New York-style drum compression.");

    // MOVEMENT [28..34]
    makeKnob(params::kMovWow, "WOW").slider->setTooltip("Slow, nostalgic turntable/tape pitch drift (kept mono-tight by default).");
    makeKnob(params::kMovFlutter, "FLUTTER").slider->setTooltip("Faster mechanical tape capstan pitch wobble.");
    makeKnob(params::kMovDrift, "DRIFT").slider->setTooltip("Subtle, irregular slow analog pitch wandering.");
    makeKnob(params::kMovNoise, "NOISE").slider->setTooltip("Blends in subtle vinyl/tape floor hiss and atmosphere.");
    makeKnob(params::kMovClockInstab, "JITTER").slider->setTooltip("Adds subtle clock instability to the SAMPLER engine when active.");
    makeKnob(params::kMovWidth, "WIDTH").slider->setTooltip("Stereo image width (0.50 keeps wobble mono-tight for hip-hop samples).");
    makeKnob(params::kMovSeed, "SEED", true).slider->setTooltip("Changes the repeatable randomization pattern for drift and jitter.");

    // Bottom utility buttons
    scaleBtn_.setTooltip("Cycles the plugin window scale (85%, 100%, 115%).");
    aboutBtn_.setTooltip("Opens About CRATEWARMER (credits, build info, and GitHub link).");
    scaleBtn_.onClick = [this] {
        scaleMode_ = (scaleMode_ + 1) % 3;
        const float factor = (scaleMode_ == 0) ? 0.85f : (scaleMode_ == 2 ? 1.15f : 1.0f);
        scaleBtn_.setButtonText(scaleMode_ == 0 ? "85%" : (scaleMode_ == 2 ? "115%" : "100%"));
        setScaleFactor(factor);
    };
    aboutBtn_.onClick = [this] {
        toggleAboutOverlay(!aboutOverlay_->isVisible());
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

    // About Overlay (hidden initially)
    aboutOverlay_ = std::make_unique<ui::AboutOverlay>();
    aboutOverlay_->onCloseRequested = [this] {
        toggleAboutOverlay(false);
    };
    addChildComponent(*aboutOverlay_);

    updatePresetLabel();
    setSize(kBaseWidth, kBaseHeight);
    startTimerHz(30);
}

CratewarmerAudioProcessorEditor::~CratewarmerAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

CratewarmerAudioProcessorEditor::MiniKnob& CratewarmerAudioProcessorEditor::makeKnob(const char* paramId,
                                                                               const juce::String& title,
                                                                               bool showTextBox)
{
    auto k = std::make_unique<MiniKnob>();
    k->slider = std::make_unique<juce::Slider>();
    configureKnobBehavior(*k->slider, showTextBox);
    k->slider->setPopupDisplayEnabled(true, false, this);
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

CratewarmerAudioProcessorEditor::ComboItem CratewarmerAudioProcessorEditor::makeCombo(const char* paramId,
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

CratewarmerAudioProcessorEditor::PowerLed CratewarmerAudioProcessorEditor::makePowerLed(const char* paramId)
{
    PowerLed led;
    led.button = std::make_unique<juce::ToggleButton>();
    led.button->setComponentID("powerLed");
    led.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor_.getAPVTS(), paramId, *led.button);
    addAndMakeVisible(*led.button);
    return led;
}

void CratewarmerAudioProcessorEditor::placeKnob(MiniKnob& k, int x, int y, int w, int h)
{
    k.label->setBounds(x, y, w, 12);
    k.slider->setBounds(x, y + 11, w, h - 11);
}

void CratewarmerAudioProcessorEditor::updatePresetLabel()
{
    presetDisplayBtn_.setButtonText(processor_.getPresetManager().getCurrentName());
}

void CratewarmerAudioProcessorEditor::togglePresetBrowser(bool show)
{
    if (!presetOverlay_)
        return;
    if (show)
    {
        if (aboutOverlay_)
            aboutOverlay_->setVisible(false);
        presetOverlay_->refreshList();
        presetOverlay_->setBounds(getLocalBounds());
        presetOverlay_->toFront(true);
    }
    presetOverlay_->setVisible(show);
}

void CratewarmerAudioProcessorEditor::toggleAboutOverlay(bool show)
{
    if (!aboutOverlay_)
        return;
    if (show)
    {
        if (presetOverlay_)
            presetOverlay_->setVisible(false);
        aboutOverlay_->setBounds(getLocalBounds());
        aboutOverlay_->toFront(true);
    }
    aboutOverlay_->setVisible(show);
}

void CratewarmerAudioProcessorEditor::timerCallback()
{
    const auto meters = processor_.getMeters();
    vuL_.setLevel(meters.vuL);
    vuR_.setLevel(meters.vuR);
    ledMeter_.setLevels(meters.peakL, meters.peakR, meters.rmsL, meters.rmsR, meters.clipAmount);

    const auto& apvts = processor_.getAPVTS();
    const bool autoGainOn = apvts.getRawParameterValue(params::kAutoGain)->load() >= 0.5f;
    const bool softClipOn = apvts.getRawParameterValue(params::kSoftClip)->load() >= 0.5f;
    outputTelemetry_.setTelemetry(std::max(meters.peakL, meters.peakR),
                                  std::sqrt(0.5f * (meters.rmsL * meters.rmsL + meters.rmsR * meters.rmsR)),
                                  meters.autoGainDb,
                                  meters.clipAmount,
                                  autoGainOn,
                                  softClipOn);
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

void CratewarmerAudioProcessorEditor::paint(juce::Graphics& g)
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

    // Subtle divider between hero TEXTURE and the 2-row global/FX deck
    g.setColour(ui::Palette::kPanelBevelDark.withAlpha(0.85f));
    g.drawVerticalLine(149, upperStripBounds_.getY() + 10.0f, upperStripBounds_.getBottom() - 10.0f);

    // Dedicated recessed sub-bay for the 4 stackable zero-latency FX controls
    g.setColour(ui::Palette::kPanelRecessed.withAlpha(0.82f));
    g.fillRoundedRectangle(fxDeckBounds_, 4.0f);
    g.setColour(ui::Palette::kPhosphorDim.withAlpha(0.55f));
    g.drawRoundedRectangle(fxDeckBounds_.reduced(0.5f), 4.0f, 1.0f);
    g.setColour(ui::Palette::kPhosphor);
    g.setFont(ui::makeRetroFont(9.5f, true));
    g.drawText("FX",
               static_cast<int>(fxDeckBounds_.getX() + 8.0f),
               static_cast<int>(fxDeckBounds_.getY()),
               28,
               static_cast<int>(fxDeckBounds_.getHeight()),
               juce::Justification::centred, false);
    g.setColour(ui::Palette::kPhosphorDim.withAlpha(0.35f));
    g.drawVerticalLine(static_cast<int>(fxDeckBounds_.getX() + 38.0f),
                       fxDeckBounds_.getY() + 8.0f,
                       fxDeckBounds_.getBottom() - 8.0f);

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

void CratewarmerAudioProcessorEditor::resized()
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

    topSliders_[0]->setBounds(34, 78, 98, 98);
    topLabels_[0]->setBounds(34, 179, 98, 14);

    // Top row: 5 core post-chain controls (WARMTH, CRUNCH, WEIGHT, TONE, MIX)
    const int coreStartX = 160;
    const int coreStep = 104;
    for (size_t i = 0; i < 5; ++i)
    {
        const int cx = coreStartX + static_cast<int>(i) * coreStep + 48;
        topSliders_[i + 1]->setBounds(cx - 30, 64, 60, 50);
        topLabels_[i + 1]->setBounds(cx - 36, 114, 72, 12);
    }

    // Bottom row: dedicated FX sub-bay with 4 stackable knobs (GHOST, RING, WARP, SUB)
    fxDeckBounds_ = { 156.0f, 131.0f, 520.0f, 67.0f };
    const int fxStartX = 202;
    const int fxStep = 117;
    for (size_t i = 0; i < 4; ++i)
    {
        const int cx = fxStartX + static_cast<int>(i) * fxStep + 56;
        topSliders_[i + 6]->setBounds(cx - 30, 134, 60, 48);
        topLabels_[i + 6]->setBounds(cx - 36, 182, 72, 12);
    }

    // Metering deck (right side of upper strip)
    vuL_.setBounds(690, 65, 112, 74);
    vuR_.setBounds(810, 65, 112, 74);
    outputTelemetry_.setBounds(690, 143, 232, 31);
    autoGainBtn_.setBounds(690, 178, 112, 20);
    softClipBtn_.setBounds(810, 178, 112, 20);

    inputTrimLabel_.setBounds(932, 66, 68, 11);
    inputTrimSlider_.setBounds(932, 77, 68, 52);

    outputGainLabel_.setBounds(932, 134, 68, 11);
    outputGainSlider_.setBounds(932, 145, 68, 52);

    ledMeter_.setBounds(1008, 66, 48, 132);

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
    scaleBtn_.setBounds(getWidth() - 126, 571, 50, 26);
    aboutBtn_.setBounds(getWidth() - 70, 571, 52, 26);

    if (presetOverlay_)
        presetOverlay_->setBounds(getLocalBounds());
    if (aboutOverlay_)
        aboutOverlay_->setBounds(getLocalBounds());
}
} // namespace cratewarmer
