#include "ui/PluginEditor.h"
#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace cratewarmer
{
namespace
{
constexpr int kBaseWidth = 1120;
constexpr int kBaseHeight = 652;

constexpr const char* kModuleTitles[6] = {
    "tape", "sampler", "saturation", "tone", "dynamics", "movement"
};

void configureKnobBehavior(juce::Slider& s, const juce::String& knobStyle, bool bipolar, bool showText, bool onDark = false)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.getProperties().set("knobStyle", knobStyle);
    s.getProperties().set("bipolar", bipolar);
    s.getProperties().set("onDark", onDark);
    if (showText)
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 13);
    else
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
}

void drawGripDots(juce::Graphics& g, float x, float y, juce::Colour col)
{
    g.setColour(col);
    for (int row = 0; row < 3; ++row)
    {
        for (int c = 0; c < 2; ++c)
            g.fillEllipse(x + static_cast<float>(c) * 4.4f, y + static_cast<float>(row) * 4.4f, 2.0f, 2.0f);
    }
}

void paintStereoSwitchIcon(juce::Graphics& g, int segIndex, juce::Rectangle<float> r, juce::Colour col)
{
    g.setColour(col);
    const float cx = r.getCentreX();
    const float cy = r.getCentreY();

    if (segIndex == 0)
    {
        // Stereo: interlocking twin circles
        const float rad = 3.0f;
        g.drawEllipse(cx - 1.9f - rad, cy - rad, rad * 2.0f, rad * 2.0f, 1.15f);
        g.drawEllipse(cx + 1.9f - rad, cy - rad, rad * 2.0f, rad * 2.0f, 1.15f);
    }
    else if (segIndex == 1)
    {
        // Bass Mono (sub): twin top circles + centered solid sub dot below
        const float topR = 1.8f;
        g.drawEllipse(cx - 2.4f - topR, cy - 2.2f - topR, topR * 2.0f, topR * 2.0f, 1.1f);
        g.drawEllipse(cx + 2.4f - topR, cy - 2.2f - topR, topR * 2.0f, topR * 2.0f, 1.1f);
        const float subR = 1.9f;
        g.fillEllipse(cx - subR, cy + 2.3f - subR, subR * 2.0f, subR * 2.0f);
    }
    else
    {
        // Mono: single centered circle with core dot
        const float rad = 3.0f;
        g.drawEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 1.15f);
        g.fillEllipse(cx - 1.1f, cy - 1.1f, 2.2f, 2.2f);
    }
}
} // namespace

CratewarmerAudioProcessorEditor::CratewarmerAudioProcessorEditor(CratewarmerAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    setLookAndFeel(&lookAndFeel_);
    setWantsKeyboardFocus(true);

    auto& apvts = processor_.getAPVTS();

    auto setChoiceParam = [&apvts](const char* paramId, int choiceIndex) {
        if (auto* p = apvts.getParameter(paramId))
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(choiceIndex)));
    };

    // 1. 3-Zone Dark Charcoal Top Bar
    for (auto* b : { &prevPresetBtn_, &nextPresetBtn_, &savePresetBtn_, &dupPresetBtn_,
                     &resetBtn_, &undoBtn_, &redoBtn_, &copySlotBtn_, &aboutBtn_ })
    {
        b->setComponentID("darkKey");
        addAndMakeVisible(*b);
    }

    presetDisplayBtn_.setComponentID("lcdBtn");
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
    savePresetBtn_.onClick = [this] { toggleSaveOverlay(true); };
    dupPresetBtn_.onClick = [this] {
        processor_.getPresetManager().saveUserPreset(
            processor_.getPresetManager().getCurrentName() + " Copy", "User");
        updatePresetLabel();
        if (presetOverlay_) presetOverlay_->refreshList();
    };
    resetBtn_.onClick = [this] {
        processor_.getUndoManager().beginNewTransaction("Reset to Init");
        processor_.getPresetManager().resetToInit();
        updatePresetLabel();
    };

    undoBtn_.onClick = [this] {
        processor_.getUndoManager().undo();
        updateUndoRedoButtons();
    };
    redoBtn_.onClick = [this] {
        processor_.getUndoManager().redo();
        updateUndoRedoButtons();
    };

    slotSwitch_.setSelectedValue(processor_.isSlotBActive() ? 1 : 0);
    slotSwitch_.onValueChanged = [this](int slot) {
        if (slot == 0) processor_.selectSlotA();
        else processor_.selectSlotB();
    };
    addAndMakeVisible(slotSwitch_);

    copySlotBtn_.onClick = [this] { processor_.copyActiveSlotToOther(); };

    hqSwitch_.onValueChanged = [setChoiceParam](int mode) {
        setChoiceParam(params::kHqMode, mode);
    };
    addAndMakeVisible(hqSwitch_);

    scaleCombo_.addItem("85%", 1);
    scaleCombo_.addItem("100%", 2);
    scaleCombo_.addItem("115%", 3);
    scaleCombo_.setSelectedId(2, juce::dontSendNotification);
    scaleCombo_.onChange = [this] {
        const int id = scaleCombo_.getSelectedId();
        const float factor = (id == 1) ? 0.85f : (id == 3 ? 1.15f : 1.0f);
        setScaleFactor(factor);
    };
    addAndMakeVisible(scaleCombo_);

    aboutBtn_.onClick = [this] {
        toggleAboutOverlay(!aboutOverlay_->isVisible());
    };

    bypassBtn_.setComponentID("darkBypass");
    bypassAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kBypass, bypassBtn_);
    addAndMakeVisible(bypassBtn_);

    presetDisplayBtn_.setTooltip("opens the preset browser to filter by studio role, search, and read preset notes.");
    prevPresetBtn_.setTooltip("loads the previous preset.");
    nextPresetBtn_.setTooltip("loads the next preset.");
    savePresetBtn_.setTooltip("opens the save preset dialog to save your current settings.");
    dupPresetBtn_.setTooltip("duplicates the current settings into a copy preset.");
    resetBtn_.setTooltip("resets everything to init - clean (all modules off, neutral master stage).");
    undoBtn_.setTooltip("undo last parameter change (cmd+z).");
    redoBtn_.setTooltip("redo parameter change (cmd+shift+z).");
    slotSwitch_.setTooltip("switches between comparison slots a and b.");
    copySlotBtn_.setTooltip("copies the active a/b slot settings into the other slot.");
    hqSwitch_.setTooltip("selects anti-aliased oversampling (1x low-cpu, 2x studio, 4x master) on saturation, post-chain fx, dynamics rounding, and soft clip.");
    scaleCombo_.setTooltip("selects the plugin window scale (85%, 100%, or 115%).");
    aboutBtn_.setTooltip("opens about CRATEWARMER (credits, build info, and github link).");
    bypassBtn_.setTooltip("smoothly bypasses all processing for dry/wet comparison.");

    // 2. Pre-chain Vintage Pitch & Tune 1U Strip
    pitchLed_ = makePowerLed(params::kPitchEnabled);
    pitchLed_.button->setTooltip("enables the pre-chain vintage pitch & tune section (0% cpu & 0 latency when off).");

    pitchTunerDisplay_.setTooltip("live key detector (est: key) + semitone/formant readout and mono auto-tune cents needle.");
    addAndMakeVisible(pitchTunerDisplay_);

    pitchModeSwitch_.onValueChanged = [setChoiceParam](int mode) {
        setChoiceParam(params::kPitchMode, mode);
    };
    pitchModeSwitch_.setTooltip("grain: wsola vintage sampler shifter (~24 ms) | clean: 2048-pt phase-locked spectral vocoder (~42 ms) | tune: mono auto-tune for vocals & 808s.");
    addAndMakeVisible(pitchModeSwitch_);

    pitchSemiStepper_.onChanged = [this](int st) {
        if (auto* p = processor_.getAPVTS().getParameter(params::kPitchSemitones))
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(st)));
    };
    pitchSemiStepper_.setTooltip("transposes sample key (-12 to +12 semitones) without changing daw tempo. click -/+, drag center vertically, or double-click to reset.");
    addAndMakeVisible(pitchSemiStepper_);

    pitchKeyCombo_ = makeCombo(params::kPitchKey, { "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" });
    pitchScaleCombo_ = makeCombo(params::kPitchScale, { "chrom", "major", "minor", "pent min" });
    pitchKeyCombo_.box->setTooltip("target root key for mono auto-tune scale snapping.");
    pitchScaleCombo_.box->setTooltip("target musical scale for mono auto-tune (chromatic, major, minor, or minor pentatonic).");

    auto makePitchKnob = [&](const char* paramId, const juce::String& title, bool bipolar, const juce::String& tip) {
        auto k = std::make_unique<MiniKnob>();
        k->slider = std::make_unique<juce::Slider>();
        configureKnobBehavior(*k->slider, "pad", bipolar, false);
        k->slider->setPopupDisplayEnabled(true, false, this);
        k->slider->setTooltip(tip);
        if (auto* p = apvts.getParameter(paramId))
            k->slider->setDoubleClickReturnValue(true, static_cast<double>(p->convertFrom0to1(p->getDefaultValue())));
        k->label = std::make_unique<juce::Label>(juce::String(), title);
        k->label->setJustificationType(juce::Justification::centred);
        k->label->setColour(juce::Label::textColourId, ui::Palette::kInkSub);
        k->label->setFont(ui::makeRetroFont(7.8f, true));
        k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, *k->slider);
        addAndMakeVisible(*k->slider);
        if (title.isNotEmpty())
            addAndMakeVisible(*k->label);
        pitchKnobs_.push_back(std::move(k));
    };

    makePitchKnob(params::kPitchCents, "cents", true, "vinyl fine tuning (-50 to +50 cents) for records recorded slightly off 440 hz.");
    makePitchKnob(params::kPitchFormant, "formant", true, "shifts vocal/timbre formant independent of pitch (chipmunk soul up, chopped-and-screwed down).");
    makePitchKnob(params::kPitchRetune, "", false, "mono auto-tune correction speed (left = natural 95 ms glide, right = instant 4 ms hard snap).");

    // 3. Master / Post-Chain Deck (Bottom Deck)
    // FX island grouped cleanly: [6] ghost, [7] warp | [8] ring, [9] sub
    const std::array<const char*, 10> topIds{
        params::kMacroTexture,
        params::kMacroWarmth, params::kMacroCrunch, params::kMacroWeight, params::kMacroTone, params::kMix,
        params::kMacroGhost, params::kMacroWarp, params::kMacroRing, params::kMacroSub
    };
    const std::array<const char*, 10> topNames{
        "texture",
        "warmth", "crunch", "weight", "tone", "mix",
        "ghost", "warp", "ring", "sub"
    };
    const std::array<const char*, 10> topStyles{
        "red",
        "pad", "pad", "pad", "cream", "charcoal",
        "pad", "pad", "pad", "pad"
    };
    const std::array<bool, 10> topBipolar{
        true,
        false, false, false, true, false,
        false, false, false, false
    };
    const std::array<const char*, 10> topTips{
        "post-chain tilt from smooth analog warm (left) to crisp grit (right). always active.",
        "adds even-harmonic bloom and silky high-frequency polish after the module chain.",
        "adds tight harmonic bite and subtle bit reduction after the module chain.",
        "boosts punchy low-end body around 68 hz after the module chain.",
        "smooth tilt eq from dark and mellow (left) to open and bright (right).",
        "global phase-aligned dry/wet blend between unprocessed input and processed signal.",
        "ghost: blends crossfaded micro-reverse swells underneath the live chop (follows fx time, stackable).",
        "warp: liquid 4-stage allpass phase smear into a smooth sinusoidal wavefolder (follows fx time, stackable).",
        "ring: warm sine ring-modulator with musical hz/note readout (stackable).",
        "sub: continuous -1 octave dark vinyl sub-ghost layered underneath the dry beat (stackable)."
    };

    for (size_t i = 0; i < 10; ++i)
    {
        topSliders_[i] = std::make_unique<juce::Slider>();
        configureKnobBehavior(*topSliders_[i], topStyles[i], topBipolar[i], false, i >= 6);
        topSliders_[i]->setPopupDisplayEnabled(true, false, this);
        topSliders_[i]->setTooltip(topTips[i]);
        const double defVal = (i == 0 || i == 4) ? 0.5 : (i == 5 ? 1.0 : 0.0);
        topSliders_[i]->setDoubleClickReturnValue(true, defVal);
        topLabels_[i] = std::make_unique<juce::Label>(juce::String(), topNames[i]);
        topLabels_[i]->setJustificationType(juce::Justification::centred);
        topLabels_[i]->setColour(juce::Label::textColourId,
                                 (i >= 6) ? ui::Palette::kDarkKeyText : ui::Palette::kInkDark);
        topLabels_[i]->setFont(ui::makeRetroFont(i == 0 ? 10.2f : 8.5f, true));
        topAtts_[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, topIds[i], *topSliders_[i]);
        addAndMakeVisible(*topSliders_[i]);
        addAndMakeVisible(*topLabels_[i]);
    }

    // FX Timing Bay: free | sync toggle + rotary knob (40..1000 ms) in free mode OR musical division dropdown in sync mode
    fxSyncToggle_.onValueChanged = [this, setChoiceParam](int mode) {
        if (mode == 0)
            setChoiceParam(params::kFxSync, 0);
        else
            setChoiceParam(params::kFxSync, juce::jlimit(1, 5, lastSyncDiv_));
    };
    fxSyncToggle_.setTooltip("switches ghost & warp timing between free milliseconds (40-1000 ms) and daw bpm tempo sync.");
    addAndMakeVisible(fxSyncToggle_);

    addAndMakeVisible(fxFreeMsSlider_);
    configureKnobBehavior(fxFreeMsSlider_, "pad", false, true, true);
    fxFreeMsSlider_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 13);
    fxFreeMsSlider_.setPopupDisplayEnabled(true, false, this);
    fxFreeMsSlider_.setDoubleClickReturnValue(true, 220.0);
    fxFreeMsSlider_.setTooltip("exact free-mode delay time in milliseconds (40-1000 ms) for ghost reverse swells and proportional warp lfo rate.");
    fxFreeMsAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, params::kFxFreeMs, fxFreeMsSlider_);

    fxDivCombo_.addItem("1/16", 1);
    fxDivCombo_.addItem("1/8", 2);
    fxDivCombo_.addItem("1/8d", 3);
    fxDivCombo_.addItem("1/4", 4);
    fxDivCombo_.addItem("1/2", 5);
    fxDivCombo_.setSelectedId(2, juce::dontSendNotification);
    fxDivCombo_.getProperties().set("tealBorder", true);
    fxDivCombo_.onChange = [this, setChoiceParam] {
        const int id = fxDivCombo_.getSelectedId();
        if (id >= 1 && id <= 5)
        {
            lastSyncDiv_ = id;
            setChoiceParam(params::kFxSync, id);
        }
    };
    fxDivCombo_.setTooltip("musical note division locked to your daw project bpm for ghost reverse grains and warp lfo.");
    addChildComponent(fxDivCombo_);

    // Dual Cream Analog VU Meters + Teal-Slate Telemetry + LED Bar + 3-Way Auto-Gain / Clip / 3-Way Icon Stereo Switch
    vuL_.setTooltip("left studio vu meter (calibrated 0 vu = -18 dbfs). click either vu to cycle -18 / -14 / -12 db ref.");
    vuR_.setTooltip("right studio vu meter (calibrated 0 vu = -18 dbfs). click either vu to cycle -18 / -14 / -12 db ref.");
    vuL_.onCalibrationClicked = [this] { cycleVuCalibration(); };
    vuR_.onCalibrationClicked = [this] { cycleVuCalibration(); };
    outputTelemetry_.setTooltip("live output peak (hold), rms loudness, crest factor (punch), and auto gain / soft clip status. click to reset peak hold.");
    ledMeter_.setTooltip("stereo rms (solid bar) + peak (translucent cap) + peak hold tick + clip indicator. click to reset peak hold.");
    outputTelemetry_.onResetClicked = [this] { ledMeter_.resetHold(); };
    ledMeter_.onResetClicked = [this] { outputTelemetry_.resetHold(); };
    addAndMakeVisible(vuL_);
    addAndMakeVisible(vuR_);
    addAndMakeVisible(outputTelemetry_);
    addAndMakeVisible(ledMeter_);

    autoGainSwitch_.onValueChanged = [setChoiceParam](int mode) {
        setChoiceParam(params::kAutoGain, mode);
    };
    autoGainSwitch_.setTooltip("auto-gain mode: off (raw gain) | punch (musical +1.5 db fullness without clipping) | 0db (strict mastering loudness match).");
    addAndMakeVisible(autoGainSwitch_);

    softClipBtn_.setComponentID("lightPill");
    softClipBtn_.setTooltip("analog output soft-clipper: 100% transparent below -2 dbfs, smoothly rounds hot peaks into a -0.3 dbfs ceiling (oversampled in hq).");
    softClipAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kSoftClip, softClipBtn_);
    addAndMakeVisible(softClipBtn_);

    stereoSwitch_.iconPainter = paintStereoSwitchIcon;
    stereoSwitch_.onValueChanged = [setChoiceParam](int mode) {
        setChoiceParam(params::kStereoMode, mode);
    };
    stereoSwitch_.setTooltip("master stereo width mode: st (full stereo) | sub (bass mono <140 hz centered) | m (full mono check).");
    addAndMakeVisible(stereoSwitch_);

    // Vertical Console Faders for Input & Output right beside Stereo LED bar
    auto configureVertFader = [&](juce::Slider& s, const char* capStyle, const juce::String& tip) {
        addAndMakeVisible(s);
        s.setSliderStyle(juce::Slider::LinearVertical);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 40, 14);
        s.getProperties().set("faderCap", juce::String(capStyle));
        s.setPopupDisplayEnabled(true, false, this);
        s.setDoubleClickReturnValue(true, 0.0);
        s.setTooltip(tip);
    };
    configureVertFader(inputTrimSlider_, "dark", "sets the input level driving the module chain (in db). double-click to reset to 0.0 db.");
    configureVertFader(outputGainSlider_, "light", "sets the final output trim after the dry/wet mix (in db). double-click to reset to 0.0 db.");

    inputTrimLabel_.setJustificationType(juce::Justification::centred);
    inputTrimLabel_.setColour(juce::Label::textColourId, ui::Palette::kInkDark);
    inputTrimLabel_.setFont(ui::makeRetroFont(8.2f, true));
    outputGainLabel_.setJustificationType(juce::Justification::centred);
    outputGainLabel_.setColour(juce::Label::textColourId, ui::Palette::kInkDark);
    outputGainLabel_.setFont(ui::makeRetroFont(8.2f, true));

    inputAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, params::kInputGainDb, inputTrimSlider_);
    outputAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, params::kOutputGainDb, outputGainSlider_);
    addAndMakeVisible(inputTrimSlider_);
    addAndMakeVisible(outputGainSlider_);
    addAndMakeVisible(inputTrimLabel_);
    addAndMakeVisible(outputGainLabel_);

    // 4. 6 Draggable Module Bays
    moduleLeds_[0] = makePowerLed(params::kTapeEnabled);
    moduleLeds_[1] = makePowerLed(params::kSamplerEnabled);
    moduleLeds_[2] = makePowerLed(params::kSatEnabled);
    moduleLeds_[3] = makePowerLed(params::kToneEnabled);
    moduleLeds_[4] = makePowerLed(params::kDynEnabled);
    moduleLeds_[5] = makePowerLed(params::kMovEnabled);
    moduleLeds_[0].button->setTooltip("turns the tape module on or off. drag the header title to reorder.");
    moduleLeds_[1].button->setTooltip("turns the sampler module on or off. drag the header title to reorder.");
    moduleLeds_[2].button->setTooltip("turns the saturation module on or off. drag the header title to reorder.");
    moduleLeds_[3].button->setTooltip("turns the tone eq & filter module on or off. drag the header title to reorder.");
    moduleLeds_[4].button->setTooltip("turns the dynamics compressor module on or off. drag the header title to reorder.");
    moduleLeds_[5].button->setTooltip("turns the movement wow/flutter/drift module on or off. drag the header title to reorder.");

    tapeReelDisplay_.setTooltip("spinning reels, magnetic tape ribbon, and drive-reactive crimson head.");
    samplerLcdDisplay_.setTooltip("live post-sampler waveform lcd showing active engine, bit depth, rate, and 45->33 rpm semitone cue.");
    tubeGlowDisplay_.setTooltip("audio-reactive vacuum tube filaments pulsing with saturation drive and transients.");
    eqCurveDisplay_.setTooltip("live spectrum + interactive eq curve - drag low/mid/high up/down, and drag mid left/right to sweep frequency.");
    grMeter_.setTooltip("horizontal gain reduction meter showing live compression depth (0 to 20 db).");
    movementWaveDisplay_.setTooltip("visualizes wow, flutter, drift modulation, and vinyl/dust micro-sparkles.");
    addAndMakeVisible(tapeReelDisplay_);
    addAndMakeVisible(samplerLcdDisplay_);
    addAndMakeVisible(tubeGlowDisplay_);
    addAndMakeVisible(eqCurveDisplay_);
    addAndMakeVisible(grMeter_);
    addAndMakeVisible(movementWaveDisplay_);

    eqCurveDisplay_.onBandDragged = [this](int bandIdx, float newDb) {
        const char* id = (bandIdx == 0) ? params::kToneLowDb
                       : (bandIdx == 1) ? params::kToneMidDb
                                        : params::kToneHighDb;
        if (auto* p = processor_.getAPVTS().getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(newDb));
    };
    eqCurveDisplay_.onMidFreqDragged = [this](float newMidHz) {
        if (auto* p = processor_.getAPVTS().getParameter(params::kToneMidHz))
            p->setValueNotifyingHost(p->convertTo0to1(newMidHz));
    };

    tapePersCombo_ = makeCombo(params::kTapePersonality, { "studio tape", "vintage tape", "saturated tape" });
    tapePersCombo_.box->setTooltip("selects tape machine voicing: clean studio, warm vintage, or thick saturated tape.");

    tapeSpeedSwitch_.onValueChanged = [setChoiceParam](int idx) { setChoiceParam(params::kTapeSpeed, idx); };
    tapeSpeedSwitch_.setTooltip("sets tape speed (7.5 ips has stronger low bump and softer highs; 30 ips is cleaner).");
    addAndMakeVisible(tapeSpeedSwitch_);

    samplerModelSwitch_.onValueChanged = [setChoiceParam](int idx) { setChoiceParam(params::kSamplerModel, idx); };
    samplerModelSwitch_.setTooltip("chooses the sampler dsp engine: e-mu sp-1200, akai mpc60, or akai s950.");
    addAndMakeVisible(samplerModelSwitch_);

    samplerQuantCombo_ = makeCombo(params::kSamplerQuantMode, { "classic", "mid-rise", "dithered", "hard clip" });
    samplerQuantCombo_.box->setTooltip("selects quantization rounding style (classic, mid-rise, dithered, or hard clip).");

    samplerSnapBtn_.setTooltip("snaps bits & sample rate to the selected machine's authentic factory spec (sp-1200: 12b/26k, mpc60: 12b/40k, s950: 12b/24k).");
    samplerSnapBtn_.onClick = [this] { snapSamplerToNativeSpec(); };
    addAndMakeVisible(samplerSnapBtn_);

    spOutCombo_ = makeCombo(params::kSp1200OutMode, { "out 1-2", "out 3-6", "out 7-8" });
    spOutCombo_.box->setTooltip("sp-1200 output path: out 1-2 (ssm2044 filter), out 3-6 (static lpf), or out 7-8 (raw).");

    samplerSpecBadge_.setTooltip("active converter / analog filter architecture for the selected sampler engine.");
    addAndMakeVisible(samplerSpecBadge_);

    satModelCombo_ = makeCombo(params::kSatModel, { "tube", "transformer", "transistor", "console" });
    satModelCombo_.box->setTooltip("selects analog saturation character: tube, transformer, transistor, or console.");

    tonePlaceSwitch_.onValueChanged = [setChoiceParam](int idx) { setChoiceParam(params::kTonePlacement, idx); };
    tonePlaceSwitch_.setTooltip("places the tone filters pre-chain, split across the chain, or post-chain.");
    addAndMakeVisible(tonePlaceSwitch_);

    dynRatioCombo_ = makeCombo(params::kDynRatio, { "2:1", "4:1", "8:1", "smash" });
    dynRatioCombo_.box->setTooltip("compressor ratio: 2:1 gentle bus glue, 4:1 hip-hop punch, 8:1 tight squeeze, or 14:1 smash.");
    dynScHpfCombo_ = makeCombo(params::kDynScHpf, { "sc off", "sc 90", "sc 180" });
    dynScHpfCombo_.box->setTooltip("internal sidechain high-pass filter (off, 90 hz, 180 hz) so booming 808s don't pump your snare.");

    dynExtScBtn_.setComponentID("lightPill");
    dynExtScBtn_.setTooltip("keys the dynamics compressor from your daw's external sidechain bus (great for ducking sample loops around a kick).");
    dynExtScAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kDynExtSc, dynExtScBtn_);
    addAndMakeVisible(dynExtScBtn_);

    movNoiseFlavorCombo_ = makeCombo(params::kMovNoiseFlavor, { "tape hiss", "vinyl crackle", "crate dust", "amp hum" });
    movNoiseFlavorCombo_.box->setTooltip("selects vintage noise texture (controlled by the noise lvl fader directly below).");

    // Module rotary knobs with disciplined 60/30/10 hierarchy
    // tape [0..5] + horizontal tapeMixFader_
    makeKnob(params::kTapeBias, "bias", "pad", true).slider->setTooltip("shifts magnetic bias to balance headroom, warmth, and even harmonics.");
    makeKnob(params::kTapeDrive, "drive", "charcoal", false).slider->setTooltip("analog tape input drive gain (-6.0 to +24.0 db, with automatic level compensation).");
    makeKnob(params::kTapeLowEmph, "low", "pad", false).slider->setTooltip("controls analog tape head-bump low-frequency weight.");
    makeKnob(params::kTapeHighEmph, "high", "cream", true).slider->setTooltip("adjusts high-frequency sheen vs gentle high-end roll-off.");
    makeKnob(params::kTapeHarmonics, "harm", "pad", false).slider->setTooltip("controls the richness of tape-generated harmonic overtones.");
    makeKnob(params::kTapeComp, "comp", "pad", false).slider->setTooltip("adds smooth magnetic tape transient rounding and compression.");
    tapeMixFader_ = makeHorizontalMixFader(params::kTapeMix, "tape mix", "parallel dry/wet blend for the tape module.");

    // sampler [6..10]
    makeKnob(params::kSamplerBitDepth, "bits", "charcoal", false, true).slider->setTooltip("sets converter bit depth (lower bits add crunch, noise floor, and grit).");
    makeKnob(params::kSamplerRateHz, "rate", "charcoal", false, true).slider->setTooltip("sets internal sampling rate (lower rates narrow bandwidth and add aliasing).");
    makeKnob(params::kSamplerRecon, "recon", "pad", false).slider->setTooltip("controls the analog reconstruction filter smoothness (lower = rawer ringing).");
    makeKnob(params::kSamplerAlias, "alias", "pad", false).slider->setTooltip("blends in authentic clock aliasing and foldover shimmer.");
    makeKnob(params::kSamplerResample, "resmpl", "pad", false).slider->setTooltip("45->33 rpm pitch-down artifact (-0 to -12 st clock/filter crunch without changing track pitch).");

    // saturation [11..14] + horizontal satMixFader_
    makeKnob(params::kSatDrive, "drive", "charcoal", false).slider->setTooltip("analog input drive gain (-6.0 to +24.0 db, with balanced harmonic output compensation).");
    makeKnob(params::kSatCharacter, "char", "charcoal", false).slider->setTooltip("shapes tone and harmonic bite specific to the selected circuit model.");
    makeKnob(params::kSatEven, "even", "pad", false).slider->setTooltip("boosts even-order harmonics for warm, syrupy, tubey thickness.");
    makeKnob(params::kSatOdd, "odd", "pad", false).slider->setTooltip("boosts odd-order harmonics for punch, grit, and aggressive edge.");
    satMixFader_ = makeHorizontalMixFader(params::kSatMix, "sat mix", "parallel dry/wet blend for the saturation module.");

    // tone [15..23]
    makeKnob(params::kToneLowDb, "low", "pad", true).slider->setTooltip("low-band shelving eq gain (-12 to +12 db).");
    makeKnob(params::kToneMidDb, "mid", "pad", true).slider->setTooltip("mid-band peaking eq gain (-12 to +12 db).");
    makeKnob(params::kToneHighDb, "high", "cream", true).slider->setTooltip("high-band shelving eq gain (-12 to +12 db).");
    makeKnob(params::kToneHpfHz, "hpf", "charcoal", false).slider->setTooltip("high-pass filter cutoff (20 hz to 2 khz) to clear rumble and low-end mud.");
    makeKnob(params::kToneLpfHz, "lpf", "charcoal", false).slider->setTooltip("low-pass filter cutoff (200 hz to 20 khz) for warm roll-off or bass isolation.");
    makeKnob(params::kToneLpfRes, "res", "pad", false).slider->setTooltip("lpf resonance (q): adds classic mpc/s950 resonant low-pass bump around cutoff.");
    makeKnob(params::kToneMidHz, "mid hz", "pad", false).slider->setTooltip("sweepable mid frequency (200 hz to 4.5 khz) - also draggable horizontally on the lcd.");
    makeKnob(params::kToneLowEmph, "lo emph", "pad", false).slider->setTooltip("adds extra resonant low-frequency vintage weight around 65 hz.");
    makeKnob(params::kToneHfSoften, "hf soft", "pad", false).slider->setTooltip("gently rounds off harsh digital highs without sounding muffled.");

    // dynamics [24..27] + horizontal dynMixFader_
    makeKnob(params::kDynComp, "comp", "charcoal", false).slider->setTooltip("lowers threshold (-2 to -34 db) independently of ratio for punchy glue.");
    makeKnob(params::kDynAttackMs, "attack", "pad", false, true).slider->setTooltip("how fast compression catches transients (slower lets drums snap).");
    makeKnob(params::kDynReleaseMs, "release", "pad", false, true).slider->setTooltip("how fast compression recovers between hits.");
    makeKnob(params::kDynDensity, "density", "pad", false).slider->setTooltip("adds soft upward body and thick harmonic glue.");
    dynMixFader_ = makeHorizontalMixFader(params::kDynMix, "dyn mix", "parallel dry/wet blend for new york-style drum compression.");

    // movement [28..32] + grouped Noise fader + SeedRerollControl
    makeKnob(params::kMovWow, "wow", "charcoal", false).slider->setTooltip("slow, nostalgic turntable/tape pitch drift (phase-aligned for clean parallel mix).");
    makeKnob(params::kMovFlutter, "flut", "pad", false).slider->setTooltip("faster mechanical tape capstan pitch wobble.");
    makeKnob(params::kMovDrift, "drift", "pad", false).slider->setTooltip("subtle, irregular slow analog pitch wandering.");
    makeKnob(params::kMovClockInstab, "jitter", "pad", false).slider->setTooltip("adds subtle clock instability to the sampler engine when active.");
    makeKnob(params::kMovWidth, "width", "pad", true).slider->setTooltip("stereo image width (0.50 keeps wobble mono-tight for hip-hop samples).");
    movNoiseFader_ = makeHorizontalMixFader(params::kMovNoise, "noise lvl",
                                            "controls the level of the selected noise texture above (auto-ducks softly during silence).");

    movSeedLabel_.setJustificationType(juce::Justification::centredLeft);
    movSeedLabel_.setColour(juce::Label::textColourId, ui::Palette::kInkSub);
    movSeedLabel_.setFont(ui::makeRetroFont(7.9f, true));
    addAndMakeVisible(movSeedLabel_);

    movSeedControl_.onChanged = [this](int newSeed) {
        if (auto* p = processor_.getAPVTS().getParameter(params::kMovSeed))
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(newSeed)));
    };
    movSeedControl_.setTooltip("repeatable drift/jitter randomization seed. click the refresh button to roll a fresh seed, drag the number, or double-click to reset to 1987.");
    addAndMakeVisible(movSeedControl_);

    // Overlays
    presetOverlay_ = std::make_unique<ui::PresetBrowserOverlay>(processor_.getPresetManager());
    presetOverlay_->onPresetLoaded = [this] { updatePresetLabel(); };
    presetOverlay_->onCloseRequested = [this] { togglePresetBrowser(false); };
    addChildComponent(*presetOverlay_);

    saveOverlay_ = std::make_unique<ui::SavePresetOverlay>();
    saveOverlay_->onSaveConfirmed = [this](const juce::String& name, const juce::String& cat) {
        processor_.getPresetManager().saveUserPreset(name, cat);
        updatePresetLabel();
        if (presetOverlay_) presetOverlay_->refreshList();
        toggleSaveOverlay(false);
    };
    saveOverlay_->onCloseRequested = [this] { toggleSaveOverlay(false); };
    addChildComponent(*saveOverlay_);

    aboutOverlay_ = std::make_unique<ui::AboutOverlay>();
    aboutOverlay_->onCloseRequested = [this] { toggleAboutOverlay(false); };
    addChildComponent(*aboutOverlay_);

    displayedOrder_ = processor_.getModuleOrder();
    updatePresetLabel();
    updateUndoRedoButtons();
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
                                                                                     const juce::String& knobStyle,
                                                                                     bool bipolar,
                                                                                     bool showTextBox)
{
    auto k = std::make_unique<MiniKnob>();
    k->slider = std::make_unique<juce::Slider>();
    addAndMakeVisible(*k->slider);
    configureKnobBehavior(*k->slider, knobStyle, bipolar, showTextBox);
    k->slider->setPopupDisplayEnabled(true, false, this);
    if (auto* p = processor_.getAPVTS().getParameter(paramId))
        k->slider->setDoubleClickReturnValue(true, static_cast<double>(p->convertFrom0to1(p->getDefaultValue())));

    k->label = std::make_unique<juce::Label>(juce::String(), title);
    k->label->setJustificationType(juce::Justification::centred);
    k->label->setColour(juce::Label::textColourId,
                        knobStyle == "charcoal" ? ui::Palette::kInkDark : ui::Palette::kInkSub);
    k->label->setFont(ui::makeRetroFont(knobStyle == "charcoal" ? 8.1f : 7.8f, true));
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor_.getAPVTS(), paramId, *k->slider);

    addAndMakeVisible(*k->slider);
    addAndMakeVisible(*k->label);
    moduleKnobs_.push_back(std::move(k));
    return *moduleKnobs_.back();
}

CratewarmerAudioProcessorEditor::HorizontalMixFader CratewarmerAudioProcessorEditor::makeHorizontalMixFader(
    const char* paramId, const juce::String& title, const juce::String& tip)
{
    HorizontalMixFader f;
    f.slider = std::make_unique<juce::Slider>();
    f.slider->setSliderStyle(juce::Slider::LinearHorizontal);
    f.slider->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    f.slider->setPopupDisplayEnabled(true, false, this);
    f.slider->setTooltip(tip);
    if (auto* p = processor_.getAPVTS().getParameter(paramId))
        f.slider->setDoubleClickReturnValue(true, static_cast<double>(p->convertFrom0to1(p->getDefaultValue())));

    f.nameLabel = std::make_unique<juce::Label>(juce::String(), title);
    f.nameLabel->setJustificationType(juce::Justification::centredLeft);
    f.nameLabel->setColour(juce::Label::textColourId, ui::Palette::kInkSub);
    f.nameLabel->setFont(ui::makeRetroFont(7.7f, true));

    f.pctLabel = std::make_unique<juce::Label>(juce::String(), "0%");
    f.pctLabel->setJustificationType(juce::Justification::centredRight);
    f.pctLabel->setColour(juce::Label::textColourId, ui::Palette::kInkDark);
    f.pctLabel->setFont(ui::makeRetroFont(7.7f, true));

    f.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor_.getAPVTS(), paramId, *f.slider);

    addAndMakeVisible(*f.slider);
    addAndMakeVisible(*f.nameLabel);
    addAndMakeVisible(*f.pctLabel);
    return f;
}

CratewarmerAudioProcessorEditor::ComboItem CratewarmerAudioProcessorEditor::makeCombo(const char* paramId,
                                                                                      const juce::StringArray& items)
{
    ComboItem item;
    item.box = std::make_unique<juce::ComboBox>();
    for (int i = 0; i < items.size(); ++i)
        item.box->addItem(items[i], i + 1);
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

void CratewarmerAudioProcessorEditor::placeKnob(MiniKnob& k, int x, int y, int w, int h, int knobHeightOverride)
{
    if (k.label->getText().isEmpty())
    {
        k.slider->setBounds(x, y, w, h);
    }
    else
    {
        k.label->setBounds(x, y, w, 12);
        const int sh = (knobHeightOverride > 0) ? knobHeightOverride : (h - 11);
        k.slider->setBounds(x, y + 11, w, sh);
    }
}

void CratewarmerAudioProcessorEditor::placeHorizontalFader(HorizontalMixFader& f, int x, int y, int w)
{
    f.nameLabel->setBounds(x, y, w - 38, 11);
    f.pctLabel->setBounds(x + w - 38, y, 38, 11);
    f.slider->setBounds(x - 3, y + 12, w + 6, 17);
}

void CratewarmerAudioProcessorEditor::updatePresetLabel()
{
    processor_.syncCustomOrderFromTree();
    processor_.syncHostLatency();
    presetDisplayBtn_.setButtonText(processor_.getPresetManager().getCurrentName().toLowerCase());
}

void CratewarmerAudioProcessorEditor::updateUndoRedoButtons()
{
    const bool canUndo = processor_.getUndoManager().canUndo();
    const bool canRedo = processor_.getUndoManager().canRedo();
    undoBtn_.setEnabled(canUndo);
    redoBtn_.setEnabled(canRedo);
    undoBtn_.setAlpha(canUndo ? 1.0f : 0.40f);
    redoBtn_.setAlpha(canRedo ? 1.0f : 0.40f);
}

void CratewarmerAudioProcessorEditor::snapSamplerToNativeSpec()
{
    auto& apvts = processor_.getAPVTS();
    const int model = juce::jlimit(
        0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSamplerModel)->load())));
    const float targetRate = (model == 0) ? 26040.0f : (model == 1 ? 40000.0f : 24000.0f);
    const float targetRecon = (model == 0) ? 0.60f : (model == 1 ? 0.85f : 0.80f);

    processor_.getUndoManager().beginNewTransaction("Snap Sampler Native Spec");
    if (auto* p = apvts.getParameter(params::kSamplerBitDepth))
        p->setValueNotifyingHost(p->convertTo0to1(12.0f));
    if (auto* p = apvts.getParameter(params::kSamplerRateHz))
        p->setValueNotifyingHost(p->convertTo0to1(targetRate));
    if (auto* p = apvts.getParameter(params::kSamplerRecon))
        p->setValueNotifyingHost(p->convertTo0to1(targetRecon));
}

void CratewarmerAudioProcessorEditor::cycleVuCalibration()
{
    vuRefMode_ = (vuRefMode_ + 1) % 3;
    const float refDb = (vuRefMode_ == 0) ? -18.0f : (vuRefMode_ == 1 ? -14.0f : -12.0f);
    vuL_.setReferenceDb(refDb);
    vuR_.setReferenceDb(refDb);
}

void CratewarmerAudioProcessorEditor::togglePresetBrowser(bool show)
{
    if (!presetOverlay_)
        return;
    if (show)
    {
        if (aboutOverlay_) aboutOverlay_->setVisible(false);
        if (saveOverlay_) saveOverlay_->setVisible(false);
        presetOverlay_->refreshList();
        presetOverlay_->setBounds(getLocalBounds());
        presetOverlay_->toFront(true);
    }
    presetOverlay_->setVisible(show);
}

void CratewarmerAudioProcessorEditor::toggleSaveOverlay(bool show)
{
    if (!saveOverlay_)
        return;
    if (show)
    {
        if (presetOverlay_) presetOverlay_->setVisible(false);
        if (aboutOverlay_) aboutOverlay_->setVisible(false);
        saveOverlay_->setBounds(getLocalBounds());
        saveOverlay_->openWithDefaultName(processor_.getPresetManager().getCurrentName().toLowerCase() + " custom");
        saveOverlay_->toFront(true);
    }
    saveOverlay_->setVisible(show);
}

void CratewarmerAudioProcessorEditor::toggleAboutOverlay(bool show)
{
    if (!aboutOverlay_)
        return;
    if (show)
    {
        if (presetOverlay_) presetOverlay_->setVisible(false);
        if (saveOverlay_) saveOverlay_->setVisible(false);
        aboutOverlay_->setBounds(getLocalBounds());
        aboutOverlay_->toFront(true);
    }
    aboutOverlay_->setVisible(show);
}

bool CratewarmerAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown())
    {
        if (key.getTextCharacter() == 'z' || key.getTextCharacter() == 'Z')
        {
            if (key.getModifiers().isShiftDown())
                processor_.getUndoManager().redo();
            else
                processor_.getUndoManager().undo();
            updateUndoRedoButtons();
            return true;
        }
    }
    return false;
}

int CratewarmerAudioProcessorEditor::hitTestModuleHeaderSlot(juce::Point<float> pos) const noexcept
{
    if ((presetOverlay_ && presetOverlay_->isVisible())
        || (saveOverlay_ && saveOverlay_->isVisible())
        || (aboutOverlay_ && aboutOverlay_->isVisible()))
        return -1;

    for (int slot = 0; slot < 6; ++slot)
    {
        const auto& b = slotBounds_[static_cast<size_t>(slot)];
        const juce::Rectangle<float> headerZone(b.getX() + 28.0f, b.getY(), b.getWidth() - 28.0f, 30.0f);
        if (headerZone.contains(pos))
            return slot;
    }
    return -1;
}

void CratewarmerAudioProcessorEditor::mouseMove(const juce::MouseEvent& e)
{
    const int slot = hitTestModuleHeaderSlot(e.position);
    setMouseCursor(slot >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void CratewarmerAudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    const int slot = hitTestModuleHeaderSlot(e.position);
    if (slot >= 0)
    {
        dragSourceSlot_ = slot;
        dragTargetSlot_ = slot;
        dragStartX_ = e.position.x;
        dragCurrentX_ = e.position.x;
        dragActive_ = false;
    }
}

void CratewarmerAudioProcessorEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (dragSourceSlot_ < 0)
        return;

    dragCurrentX_ = e.position.x;
    if (!dragActive_ && std::abs(dragCurrentX_ - dragStartX_) > 6.0f)
        dragActive_ = true;

    if (dragActive_)
    {
        const float colStride = slotBounds_[1].getX() - slotBounds_[0].getX();
        const float relX = dragCurrentX_ - slotBounds_[0].getX();
        const int target = juce::jlimit(0, 5, static_cast<int>(std::floor(relX / std::max(1.0f, colStride))));
        if (target != dragTargetSlot_)
            dragTargetSlot_ = target;
        repaint();
    }
}

void CratewarmerAudioProcessorEditor::mouseUp(const juce::MouseEvent&)
{
    if (dragActive_ && dragSourceSlot_ >= 0 && dragTargetSlot_ >= 0 && dragTargetSlot_ != dragSourceSlot_)
    {
        std::vector<int> list(displayedOrder_.begin(), displayedOrder_.end());
        const int movedMod = list[static_cast<size_t>(dragSourceSlot_)];
        list.erase(list.begin() + dragSourceSlot_);
        list.insert(list.begin() + dragTargetSlot_, movedMod);

        std::array<int, 6> reordered{};
        for (size_t i = 0; i < 6; ++i)
            reordered[i] = list[i];

        processor_.setCustomModuleOrder(reordered);
        displayedOrder_ = processor_.getModuleOrder();
        layoutModuleBays();
    }

    dragSourceSlot_ = -1;
    dragTargetSlot_ = -1;
    dragActive_ = false;
    repaint();
}

void CratewarmerAudioProcessorEditor::timerCallback()
{
    const auto meters = processor_.getMeters();
    vuL_.setLevel(meters.rmsL);
    vuR_.setLevel(meters.rmsR);
    ledMeter_.setLevels(meters.peakL, meters.peakR, meters.rmsL, meters.rmsR, meters.clipAmount);

    const auto& apvts = processor_.getAPVTS();
    const int autoGainMode = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kAutoGain)->load())));
    const bool softClipOn = apvts.getRawParameterValue(params::kSoftClip)->load() >= 0.5f;
    outputTelemetry_.setTelemetry(std::max(meters.peakL, meters.peakR),
                                  std::sqrt(0.5f * (meters.rmsL * meters.rmsL + meters.rmsR * meters.rmsR)),
                                  meters.autoGainDb,
                                  meters.clipAmount,
                                  autoGainMode,
                                  softClipOn);

    // Sync segmented switches & custom controls from live APVTS
    slotSwitch_.setSelectedValue(processor_.isSlotBActive() ? 1 : 0);
    hqSwitch_.setSelectedValue(juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kHqMode)->load()))));
    autoGainSwitch_.setSelectedValue(autoGainMode);
    stereoSwitch_.setSelectedValue(juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kStereoMode)->load()))));

    // Context-aware FX Time Bay (Free rotary ms knob vs Synced musical division combo)
    const int fxSyncIdx = juce::jlimit(0, 5, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kFxSync)->load())));
    const bool isFxSynced = (fxSyncIdx > 0);
    fxSyncToggle_.setSelectedValue(isFxSynced ? 1 : 0);
    fxFreeMsSlider_.setVisible(!isFxSynced);
    fxDivCombo_.setVisible(isFxSynced);
    if (isFxSynced)
    {
        lastSyncDiv_ = fxSyncIdx;
        if (fxDivCombo_.getSelectedId() != fxSyncIdx)
            fxDivCombo_.setSelectedId(fxSyncIdx, juce::dontSendNotification);
    }

    const int pitchMode = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kPitchMode)->load())));
    pitchModeSwitch_.setSelectedValue(pitchMode);
    pitchSemiStepper_.setSemitones(static_cast<int>(std::lround(apvts.getRawParameterValue(params::kPitchSemitones)->load())));

    const int tapeSpeedIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTapeSpeed)->load())));
    tapeSpeedSwitch_.setSelectedValue(tapeSpeedIdx);

    const int smplIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSamplerModel)->load())));
    samplerModelSwitch_.setSelectedValue(smplIdx);

    const int tonePlaceIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTonePlacement)->load())));
    tonePlaceSwitch_.setSelectedValue(tonePlaceIdx);

    movSeedControl_.setSeed(static_cast<int>(std::lround(apvts.getRawParameterValue(params::kMovSeed)->load())));

    auto updateFaderPct = [&](HorizontalMixFader& f, const char* id) {
        const int pct = static_cast<int>(std::lround(apvts.getRawParameterValue(id)->load() * 100.0f));
        const juce::String txt = juce::String(pct) + "%";
        if (f.pctLabel->getText() != txt)
            f.pctLabel->setText(txt, juce::dontSendNotification);
    };
    updateFaderPct(tapeMixFader_, params::kTapeMix);
    updateFaderPct(satMixFader_, params::kSatMix);
    updateFaderPct(dynMixFader_, params::kDynMix);
    updateFaderPct(movNoiseFader_, params::kMovNoise);

    updateUndoRedoButtons();
    processor_.syncHostLatency();

    if (!dragActive_)
    {
        const auto liveOrder = processor_.getModuleOrder();
        if (liveOrder != displayedOrder_)
        {
            displayedOrder_ = liveOrder;
            layoutModuleBays();
            repaint();
        }
    }

    const bool bypassed = apvts.getRawParameterValue(params::kBypass)->load() >= 0.5f;
    const bool newPitchEnabled = !bypassed && apvts.getRawParameterValue(params::kPitchEnabled)->load() >= 0.5f;
    const std::array<bool, 6> newEnabled{
        !bypassed && apvts.getRawParameterValue(params::kTapeEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kSamplerEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kSatEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kToneEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kDynEnabled)->load() >= 0.5f,
        !bypassed && apvts.getRawParameterValue(params::kMovEnabled)->load() >= 0.5f
    };

    if (newEnabled != moduleEnabledState_ || newPitchEnabled != pitchEnabledState_)
    {
        moduleEnabledState_ = newEnabled;
        pitchEnabledState_ = newPitchEnabled;
        repaint();
    }

    // Update Pitch & Tune strip controls & LCD telemetry
    const float pitchAlpha = pitchEnabledState_ ? 1.0f : 0.40f;
    const float tuneAlpha = (pitchEnabledState_ && pitchMode == 2) ? 1.0f : 0.36f;
    pitchModeSwitch_.setAlpha(pitchAlpha);
    pitchSemiStepper_.setAlpha(pitchAlpha);
    pitchKeyCombo_.box->setAlpha(tuneAlpha);
    pitchScaleCombo_.box->setAlpha(tuneAlpha);
    pitchKeyCombo_.box->setEnabled(pitchMode == 2);
    pitchScaleCombo_.box->setEnabled(pitchMode == 2);
    for (size_t i = 0; i < pitchKnobs_.size(); ++i)
    {
        const float a = (i == 2) ? tuneAlpha : pitchAlpha;
        pitchKnobs_[i]->slider->setAlpha(a);
        pitchKnobs_[i]->label->setAlpha(a);
    }

    const auto ptTel = processor_.getPitchTelemetry();
    pitchTunerDisplay_.setState(pitchEnabledState_,
                                pitchMode,
                                apvts.getRawParameterValue(params::kPitchSemitones)->load(),
                                apvts.getRawParameterValue(params::kPitchCents)->load(),
                                apvts.getRawParameterValue(params::kPitchFormant)->load(),
                                ptTel.detectedKey,
                                ptTel.detectedMinor,
                                ptTel.tuneInMidi,
                                ptTel.tuneOutMidi,
                                ptTel.tuneCentsErr);

    auto setGroupAlpha = [&](size_t first, size_t count, bool on) {
        const float a = on ? 1.0f : 0.38f;
        for (size_t i = first; i < first + count && i < moduleKnobs_.size(); ++i)
        {
            moduleKnobs_[i]->slider->setAlpha(a);
            moduleKnobs_[i]->label->setAlpha(a);
        }
    };
    setGroupAlpha(0, 6, moduleEnabledState_[0]);
    setGroupAlpha(6, 5, moduleEnabledState_[1]);
    setGroupAlpha(11, 4, moduleEnabledState_[2]);
    setGroupAlpha(15, 9, moduleEnabledState_[3]);
    setGroupAlpha(24, 4, moduleEnabledState_[4]);
    setGroupAlpha(28, 5, moduleEnabledState_[5]);

    auto setFaderAlpha = [](HorizontalMixFader& f, bool on) {
        const float a = on ? 1.0f : 0.38f;
        f.slider->setAlpha(a);
        f.nameLabel->setAlpha(a);
        f.pctLabel->setAlpha(a);
    };
    setFaderAlpha(tapeMixFader_, moduleEnabledState_[0]);
    setFaderAlpha(satMixFader_, moduleEnabledState_[2]);
    setFaderAlpha(dynMixFader_, moduleEnabledState_[4]);
    setFaderAlpha(movNoiseFader_, moduleEnabledState_[5]);

    tapePersCombo_.box->setAlpha(moduleEnabledState_[0] ? 1.0f : 0.38f);
    tapeSpeedSwitch_.setAlpha(moduleEnabledState_[0] ? 1.0f : 0.38f);

    const float smplAlpha = moduleEnabledState_[1] ? 1.0f : 0.38f;
    samplerModelSwitch_.setAlpha(smplAlpha);
    samplerQuantCombo_.box->setAlpha(smplAlpha);
    samplerSnapBtn_.setAlpha(smplAlpha);
    spOutCombo_.box->setAlpha(smplAlpha);
    samplerSpecBadge_.setAlpha(smplAlpha);

    const bool isSp1200 = (smplIdx == 0);
    spOutCombo_.box->setVisible(isSp1200);
    samplerSpecBadge_.setVisible(!isSp1200);
    if (!isSp1200)
        samplerSpecBadge_.setText(smplIdx == 1 ? "l4003 12-bit compander" : "mf6-50 6-pole filter");

    satModelCombo_.box->setAlpha(moduleEnabledState_[2] ? 1.0f : 0.38f);
    tonePlaceSwitch_.setAlpha(moduleEnabledState_[3] ? 1.0f : 0.38f);

    const float dynAlpha = moduleEnabledState_[4] ? 1.0f : 0.38f;
    dynRatioCombo_.box->setAlpha(dynAlpha);
    dynScHpfCombo_.box->setAlpha(dynAlpha);
    dynExtScBtn_.setAlpha(dynAlpha);

    const float movAlpha = moduleEnabledState_[5] ? 1.0f : 0.38f;
    movNoiseFlavorCombo_.box->setAlpha(movAlpha);
    movSeedLabel_.setAlpha(movAlpha);
    movSeedControl_.setAlpha(movAlpha);

    const float reelSpeed = (tapeSpeedIdx == 0) ? 0.65f : (tapeSpeedIdx == 2 ? 1.65f : 1.0f);
    tapeReelDisplay_.advance(meters.peakL + meters.peakR > 0.004f,
                             reelSpeed,
                             meters.tapeLevel,
                             apvts.getRawParameterValue(params::kTapeDrive)->load(),
                             moduleEnabledState_[0]);

    processor_.copySamplerWaveform(samplerWaveScratch_);
    const char* smplNames[] = { "sp-1200", "mpc60", "s950" };
    samplerLcdDisplay_.setState(smplNames[smplIdx],
                                apvts.getRawParameterValue(params::kSamplerBitDepth)->load(),
                                apvts.getRawParameterValue(params::kSamplerRateHz)->load() / 1000.0f,
                                apvts.getRawParameterValue(params::kSamplerResample)->load(),
                                moduleEnabledState_[1],
                                samplerWaveScratch_);

    tubeGlowDisplay_.setState(apvts.getRawParameterValue(params::kSatDrive)->load(),
                              static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSatModel)->load())),
                              meters.satLevel,
                              moduleEnabledState_[2]);

    processor_.copyToneSpectrumBuffer(toneSpecScratch_);
    eqCurveDisplay_.updateSpectrum(toneSpecScratch_, std::max(8000.0, processor_.getSampleRate()));
    eqCurveDisplay_.setState(apvts.getRawParameterValue(params::kToneLowDb)->load(),
                             apvts.getRawParameterValue(params::kToneMidDb)->load(),
                             apvts.getRawParameterValue(params::kToneMidHz)->load(),
                             apvts.getRawParameterValue(params::kToneHighDb)->load(),
                             apvts.getRawParameterValue(params::kToneHpfHz)->load(),
                             apvts.getRawParameterValue(params::kToneLpfHz)->load(),
                             apvts.getRawParameterValue(params::kToneLpfRes)->load(),
                             moduleEnabledState_[3]);

    grMeter_.setState(meters.grDb, moduleEnabledState_[4]);

    movementWaveDisplay_.advance(apvts.getRawParameterValue(params::kMovWow)->load(),
                                 apvts.getRawParameterValue(params::kMovFlutter)->load(),
                                 apvts.getRawParameterValue(params::kMovDrift)->load(),
                                 apvts.getRawParameterValue(params::kMovWidth)->load(),
                                 meters.dustSparkle,
                                 moduleEnabledState_[5]);
}

void CratewarmerAudioProcessorEditor::paint(juce::Graphics& g)
{
    const int w = getWidth();
    const int h = getHeight();

    // 100% Vector Retina Matte MPC60 II Stone-Grey Chassis (zero low-res raster blur!)
    juce::ColourGradient chassisGrad(ui::Palette::kChassisTop, 0.0f, 0.0f,
                                     ui::Palette::kChassisBot, 0.0f, static_cast<float>(h), false);
    g.setGradientFill(chassisGrad);
    g.fillAll();

    // 1. 3-Zone Dark Charcoal Top Bar with 2px Akai Crimson Stripe
    const auto topBar = juce::Rectangle<float>(10.0f, 8.0f, static_cast<float>(w - 20), 44.0f);
    ui::drawDarkBand(g, topBar, 4.0f, true);

    g.setColour(ui::Palette::kWordmarkLight);
    g.setFont(ui::makeWordmarkFont(20.5f));
    g.drawText("CRATEWARMER", 26, 15, 200, 28, juce::Justification::centredLeft, false);

    g.setColour(ui::Palette::kDarkDivider);
    g.drawVerticalLine(224, 17.0f, 41.0f);
    g.drawVerticalLine(694, 17.0f, 41.0f);

    g.setColour(juce::Colour(0xff8e9398));
    g.setFont(ui::makeRetroFont(8.0f, true));
    g.drawText("hq", 790, 21, 18, 16, juce::Justification::centredRight, false);

    // 2. Pre-chain Pitch / Tune 1U Strip
    ui::drawMpcPanel(g, pitchStripBounds_, 4.0f, !pitchEnabledState_);

    g.setColour(pitchEnabledState_ ? ui::Palette::kInkDark : ui::Palette::kInkMuted);
    g.setFont(ui::makeRetroFont(11.0f, true));
    g.drawText("pitch / tune", 44, static_cast<int>(pitchStripBounds_.getY()) + 11, 96, 15,
               juce::Justification::centredLeft, false);
    g.setColour(ui::Palette::kInkMuted);
    g.setFont(ui::makeRetroFont(7.9f, true));
    g.drawText("pre-chain", 44, static_cast<int>(pitchStripBounds_.getY()) + 29, 96, 12,
               juce::Justification::centredLeft, false);

    g.setColour(pitchEnabledState_ ? ui::Palette::kInkSub : ui::Palette::kInkMuted);
    g.setFont(ui::makeRetroFont(7.7f, true));
    g.drawText("mode", 334, static_cast<int>(pitchStripBounds_.getY()) + 6, 136, 11, juce::Justification::centred, false);
    g.drawText("semitones", 480, static_cast<int>(pitchStripBounds_.getY()) + 6, 96, 11, juce::Justification::centred, false);

    const int pitchMode = juce::jlimit(
        0, 2, static_cast<int>(std::lround(processor_.getAPVTS().getRawParameterValue(params::kPitchMode)->load())));
    const bool tuneActive = (pitchEnabledState_ && pitchMode == 2);

    g.setColour(tuneActive ? juce::Colour(0xffcecac0) : juce::Colour(0xffc9c5bb));
    g.fillRoundedRectangle(autoTuneBoxBounds_, 3.5f);
    g.setColour(tuneActive ? ui::Palette::kPanelBorder : juce::Colour(0xffb0aca2));
    g.drawRoundedRectangle(autoTuneBoxBounds_.reduced(0.5f), 3.5f, 1.0f);

    g.setColour(tuneActive ? ui::Palette::kInkDark : ui::Palette::kInkMuted);
    g.setFont(ui::makeRetroFont(7.3f, true));
    g.drawText("auto-tune (tune mode)",
               static_cast<int>(autoTuneBoxBounds_.getX()) + 8,
               static_cast<int>(autoTuneBoxBounds_.getY()) + 3,
               150, 11, juce::Justification::centredLeft, false);
    g.setFont(ui::makeRetroFont(7.7f, true));
    g.drawText("retune",
               static_cast<int>(autoTuneBoxBounds_.getX()) + 150,
               static_cast<int>(autoTuneBoxBounds_.getY()) + 20,
               44, 14, juce::Justification::centredRight, false);

    // Muted non-clickable technical status readout (never crimson so it never looks like a button!)
    const juce::String statusTxt = !pitchEnabledState_ ? "0% cpu off"
                                 : (pitchMode == 2 ? "mono | 40ms"
                                    : (pitchMode == 1 ? "poly | 42ms" : "poly | 40ms"));
    g.setColour(ui::Palette::kInkMuted);
    g.setFont(ui::makeRetroFont(7.8f, false));
    g.drawText(statusTxt, 1012, static_cast<int>(pitchStripBounds_.getY()) + 18, 88, 22,
               juce::Justification::centredRight, false);

    // 3. 6 Draggable Module Bays arranged left -> right in live signal order
    for (size_t slot = 0; slot < 6; ++slot)
    {
        const int modId = displayedOrder_[slot];
        const auto& mb = slotBounds_[slot];
        const bool isOn = moduleEnabledState_[static_cast<size_t>(modId)];

        ui::drawMpcPanel(g, mb, 4.0f, !isOn);

        g.setColour(isOn ? ui::Palette::kInkDark : ui::Palette::kInkMuted);
        g.setFont(ui::makeRetroFont(11.3f, true));
        g.drawText(kModuleTitles[modId],
                   static_cast<int>(mb.getX() + 30.0f),
                   static_cast<int>(mb.getY() + 6.0f),
                   static_cast<int>(mb.getWidth() - 50.0f),
                   20, juce::Justification::centredLeft, false);

        drawGripDots(g, mb.getRight() - 16.0f, mb.getY() + 10.0f,
                     isOn ? juce::Colour(0xff8b8880) : juce::Colour(0x668b8880));

        g.setColour(ui::Palette::kDivider);
        g.drawHorizontalLine(static_cast<int>(mb.getY() + 30.0f),
                             mb.getX() + 10.0f,
                             mb.getRight() - 10.0f);

        // Framed Noise sub-box inside Movement bay so flavor dropdown + noise level fader visually belong together
        if (modId == 5 && !movNoiseBoxBounds_.isEmpty())
        {
            g.setColour(isOn ? juce::Colour(0xffcac6bc) : juce::Colour(0xffc3bfb5));
            g.fillRoundedRectangle(movNoiseBoxBounds_, 3.5f);
            g.setColour(isOn ? ui::Palette::kPanelBorder : ui::Palette::kPanelBorderDim);
            g.drawRoundedRectangle(movNoiseBoxBounds_.reduced(0.5f), 3.5f, 1.0f);
        }

        if (slot < 5)
        {
            const int nextMod = displayedOrder_[slot + 1];
            const bool activeFlow = isOn || moduleEnabledState_[static_cast<size_t>(nextMod)];
            const float x0 = mb.getRight() + 1.5f;
            const float x1 = slotBounds_[slot + 1].getX() - 1.5f;
            g.setColour(activeFlow ? ui::Palette::kCrimson : juce::Colour(0xff928e84));
            g.drawArrow(juce::Line<float>(x0, mb.getY() + 16.0f, x1, mb.getY() + 16.0f), 1.35f, 4.2f, 3.6f);
        }
    }

    // 4. Master / Post-Chain & Metering Deck (100% Crisp Vector Retina!)
    ui::drawMpcPanel(g, masterDeckBounds_, 4.0f, false);

    const float dotCx = 25.0f;
    const float dotCy = masterDeckBounds_.getY() + 13.0f;
    g.setColour(ui::Palette::kCrimsonBright.withAlpha(0.32f));
    g.fillEllipse(dotCx - 4.8f, dotCy - 4.8f, 9.6f, 9.6f);
    g.setColour(ui::Palette::kCrimsonBright);
    g.fillEllipse(dotCx - 2.8f, dotCy - 2.8f, 5.6f, 5.6f);

    g.setColour(ui::Palette::kInkDark);
    g.setFont(ui::makeRetroFont(8.8f, true));
    g.drawText("master / post-chain", 34, static_cast<int>(masterDeckBounds_.getY()) + 6,
               150, 14, juce::Justification::centredLeft, false);

    const auto texBounds = topSliders_[0]->getBounds();
    g.setColour(ui::Palette::kCrimson);
    g.setFont(ui::makeRetroFont(8.0f, true));
    g.drawText("vintage", texBounds.getCentreX() - 28, texBounds.getY() - 9, 56, 11, juce::Justification::centred, false);
    g.setColour(ui::Palette::kInkSub);
    g.drawText("warm", texBounds.getX() - 16, texBounds.getBottom() - 14, 38, 12, juce::Justification::centred, false);
    g.drawText("grit", texBounds.getRight() - 22, texBounds.getBottom() - 14, 38, 12, juce::Justification::centred, false);

    g.setColour(ui::Palette::kDivider);
    g.drawVerticalLine(153, masterDeckBounds_.getY() + 12.0f, masterDeckBounds_.getBottom() - 12.0f);

    // Recessed Dark Charcoal FX Island with clean hairlines (NO ugly helper text!)
    ui::drawDarkBand(g, fxDeckBounds_, 4.0f, false);
    g.setColour(juce::Colour(0xff3e4347));
    // Vertical hairline separating FX Timing bay from Ghost/Warp
    g.drawVerticalLine(static_cast<int>(fxDeckBounds_.getX() + 88.0f),
                       fxDeckBounds_.getY() + 9.0f,
                       fxDeckBounds_.getBottom() - 9.0f);
    // Clean subtle vertical hairline separating Ghost/Warp from Ring/Sub
    g.drawVerticalLine(static_cast<int>(fxDeckBounds_.getX() + 305.0f),
                       fxDeckBounds_.getY() + 12.0f,
                       fxDeckBounds_.getBottom() - 12.0f);
}

void CratewarmerAudioProcessorEditor::paintOverChildren(juce::Graphics& g)
{
    if (!dragActive_ || dragSourceSlot_ < 0 || dragTargetSlot_ < 0)
        return;

    const auto& srcBounds = slotBounds_[static_cast<size_t>(dragSourceSlot_)];
    g.setColour(ui::Palette::kCrimson.withAlpha(0.10f));
    g.fillRoundedRectangle(srcBounds, 4.0f);
    g.setColour(ui::Palette::kCrimson.withAlpha(0.85f));
    g.drawRoundedRectangle(srcBounds.reduced(0.5f), 4.0f, 1.5f);

    if (dragTargetSlot_ != dragSourceSlot_)
    {
        float insertX = (dragTargetSlot_ > dragSourceSlot_)
                      ? (slotBounds_[static_cast<size_t>(dragTargetSlot_)].getRight() + 5.0f)
                      : (slotBounds_[static_cast<size_t>(dragTargetSlot_)].getX() - 5.0f);
        insertX = juce::jlimit(6.0f, static_cast<float>(getWidth() - 6), insertX);

        g.setColour(ui::Palette::kCrimson.withAlpha(0.28f));
        g.fillRect(insertX - 3.5f, srcBounds.getY(), 7.0f, srcBounds.getHeight());
        g.setColour(ui::Palette::kCrimsonBright);
        g.fillRect(insertX - 1.2f, srcBounds.getY() - 2.0f, 2.4f, srcBounds.getHeight() + 4.0f);
    }

    const int modId = displayedOrder_[static_cast<size_t>(dragSourceSlot_)];
    const float pillW = 128.0f;
    const float pillH = 26.0f;
    const float pillX = juce::jlimit(12.0f, static_cast<float>(getWidth()) - pillW - 12.0f, dragCurrentX_ - pillW * 0.5f);
    const float pillY = srcBounds.getY() + 3.0f;
    const juce::Rectangle<float> pill(pillX, pillY, pillW, pillH);

    ui::drawDarkBand(g, pill, 4.0f, false);
    g.setColour(ui::Palette::kTeal);
    g.drawRoundedRectangle(pill.reduced(0.5f), 4.0f, 1.2f);
    g.setFont(ui::makeRetroFont(10.0f, true));
    g.drawText(juce::String(":: ") + kModuleTitles[modId], pill.toNearestInt(), juce::Justification::centred, false);
}

void CratewarmerAudioProcessorEditor::layoutModuleBays()
{
    constexpr int numMods = 6;
    constexpr int gap = 10;
    constexpr int colW = 175;
    constexpr int startX = 10;
    constexpr int modY = 122;
    constexpr int modH = 346;

    for (size_t slot = 0; slot < numMods; ++slot)
    {
        const int mx = startX + static_cast<int>(slot) * (colW + gap);
        slotBounds_[slot] = { static_cast<float>(mx), static_cast<float>(modY),
                              static_cast<float>(colW), static_cast<float>(modH) };
        const int modId = displayedOrder_[slot];
        moduleBounds_[static_cast<size_t>(modId)] = slotBounds_[slot];
        moduleLeds_[static_cast<size_t>(modId)].button->setBounds(mx + 8, modY + 7, 19, 19);
    }

    auto colX = [&](size_t modId) { return static_cast<int>(moduleBounds_[modId].getX()); };
    const int innerW = colW - 20; // 155 px
    const int dispY = modY + 36;
    const int dispH = 60;

    // 0 — tape [0..5] + segmented speed + horizontal tape mix fader
    {
        const int x = colX(0) + 10;
        tapeReelDisplay_.setBounds(x, dispY, innerW, dispH);
        tapePersCombo_.box->setBounds(x, dispY + 66, innerW, 22);
        tapeSpeedSwitch_.setBounds(x, dispY + 92, innerW, 21);

        placeKnob(*moduleKnobs_[0], x,      dispY + 126, 48, 50, 38); // bias
        placeKnob(*moduleKnobs_[1], x + 51, dispY + 119, 52, 58, 46); // drive
        placeKnob(*moduleKnobs_[5], x + 106,dispY + 126, 48, 50, 38); // comp

        placeKnob(*moduleKnobs_[2], x,      dispY + 188, 48, 50, 38); // low
        placeKnob(*moduleKnobs_[3], x + 53, dispY + 188, 48, 50, 38); // high
        placeKnob(*moduleKnobs_[4], x + 106,dispY + 188, 48, 50, 38); // harm

        placeHorizontalFader(tapeMixFader_, x + 4, dispY + 258, innerW - 8);
    }

    // 1 — sampler [6..10] + segmented model + snap + context-aware out/spec badge
    {
        const int x = colX(1) + 10;
        samplerLcdDisplay_.setBounds(x, dispY, innerW, dispH);
        samplerModelSwitch_.setBounds(x, dispY + 66, innerW, 22);

        placeKnob(*moduleKnobs_[6], x + 4,  dispY + 96, 70, 68);      // bits
        placeKnob(*moduleKnobs_[7], x + 81, dispY + 96, 70, 68);      // rate

        placeKnob(*moduleKnobs_[8], x,      dispY + 174, 48, 50, 38); // recon
        placeKnob(*moduleKnobs_[9], x + 53, dispY + 174, 48, 50, 38); // alias
        placeKnob(*moduleKnobs_[10],x + 106,dispY + 174, 48, 50, 38); // resmpl

        samplerQuantCombo_.box->setBounds(x, dispY + 242, 112, 22);
        samplerSnapBtn_.setBounds(x + 116, dispY + 242, 39, 22);
        spOutCombo_.box->setBounds(x, dispY + 270, innerW, 22);
        samplerSpecBadge_.setBounds(x, dispY + 270, innerW, 22);
    }

    // 2 — saturation [11..14] + horizontal sat mix fader
    {
        const int x = colX(2) + 10;
        tubeGlowDisplay_.setBounds(x, dispY, innerW, dispH);
        satModelCombo_.box->setBounds(x, dispY + 66, innerW, 22);

        placeKnob(*moduleKnobs_[11], x + 6,  dispY + 106, 66, 62, 48); // drive
        placeKnob(*moduleKnobs_[12], x + 83, dispY + 106, 66, 62, 48); // char

        placeKnob(*moduleKnobs_[13], x + 12, dispY + 188, 58, 52, 40); // even
        placeKnob(*moduleKnobs_[14], x + 85, dispY + 188, 58, 52, 40); // odd

        placeHorizontalFader(satMixFader_, x + 4, dispY + 258, innerW - 8);
    }

    // 3 — tone [15..23] + segmented placement (pre | split | post)
    {
        const int x = colX(3) + 10;
        eqCurveDisplay_.setBounds(x, dispY, innerW, dispH);
        tonePlaceSwitch_.setBounds(x, dispY + 66, innerW, 22);

        placeKnob(*moduleKnobs_[15], x,      dispY + 98,  48, 52, 38); // low
        placeKnob(*moduleKnobs_[16], x + 53, dispY + 98,  48, 52, 38); // mid
        placeKnob(*moduleKnobs_[17], x + 106,dispY + 98,  48, 52, 38); // high

        placeKnob(*moduleKnobs_[18], x,      dispY + 164, 48, 54, 41); // hpf
        placeKnob(*moduleKnobs_[19], x + 53, dispY + 164, 48, 54, 41); // lpf
        placeKnob(*moduleKnobs_[20], x + 106,dispY + 166, 48, 50, 37); // res

        placeKnob(*moduleKnobs_[21], x,      dispY + 232, 48, 50, 37); // mid hz
        placeKnob(*moduleKnobs_[22], x + 53, dispY + 232, 48, 50, 37); // lo emph
        placeKnob(*moduleKnobs_[23], x + 106,dispY + 232, 48, 50, 37); // hf soft
    }

    // 4 — dynamics [24..27] + ratio/sc combos + ext pill + horizontal dyn mix fader
    {
        const int x = colX(4) + 10;
        grMeter_.setBounds(x, dispY, innerW, dispH);
        dynRatioCombo_.box->setBounds(x, dispY + 66, 50, 22);
        dynScHpfCombo_.box->setBounds(x + 54, dispY + 66, 57, 22);
        dynExtScBtn_.setBounds(x + 115, dispY + 66, 40, 22);

        placeKnob(*moduleKnobs_[24], x + 8,  dispY + 98,  64, 62, 48); // comp
        placeKnob(*moduleKnobs_[27], x + 84, dispY + 104, 62, 52, 39); // density

        placeKnob(*moduleKnobs_[25], x + 4,  dispY + 176, 70, 66);     // attack
        placeKnob(*moduleKnobs_[26], x + 81, dispY + 176, 70, 66);     // release

        placeHorizontalFader(dynMixFader_, x + 4, dispY + 258, innerW - 8);
    }

    // 5 — movement [28..32] + Framed Noise Sub-Box (flavor dropdown + noise lvl fader) + Seed Re-Roll
    {
        const int x = colX(5) + 10;
        movementWaveDisplay_.setBounds(x, dispY, innerW, dispH);

        // Row 1 right under modulation wave LCD: wow | flut | drift
        placeKnob(*moduleKnobs_[28], x,      dispY + 66, 48, 52, 39); // wow
        placeKnob(*moduleKnobs_[29], x + 53, dispY + 66, 48, 52, 38); // flut
        placeKnob(*moduleKnobs_[30], x + 106,dispY + 66, 48, 52, 38); // drift

        // Row 2: Framed Noise sub-box clearly pairing flavor selector + noise level fader!
        movNoiseBoxBounds_ = { static_cast<float>(x), static_cast<float>(dispY + 124),
                               static_cast<float>(innerW), 64.0f };
        movNoiseFlavorCombo_.box->setBounds(x + 6, dispY + 130, innerW - 12, 21);
        placeHorizontalFader(movNoiseFader_, x + 6, dispY + 156, innerW - 12);

        // Row 3: jitter | width
        placeKnob(*moduleKnobs_[31], x + 8,  dispY + 198, 64, 52, 38); // jitter
        placeKnob(*moduleKnobs_[32], x + 83, dispY + 198, 64, 52, 38); // width

        // Row 4: clean horizontal Seed readout + re-roll button
        movSeedLabel_.setBounds(x + 4, dispY + 266, 36, 20);
        movSeedControl_.setBounds(x + 44, dispY + 264, innerW - 48, 24);
    }
}

void CratewarmerAudioProcessorEditor::resized()
{
    // 1. 3-Zone Dark Charcoal Top Bar (1120 px)
    prevPresetBtn_.setBounds(234, 16, 22, 25);
    presetDisplayBtn_.setBounds(259, 16, 178, 25);
    nextPresetBtn_.setBounds(440, 16, 22, 25);

    savePresetBtn_.setBounds(470, 16, 40, 25);
    dupPresetBtn_.setBounds(513, 16, 34, 25);
    resetBtn_.setBounds(550, 16, 44, 25);

    undoBtn_.setBounds(602, 16, 40, 25);
    redoBtn_.setBounds(645, 16, 40, 25);

    slotSwitch_.setBounds(704, 16, 48, 25);
    copySlotBtn_.setBounds(755, 16, 32, 25);

    hqSwitch_.setBounds(812, 16, 76, 25);
    scaleCombo_.setBounds(894, 16, 62, 25);
    aboutBtn_.setBounds(960, 16, 46, 25);
    bypassBtn_.setBounds(1012, 16, 88, 25);

    // 2. Pre-chain Pitch / Tune 1U Strip
    pitchStripBounds_ = { 10.0f, 58.0f, static_cast<float>(getWidth() - 20), 58.0f };
    pitchLed_.button->setBounds(18, 78, 19, 19);
    pitchTunerDisplay_.setBounds(136, 66, 188, 42);
    pitchModeSwitch_.setBounds(334, 77, 136, 24);
    pitchSemiStepper_.setBounds(480, 77, 96, 24);

    placeKnob(*pitchKnobs_[0], 586, 62, 64, 52, 39); // cents
    placeKnob(*pitchKnobs_[1], 658, 62, 64, 52, 39); // formant

    autoTuneBoxBounds_ = { 732.0f, 64.0f, 278.0f, 46.0f };
    pitchKeyCombo_.box->setBounds(740, 82, 50, 21);
    pitchScaleCombo_.box->setBounds(796, 82, 82, 21);
    placeKnob(*pitchKnobs_[2], 932, 69, 44, 38, 38); // retune

    // 3. 6 Draggable Module Bays
    layoutModuleBays();

    // 4. Master / Post-Chain & Metering Deck
    masterDeckBounds_ = { 10.0f, 476.0f, static_cast<float>(getWidth() - 20), 166.0f };

    // Hero Crimson TEXTURE dial
    topSliders_[0]->setBounds(34, 506, 94, 94);
    topLabels_[0]->setBounds(34, 608, 94, 14);

    // Top row: warmth, crunch, weight, tone, mix
    const int coreStartX = 166;
    const int coreStep = 104;
    for (size_t i = 0; i < 5; ++i)
    {
        const int cx = coreStartX + static_cast<int>(i) * coreStep + 48;
        topSliders_[i + 1]->setBounds(cx - 26, 486, 52, 48);
        topLabels_[i + 1]->setBounds(cx - 36, 535, 72, 12);
    }

    // Dark Charcoal FX Island: left timing bay (88 px) + [ghost, warp] | [ring, sub]
    fxDeckBounds_ = { 162.0f, 554.0f, 522.0f, 74.0f };
    fxSyncToggle_.setBounds(169, 559, 74, 18);
    fxFreeMsSlider_.setBounds(173, 578, 66, 46); // compact rotary knob + 220 ms LCD readout below!
    fxDivCombo_.setBounds(169, 588, 74, 24);     // spacious synced division dropdown (zero truncation!)

    // Ghost & Warp on left of hairline (x = 250..467), Ring & Sub on right of hairline (x = 467..684)
    const int fxCenters[4] = { 304, 412, 522, 630 };
    for (size_t i = 0; i < 4; ++i)
    {
        const int cx = fxCenters[i];
        topSliders_[i + 6]->setBounds(cx - 25, 558, 50, 46);
        topLabels_[i + 6]->setBounds(cx - 36, 606, 72, 12);
    }

    // Metering, 3-Way Auto-Gain (off | punch | 0db), Clip, 3-Way Icon Stereo Switch, Vertical Faders & LED Bar
    vuL_.setBounds(698, 488, 114, 74);
    vuR_.setBounds(820, 488, 114, 74);
    outputTelemetry_.setBounds(698, 566, 236, 32);

    autoGainSwitch_.setBounds(698, 603, 94, 23);
    softClipBtn_.setBounds(795, 603, 46, 23);
    stereoSwitch_.setBounds(844, 603, 90, 23);

    inputTrimLabel_.setBounds(944, 485, 42, 12);
    inputTrimSlider_.setBounds(944, 498, 42, 128);

    outputGainLabel_.setBounds(992, 485, 42, 12);
    outputGainSlider_.setBounds(992, 498, 42, 128);

    ledMeter_.setBounds(1042, 488, 50, 138);

    if (presetOverlay_)
        presetOverlay_->setBounds(getLocalBounds());
    if (saveOverlay_)
        saveOverlay_->setBounds(getLocalBounds());
    if (aboutOverlay_)
        aboutOverlay_->setBounds(getLocalBounds());
}
} // namespace cratewarmer
