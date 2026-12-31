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
constexpr int kBaseHeight = 646;

constexpr const char* kModuleTitles[6] = {
    "tape", "sampler", "saturation", "tone", "dynamics", "movement"
};

void configureKnobBehavior(juce::Slider& s, bool showText)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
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
            g.fillEllipse(x + static_cast<float>(c) * 4.5f, y + static_cast<float>(row) * 4.0f, 2.1f, 2.1f);
    }
}
} // namespace

CratewarmerAudioProcessorEditor::CratewarmerAudioProcessorEditor(CratewarmerAudioProcessor& proc)
    : AudioProcessorEditor(&proc), processor_(proc)
{
    setLookAndFeel(&lookAndFeel_);
    setWantsKeyboardFocus(true);
    steelTexture_ = ui::makeGrittySteelTexture(512, 256);

    auto& apvts = processor_.getAPVTS();

    // Top bar preset browser & utility buttons
    for (auto* b : { &prevPresetBtn_, &nextPresetBtn_, &savePresetBtn_, &dupPresetBtn_,
                     &resetBtn_, &undoBtn_, &redoBtn_, &slotABtn_, &slotBBtn_, &copySlotBtn_,
                     &hqBtn_, &scaleBtn_, &aboutBtn_, &stereoModeBtn_, &fxSyncBtn_,
                     &dynScHpfBtn_, &samplerSnapBtn_ })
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
        toggleSaveOverlay(true);
    };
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

    hqBtn_.onClick = [this] {
        if (auto* p = processor_.getAPVTS().getParameter(params::kHqMode))
        {
            const int cur = juce::jlimit(0, 2, static_cast<int>(std::lround(p->convertFrom0to1(p->getValue()))));
            const int next = (cur + 1) % 3;
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(next)));
            updateHqButton();
        }
    };
    updateHqButton();

    scaleBtn_.onClick = [this] {
        scaleMode_ = (scaleMode_ + 1) % 3;
        const float factor = (scaleMode_ == 0) ? 0.85f : (scaleMode_ == 2 ? 1.15f : 1.0f);
        scaleBtn_.setButtonText(scaleMode_ == 0 ? "85%" : (scaleMode_ == 2 ? "115%" : "100%"));
        setScaleFactor(factor);
    };
    aboutBtn_.onClick = [this] {
        toggleAboutOverlay(!aboutOverlay_->isVisible());
    };

    bypassAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kBypass, bypassBtn_);
    addAndMakeVisible(bypassBtn_);

    presetDisplayBtn_.setTooltip("opens the preset browser to filter by category, search, and read preset notes.");
    prevPresetBtn_.setTooltip("loads the previous preset.");
    nextPresetBtn_.setTooltip("loads the next preset.");
    savePresetBtn_.setTooltip("opens the crt save preset dialog to save your current settings.");
    dupPresetBtn_.setTooltip("duplicates the current settings into a copy preset.");
    resetBtn_.setTooltip("resets everything to init - clean (all modules off, neutral master stage).");
    undoBtn_.setTooltip("undo last parameter change (cmd+z).");
    redoBtn_.setTooltip("redo parameter change (cmd+shift+z).");
    slotABtn_.setTooltip("switches to comparison slot a.");
    slotBBtn_.setTooltip("switches to comparison slot b.");
    copySlotBtn_.setTooltip("copies the active a/b slot settings into the other slot.");
    hqBtn_.setTooltip("cycles anti-aliased oversampling (1x low-cpu, 2x studio, 4x master) on saturation, post-chain fx, dynamics rounding, and soft clip.");
    scaleBtn_.setTooltip("cycles the plugin window scale (85%, 100%, 115%).");
    aboutBtn_.setTooltip("opens about CRATEWARMER (credits, build info, and github link).");
    bypassBtn_.setTooltip("smoothly bypasses all processing for dry/wet comparison.");

    // Pre-chain Vintage Pitch & Tune 1U CRT rack strip
    pitchLed_ = makePowerLed(params::kPitchEnabled);
    pitchLed_.button->setTooltip("enables the pre-chain vintage pitch & tune section (0% cpu & 0 latency when off).");

    pitchTunerDisplay_.setTooltip("live crt key detector (est: key) + semitone/formant readout and mono auto-tune cents needle.");
    addAndMakeVisible(pitchTunerDisplay_);

    pitchModeCombo_ = makeCombo(params::kPitchMode, { "grain", "clean", "tune" });
    pitchKeyCombo_ = makeCombo(params::kPitchKey, { "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" });
    pitchScaleCombo_ = makeCombo(params::kPitchScale, { "chrom", "major", "minor", "pent min" });

    pitchModeCombo_.box->setTooltip("grain: vintage sampler pitch shift (~14 ms) | clean: spectral phase vocoder + formant (~21 ms) | tune: mono auto-tune for vocals & 808s.");
    pitchKeyCombo_.box->setTooltip("target root key for mono auto-tune scale snapping.");
    pitchScaleCombo_.box->setTooltip("target musical scale for mono auto-tune (chromatic, major, minor, or minor pentatonic).");

    auto makePitchKnob = [&](const char* paramId, const juce::String& title, const juce::String& tip) {
        auto k = std::make_unique<MiniKnob>();
        k->slider = std::make_unique<juce::Slider>();
        configureKnobBehavior(*k->slider, false);
        k->slider->setPopupDisplayEnabled(true, false, this);
        k->slider->setTooltip(tip);
        if (auto* p = apvts.getParameter(paramId))
            k->slider->setDoubleClickReturnValue(true, static_cast<double>(p->convertFrom0to1(p->getDefaultValue())));
        k->label = std::make_unique<juce::Label>(juce::String(), title);
        k->label->setJustificationType(juce::Justification::centred);
        k->label->setColour(juce::Label::textColourId, ui::Palette::kIvoryMuted);
        k->label->setFont(ui::makeRetroFont(8.2f, true));
        k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, *k->slider);
        addAndMakeVisible(*k->slider);
        addAndMakeVisible(*k->label);
        pitchKnobs_.push_back(std::move(k));
    };

    makePitchKnob(params::kPitchSemitones, "semi", "transposes sample key (-12 to +12 semitones) without changing daw tempo.");
    makePitchKnob(params::kPitchCents, "cents", "vinyl fine tuning (-50 to +50 cents) for records recorded slightly off 440 hz.");
    makePitchKnob(params::kPitchFormant, "formant", "shifts vocal/timbre formant independent of pitch (chipmunk soul up, chopped-and-screwed down).");
    makePitchKnob(params::kPitchRetune, "retune", "mono auto-tune correction speed (left = natural 95 ms glide, right = instant 4 ms hard snap).");

    // Master / post-chain global strip (bottom deck, always active even with all 6 modules off)
    const std::array<const char*, 10> topIds{
        params::kMacroTexture,
        params::kMacroWarmth, params::kMacroCrunch, params::kMacroWeight, params::kMacroTone, params::kMix,
        params::kMacroGhost, params::kMacroRing, params::kMacroWarp, params::kMacroSub
    };
    const std::array<const char*, 10> topNames{
        "texture",
        "warmth", "crunch", "weight", "tone", "mix",
        "ghost", "ring", "warp", "sub"
    };
    const std::array<const char*, 10> topTips{
        "post-chain tilt from smooth analog warm (left) to crisp grit (right). always active.",
        "adds even-harmonic bloom and silky high-frequency polish after the module chain.",
        "adds tight harmonic bite and subtle bit reduction after the module chain.",
        "boosts punchy low-end body around 68 hz after the module chain.",
        "smooth tilt eq from dark and mellow (left) to open and bright (right).",
        "global phase-aligned dry/wet blend between unprocessed input and processed signal.",
        "ghost: blends crossfaded micro-reverse swells underneath the live chop (tempo-syncable, stackable).",
        "ring: warm sine ring-modulator with musical hz/note readout (stackable).",
        "warp: liquid 4-stage allpass phase smear into a smooth sinusoidal wavefolder (tempo-syncable, stackable).",
        "sub: continuous -1 octave dark vinyl sub-ghost layered underneath the dry beat (stackable)."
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

    fxSyncBtn_.setTooltip("syncs ghost reverse grains and warp lfo to your daw tempo (free, 1/16, 1/8, 1/8d, 1/4).");
    fxSyncBtn_.onClick = [this] {
        if (auto* p = processor_.getAPVTS().getParameter(params::kFxSync))
        {
            const int cur = juce::jlimit(0, 4, static_cast<int>(std::lround(p->convertFrom0to1(p->getValue()))));
            const int next = (cur + 1) % 5;
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(next)));
            updateFxSyncButton();
        }
    };
    updateFxSyncButton();

    // Studio-calibrated VU meters + CRT telemetry + RMS/Peak LED bar + auto / clip / stereo mode
    vuL_.setTooltip("left studio vu meter (calibrated 0 vu = -18 dbfs). click either vu to cycle -18 / -14 / -12 db ref.");
    vuR_.setTooltip("right studio vu meter (calibrated 0 vu = -18 dbfs). click either vu to cycle -18 / -14 / -12 db ref.");
    vuL_.onCalibrationClicked = [this] { cycleVuCalibration(); };
    vuR_.onCalibrationClicked = [this] { cycleVuCalibration(); };
    outputTelemetry_.setTooltip("live output peak (hold), rms loudness, crest factor (punch), and auto gain / soft clip status. click to reset peak hold.");
    ledMeter_.setTooltip("stereo rms (solid bar) + peak (translucent cap) + peak hold tick + clip led. click to reset peak hold.");
    outputTelemetry_.onResetClicked = [this] { ledMeter_.resetHold(); };
    ledMeter_.onResetClicked = [this] { outputTelemetry_.resetHold(); };
    addAndMakeVisible(vuL_);
    addAndMakeVisible(vuR_);
    addAndMakeVisible(outputTelemetry_);
    addAndMakeVisible(ledMeter_);

    autoGainBtn_.setComponentID("greenPill");
    softClipBtn_.setComponentID("greenPill");
    autoGainBtn_.setTooltip("rms auto-gain: smoothly matches wet output loudness to input level so stacked effects stay balanced without pumping.");
    softClipBtn_.setTooltip("analog output soft-clipper: 100% transparent below -2 dbfs, smoothly rounds hot peaks into a -0.3 dbfs ceiling (oversampled in hq).");
    autoGainAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kAutoGain, autoGainBtn_);
    softClipAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kSoftClip, softClipBtn_);
    addAndMakeVisible(autoGainBtn_);
    addAndMakeVisible(softClipBtn_);

    stereoModeBtn_.setTooltip("cycles master stereo mode: stereo -> bass mono (<140 hz centered) -> full mono check.");
    stereoModeBtn_.onClick = [this] {
        if (auto* p = processor_.getAPVTS().getParameter(params::kStereoMode))
        {
            const int cur = juce::jlimit(0, 2, static_cast<int>(std::lround(p->convertFrom0to1(p->getValue()))));
            const int next = (cur + 1) % 3;
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(next)));
            updateStereoModeButton();
        }
    };
    updateStereoModeButton();

    configureKnobBehavior(inputTrimSlider_, true);
    configureKnobBehavior(outputGainSlider_, true);
    inputTrimSlider_.setPopupDisplayEnabled(true, false, this);
    outputGainSlider_.setPopupDisplayEnabled(true, false, this);
    inputTrimSlider_.setTooltip("sets the input level driving the module chain (in db).");
    outputGainSlider_.setTooltip("sets the final output trim after the dry/wet mix (in db).");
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
    moduleLeds_[0].button->setTooltip("turns the tape module on or off. drag the header title to reorder.");
    moduleLeds_[1].button->setTooltip("turns the sampler module on or off. drag the header title to reorder.");
    moduleLeds_[2].button->setTooltip("turns the saturation module on or off. drag the header title to reorder.");
    moduleLeds_[3].button->setTooltip("turns the tone eq & filter module on or off. drag the header title to reorder.");
    moduleLeds_[4].button->setTooltip("turns the dynamics compressor module on or off. drag the header title to reorder.");
    moduleLeds_[5].button->setTooltip("turns the movement wow/flutter/drift module on or off. drag the header title to reorder.");

    // Module micro-displays (all audio-reactive!)
    tapeReelDisplay_.setTooltip("spinning reels, magnetic tape ribbon, and drive-reactive tape head.");
    samplerLcdDisplay_.setTooltip("live post-sampler waveform crt showing active engine, bit depth, rate, and 45->33 rpm semitone cue.");
    tubeGlowDisplay_.setTooltip("audio-reactive vacuum tube filaments pulsing with saturation drive and transients.");
    eqCurveDisplay_.setTooltip("live phosphor spectrum + interactive eq curve - drag low/mid/high up/down, and drag mid left/right to sweep frequency.");
    grMeter_.setTooltip("shows real-time gain reduction from the dynamics compressor (0 to 20 db).");
    movementWaveDisplay_.setTooltip("visualizes wow, flutter, drift modulation, and vinyl/dust micro-sparkles.");
    addAndMakeVisible(tapeReelDisplay_);
    addAndMakeVisible(samplerLcdDisplay_);
    addAndMakeVisible(tubeGlowDisplay_);
    addAndMakeVisible(eqCurveDisplay_);
    addAndMakeVisible(grMeter_);
    addAndMakeVisible(movementWaveDisplay_);

    // Direct manipulation: drag low / mid / high nodes right on the tone crt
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

    // Module combo boxes (all lowercase menlo)
    tapePersCombo_ = makeCombo(params::kTapePersonality, { "studio tape", "vintage tape", "saturated tape" });
    tapeSpeedCombo_ = makeCombo(params::kTapeSpeed, { "7.5 ips", "15 ips", "30 ips" });
    samplerModelCombo_ = makeCombo(params::kSamplerModel, { "sp-1200", "mpc60", "s950" });
    samplerQuantCombo_ = makeCombo(params::kSamplerQuantMode, { "classic", "mid-rise", "dithered", "hard clip" });
    spOutCombo_ = makeCombo(params::kSp1200OutMode, { "out 1-2", "out 3-6", "out 7-8" });
    satModelCombo_ = makeCombo(params::kSatModel, { "tube", "transformer", "transistor", "console" });
    tonePlaceCombo_ = makeCombo(params::kTonePlacement, { "pre", "post", "split" });
    dynRatioCombo_ = makeCombo(params::kDynRatio, { "2:1", "4:1", "8:1", "smash" });
    movNoiseFlavorCombo_ = makeCombo(params::kMovNoiseFlavor, { "tape hiss", "vinyl crackle", "crate dust", "amp hum" });

    samplerSnapBtn_.setTooltip("snaps bits & sample rate to the selected machine's authentic factory spec (sp-1200: 12b/26k, mpc60: 12b/40k, s950: 12b/24k).");
    samplerSnapBtn_.onClick = [this] { snapSamplerToNativeSpec(); };

    dynRatioCombo_.box->setTooltip("compressor ratio: 2:1 gentle bus glue, 4:1 hip-hop punch, 8:1 tight squeeze, or 14:1 smash.");
    dynScHpfBtn_.setTooltip("cycles internal sidechain high-pass filter (off, 90 hz, 180 hz) so booming 808s don't pump your snare.");
    dynScHpfBtn_.onClick = [this] {
        if (auto* p = processor_.getAPVTS().getParameter(params::kDynScHpf))
        {
            const int cur = juce::jlimit(0, 2, static_cast<int>(std::lround(p->convertFrom0to1(p->getValue()))));
            const int next = (cur + 1) % 3;
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(next)));
            updateDynScHpfButton();
        }
    };
    updateDynScHpfButton();

    dynExtScBtn_.setComponentID("greenPill");
    dynExtScBtn_.setTooltip("keys the dynamics compressor from your daw's external sidechain bus (great for ducking sample loops around a kick).");
    dynExtScAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, params::kDynExtSc, dynExtScBtn_);
    addAndMakeVisible(dynExtScBtn_);

    tapePersCombo_.box->setTooltip("selects tape machine voicing: clean studio, warm vintage, or thick saturated tape.");
    tapeSpeedCombo_.box->setTooltip("sets tape speed (7.5 ips has stronger low bump and softer highs; 30 ips is cleaner).");
    samplerModelCombo_.box->setTooltip("chooses the sampler dsp engine: e-mu sp-1200, akai mpc60, or akai s950.");
    samplerQuantCombo_.box->setTooltip("selects quantization rounding style (classic, mid-rise, dithered, or hard clip).");
    spOutCombo_.box->setTooltip("sp-1200 output path: out 1-2 (ssm2044 filter), out 3-6 (static lpf), or out 7-8 (raw).");
    satModelCombo_.box->setTooltip("selects analog saturation character: tube, transformer, transistor, or console.");
    tonePlaceCombo_.box->setTooltip("places the tone filters pre-chain, post-chain, or split across the chain.");
    movNoiseFlavorCombo_.box->setTooltip("selects vintage noise texture (breathes with audio and ducks softly during silence).");

    // Module knobs (all lowercase)
    // tape [0..6]
    makeKnob(params::kTapeBias, "bias").slider->setTooltip("shifts magnetic bias to balance headroom, warmth, and even harmonics.");
    makeKnob(params::kTapeDrive, "drive").slider->setTooltip("pushes signal harder into tape saturation and soft compression.");
    makeKnob(params::kTapeLowEmph, "low").slider->setTooltip("controls analog tape head-bump low-frequency weight.");
    makeKnob(params::kTapeHighEmph, "high").slider->setTooltip("adjusts high-frequency sheen vs gentle high-end roll-off.");
    makeKnob(params::kTapeHarmonics, "harm").slider->setTooltip("controls the richness of tape-generated harmonic overtones.");
    makeKnob(params::kTapeComp, "comp").slider->setTooltip("adds smooth magnetic tape transient rounding and compression.");
    makeKnob(params::kTapeMix, "mix").slider->setTooltip("parallel dry/wet blend for the tape module.");

    // sampler [7..11]
    makeKnob(params::kSamplerBitDepth, "bits", true).slider->setTooltip("sets converter bit depth (lower bits add crunch, noise floor, and grit).");
    makeKnob(params::kSamplerRateHz, "rate", true).slider->setTooltip("sets internal sampling rate (lower rates narrow bandwidth and add aliasing).");
    makeKnob(params::kSamplerRecon, "recon").slider->setTooltip("controls the analog reconstruction filter smoothness (lower = rawer ringing).");
    makeKnob(params::kSamplerAlias, "alias").slider->setTooltip("blends in authentic clock aliasing and foldover shimmer.");
    makeKnob(params::kSamplerResample, "resmpl").slider->setTooltip("45->33 rpm pitch-down artifact (-0 to -12 st clock/filter crunch without changing track pitch).");

    // saturation [12..16]
    makeKnob(params::kSatDrive, "drive").slider->setTooltip("drives the selected analog saturation stage harder.");
    makeKnob(params::kSatCharacter, "char").slider->setTooltip("shapes tone and harmonic bite specific to the selected circuit model.");
    makeKnob(params::kSatEven, "even").slider->setTooltip("boosts even-order harmonics for warm, syrupy, tubey thickness.");
    makeKnob(params::kSatOdd, "odd").slider->setTooltip("boosts odd-order harmonics for punch, grit, and aggressive edge.");
    makeKnob(params::kSatMix, "mix").slider->setTooltip("parallel dry/wet blend for the saturation module.");

    // tone [17..25]
    makeKnob(params::kToneLowDb, "low").slider->setTooltip("low-band shelving eq gain (-12 to +12 db).");
    makeKnob(params::kToneMidDb, "mid").slider->setTooltip("mid-band peaking eq gain (-12 to +12 db).");
    makeKnob(params::kToneHighDb, "high").slider->setTooltip("high-band shelving eq gain (-12 to +12 db).");
    makeKnob(params::kToneHpfHz, "hpf").slider->setTooltip("high-pass filter cutoff (20 hz to 2 khz) to clear rumble and low-end mud.");
    makeKnob(params::kToneLpfHz, "lpf").slider->setTooltip("low-pass filter cutoff (200 hz to 20 khz) for warm roll-off or bass isolation.");
    makeKnob(params::kToneLpfRes, "res").slider->setTooltip("lpf resonance (q): adds classic mpc/s950 resonant low-pass bump around cutoff.");
    makeKnob(params::kToneMidHz, "mid hz").slider->setTooltip("sweepable mid frequency (200 hz to 4.5 khz) - also draggable horizontally on the crt.");
    makeKnob(params::kToneLowEmph, "lo emph").slider->setTooltip("adds extra resonant low-frequency vintage weight around 65 hz.");
    makeKnob(params::kToneHfSoften, "hf soft").slider->setTooltip("gently rounds off harsh digital highs without sounding muffled.");

    // dynamics [26..30]
    makeKnob(params::kDynComp, "comp").slider->setTooltip("lowers threshold (-2 to -34 db) independently of ratio for punchy glue.");
    makeKnob(params::kDynAttackMs, "attack", true).slider->setTooltip("how fast compression catches transients (slower lets drums snap).");
    makeKnob(params::kDynReleaseMs, "release", true).slider->setTooltip("how fast compression recovers between hits.");
    makeKnob(params::kDynDensity, "density").slider->setTooltip("adds soft upward body and thick harmonic glue.");
    makeKnob(params::kDynMix, "mix").slider->setTooltip("parallel dry/wet blend for new york-style drum compression.");

    // movement [31..37]
    makeKnob(params::kMovWow, "wow").slider->setTooltip("slow, nostalgic turntable/tape pitch drift (phase-aligned for clean parallel mix).");
    makeKnob(params::kMovFlutter, "flut").slider->setTooltip("faster mechanical tape capstan pitch wobble.");
    makeKnob(params::kMovDrift, "drift").slider->setTooltip("subtle, irregular slow analog pitch wandering.");
    makeKnob(params::kMovNoise, "noise").slider->setTooltip("blends in the selected vintage noise texture with signal-following auto-ducking.");
    makeKnob(params::kMovClockInstab, "jitter").slider->setTooltip("adds subtle clock instability to the sampler engine when active.");
    makeKnob(params::kMovWidth, "width").slider->setTooltip("stereo image width (0.50 keeps wobble mono-tight for hip-hop samples).");
    makeKnob(params::kMovSeed, "seed", true).slider->setTooltip("changes the repeatable randomization pattern for drift and jitter.");

    // Preset Browser Overlay
    presetOverlay_ = std::make_unique<ui::PresetBrowserOverlay>(processor_.getPresetManager());
    presetOverlay_->onPresetLoaded = [this] { updatePresetLabel(); };
    presetOverlay_->onCloseRequested = [this] { togglePresetBrowser(false); };
    addChildComponent(*presetOverlay_);

    // Custom CRT Save Preset Overlay (replaces stock OS AlertWindow)
    saveOverlay_ = std::make_unique<ui::SavePresetOverlay>();
    saveOverlay_->onSaveConfirmed = [this](const juce::String& name, const juce::String& cat) {
        processor_.getPresetManager().saveUserPreset(name, cat);
        updatePresetLabel();
        if (presetOverlay_) presetOverlay_->refreshList();
        toggleSaveOverlay(false);
    };
    saveOverlay_->onCloseRequested = [this] { toggleSaveOverlay(false); };
    addChildComponent(*saveOverlay_);

    // About Overlay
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

    addAndMakeVisible(*k->slider);
    addAndMakeVisible(*k->label);
    moduleKnobs_.push_back(std::move(k));
    return *moduleKnobs_.back();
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

void CratewarmerAudioProcessorEditor::placeKnob(MiniKnob& k, int x, int y, int w, int h)
{
    k.label->setBounds(x, y, w, 12);
    k.slider->setBounds(x, y + 11, w, h - 11);
}

void CratewarmerAudioProcessorEditor::updatePresetLabel()
{
    processor_.syncCustomOrderFromTree();
    processor_.syncHostLatency();
    presetDisplayBtn_.setButtonText(processor_.getPresetManager().getCurrentName().toLowerCase());
}

void CratewarmerAudioProcessorEditor::updateHqButton()
{
    const int mode = juce::jlimit(
        0, 2, static_cast<int>(std::lround(processor_.getAPVTS().getRawParameterValue(params::kHqMode)->load())));
    hqBtn_.setButtonText(mode == 0 ? "hq 1x" : (mode == 1 ? "hq 2x" : "hq 4x"));
    hqBtn_.setToggleState(mode > 0, juce::dontSendNotification);
}

void CratewarmerAudioProcessorEditor::updateFxSyncButton()
{
    const int mode = juce::jlimit(
        0, 4, static_cast<int>(std::lround(processor_.getAPVTS().getRawParameterValue(params::kFxSync)->load())));
    static constexpr const char* kLabels[5] = { "free", "1/16", "1/8", "1/8d", "1/4" };
    fxSyncBtn_.setButtonText(kLabels[mode]);
    fxSyncBtn_.setToggleState(mode > 0, juce::dontSendNotification);
}

void CratewarmerAudioProcessorEditor::updateDynScHpfButton()
{
    const int mode = juce::jlimit(
        0, 2, static_cast<int>(std::lround(processor_.getAPVTS().getRawParameterValue(params::kDynScHpf)->load())));
    static constexpr const char* kLabels[3] = { "sc off", "sc 90", "sc 180" };
    dynScHpfBtn_.setButtonText(kLabels[mode]);
    dynScHpfBtn_.setToggleState(mode > 0, juce::dontSendNotification);
}

void CratewarmerAudioProcessorEditor::updateUndoRedoButtons()
{
    const bool canUndo = processor_.getUndoManager().canUndo();
    const bool canRedo = processor_.getUndoManager().canRedo();
    undoBtn_.setEnabled(canUndo);
    redoBtn_.setEnabled(canRedo);
    undoBtn_.setAlpha(canUndo ? 1.0f : 0.42f);
    redoBtn_.setAlpha(canRedo ? 1.0f : 0.42f);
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

void CratewarmerAudioProcessorEditor::updateStereoModeButton()
{
    const int mode = juce::jlimit(
        0, 2, static_cast<int>(std::lround(processor_.getAPVTS().getRawParameterValue(params::kStereoMode)->load())));
    stereoModeBtn_.setButtonText(mode == 0 ? "stereo" : (mode == 1 ? "bass m" : "mono"));
    stereoModeBtn_.setToggleState(mode > 0, juce::dontSendNotification);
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
        const juce::Rectangle<float> headerZone(b.getX() + 30.0f, b.getY(), b.getWidth() - 30.0f, 32.0f);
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
    const bool autoGainOn = apvts.getRawParameterValue(params::kAutoGain)->load() >= 0.5f;
    const bool softClipOn = apvts.getRawParameterValue(params::kSoftClip)->load() >= 0.5f;
    outputTelemetry_.setTelemetry(std::max(meters.peakL, meters.peakR),
                                  std::sqrt(0.5f * (meters.rmsL * meters.rmsL + meters.rmsR * meters.rmsR)),
                                  meters.autoGainDb,
                                  meters.clipAmount,
                                  autoGainOn,
                                  softClipOn);

    updateStereoModeButton();
    updateHqButton();
    updateFxSyncButton();
    updateDynScHpfButton();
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

    // Update Pitch & Tune strip controls & CRT telemetry
    const int pitchMode = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kPitchMode)->load())));
    const float pitchAlpha = pitchEnabledState_ ? 1.0f : 0.40f;
    const float tuneAlpha = (pitchEnabledState_ && pitchMode == 2) ? 1.0f : 0.34f;
    pitchModeCombo_.box->setAlpha(pitchAlpha);
    pitchKeyCombo_.box->setAlpha(tuneAlpha);
    pitchScaleCombo_.box->setAlpha(tuneAlpha);
    pitchKeyCombo_.box->setEnabled(pitchMode == 2);
    pitchScaleCombo_.box->setEnabled(pitchMode == 2);
    for (size_t i = 0; i < pitchKnobs_.size(); ++i)
    {
        const float a = (i == 3) ? tuneAlpha : pitchAlpha;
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
        const float a = on ? 1.0f : 0.42f;
        for (size_t i = first; i < first + count && i < moduleKnobs_.size(); ++i)
        {
            moduleKnobs_[i]->slider->setAlpha(a);
            moduleKnobs_[i]->label->setAlpha(a);
        }
    };
    setGroupAlpha(0, 7, moduleEnabledState_[0]);
    setGroupAlpha(7, 5, moduleEnabledState_[1]);
    setGroupAlpha(12, 5, moduleEnabledState_[2]);
    setGroupAlpha(17, 9, moduleEnabledState_[3]);
    setGroupAlpha(26, 5, moduleEnabledState_[4]);
    setGroupAlpha(31, 7, moduleEnabledState_[5]);
    samplerSnapBtn_.setAlpha(moduleEnabledState_[1] ? 1.0f : 0.42f);
    const float dynAlpha = moduleEnabledState_[4] ? 1.0f : 0.42f;
    dynRatioCombo_.box->setAlpha(dynAlpha);
    dynScHpfBtn_.setAlpha(dynAlpha);
    dynExtScBtn_.setAlpha(dynAlpha);

    const int tapeSpeedIdx = static_cast<int>(std::lround(apvts.getRawParameterValue(params::kTapeSpeed)->load()));
    const float reelSpeed = (tapeSpeedIdx == 0) ? 0.65f : (tapeSpeedIdx == 2 ? 1.65f : 1.0f);
    tapeReelDisplay_.advance(meters.peakL + meters.peakR > 0.004f,
                             reelSpeed,
                             meters.tapeLevel,
                             apvts.getRawParameterValue(params::kTapeDrive)->load(),
                             moduleEnabledState_[0]);

    processor_.copySamplerWaveform(samplerWaveScratch_);
    const int smplIdx = juce::jlimit(0, 2, static_cast<int>(std::lround(apvts.getRawParameterValue(params::kSamplerModel)->load())));
    const char* smplNames[] = { "sp-1200", "mpc60", "s950" };
    samplerLcdDisplay_.setState(smplNames[smplIdx],
                                apvts.getRawParameterValue(params::kSamplerBitDepth)->load(),
                                apvts.getRawParameterValue(params::kSamplerRateHz)->load() / 1000.0f,
                                apvts.getRawParameterValue(params::kSamplerResample)->load(),
                                moduleEnabledState_[1],
                                samplerWaveScratch_);
    spOutCombo_.box->setEnabled(smplIdx == 0);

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

void CratewarmerAudioProcessorEditor::rebuildCachedBackground()
{
    const int w = getWidth();
    const int h = getHeight();
    if (w <= 0 || h <= 0)
        return;

    cachedBg_ = juce::Image(juce::Image::ARGB, w, h, true);
    juce::Graphics g(cachedBg_);
    g.fillAll(ui::Palette::kChassisDark);

    // 1. Static Top utility bar
    const auto topBar = juce::Rectangle<float>(10.0f, 8.0f, static_cast<float>(w - 20), 44.0f);
    ui::drawHardwarePanel(g, topBar, 5.0f, false, &steelTexture_, false, false);

    // 3D angled slatted milk crate icon + ALWAYS UPPERCASE CRATEWARMER (no tagline!)
    ui::drawMilkCrateLogo(g, { 18.0f, 12.0f, 36.0f, 36.0f });
    g.setColour(ui::Palette::kIvory);
    g.setFont(ui::makeRetroFont(20.5f, true));
    g.drawText("CRATEWARMER", 60, 15, 190, 30, juce::Justification::centredLeft, false);

    // 2. Static Master / post-chain & metering deck
    ui::drawHardwarePanel(g, masterDeckBounds_, 6.0f, true, &steelTexture_, false, true);

    const float ledCx = 23.0f;
    const float ledCy = masterDeckBounds_.getY() + 12.0f;
    g.setColour(ui::Palette::kPhosphor.withAlpha(0.32f));
    g.fillEllipse(ledCx - 5.0f, ledCy - 5.0f, 10.0f, 10.0f);
    g.setColour(ui::Palette::kPhosphor);
    g.fillEllipse(ledCx - 2.6f, ledCy - 2.6f, 5.2f, 5.2f);
    g.setColour(ui::Palette::kPhosphorBright);
    g.setFont(ui::makeRetroFont(8.8f, true));
    g.drawText("master / post-chain", 32, static_cast<int>(masterDeckBounds_.getY()) + 5,
               144, 14, juce::Justification::centredLeft, false);

    const auto texBounds = topSliders_[0]->getBounds();
    g.setColour(ui::Palette::kIvoryMuted);
    g.setFont(ui::makeRetroFont(8.2f, true));
    g.drawText("warm", texBounds.getX() - 16, texBounds.getBottom() - 20, 44, 12, juce::Justification::centred, false);
    g.drawText("grit", texBounds.getRight() - 24, texBounds.getBottom() - 20, 40, 12, juce::Justification::centred, false);
    g.setColour(ui::Palette::kPhosphor);
    g.drawText("vintage", texBounds.getCentreX() - 28, texBounds.getY() - 11, 56, 11, juce::Justification::centred, false);

    g.setColour(ui::Palette::kPanelBevelDark.withAlpha(0.85f));
    g.drawVerticalLine(153, masterDeckBounds_.getY() + 12.0f, masterDeckBounds_.getBottom() - 10.0f);

    // Recessed FX sub-bay with clean stacked "fx sync" column on left (zero overlap!)
    g.setColour(ui::Palette::kPanelRecessed.withAlpha(0.82f));
    g.fillRoundedRectangle(fxDeckBounds_, 4.0f);
    g.setColour(ui::Palette::kPhosphorDim.withAlpha(0.55f));
    g.drawRoundedRectangle(fxDeckBounds_.reduced(0.5f), 4.0f, 1.0f);
    g.setColour(ui::Palette::kPhosphor);
    g.setFont(ui::makeRetroFont(8.4f, true));
    g.drawText("fx sync",
               static_cast<int>(fxDeckBounds_.getX() + 6.0f),
               static_cast<int>(fxDeckBounds_.getY() + 8.0f),
               52, 13, juce::Justification::centred, false);
    g.setColour(ui::Palette::kPhosphorDim.withAlpha(0.35f));
    g.drawVerticalLine(static_cast<int>(fxDeckBounds_.getX() + 62.0f),
                       fxDeckBounds_.getY() + 8.0f,
                       fxDeckBounds_.getBottom() - 8.0f);
}

void CratewarmerAudioProcessorEditor::paint(juce::Graphics& g)
{
    if (cachedBg_.isValid())
        g.drawImageAt(cachedBg_, 0, 0);
    else
        g.fillAll(ui::Palette::kChassisDark);

    // 1. Pre-chain Vintage Pitch & Tune 1U CRT Rack Strip
    ui::drawHardwarePanel(g, pitchStripBounds_, 5.0f, false, &steelTexture_, !pitchEnabledState_, false);
    g.setColour(pitchEnabledState_ ? ui::Palette::kIvory : ui::Palette::kIvoryDim);
    g.setFont(ui::makeRetroFont(11.2f, true));
    g.drawText("pitch / tune", 44, static_cast<int>(pitchStripBounds_.getY()) + 10, 100, 16,
               juce::Justification::centredLeft, false);
    g.setColour(pitchEnabledState_ ? ui::Palette::kPhosphorDim : ui::Palette::kIvoryDim.withAlpha(0.5f));
    g.setFont(ui::makeRetroFont(7.8f, true));
    g.drawText("pre-chain", 44, static_cast<int>(pitchStripBounds_.getY()) + 28, 100, 12,
               juce::Justification::centredLeft, false);

    // Subtle divider between pitch transpose & mono auto-tune groups
    g.setColour(ui::Palette::kPanelBevelDark.withAlpha(0.85f));
    g.drawVerticalLine(704, pitchStripBounds_.getY() + 8.0f, pitchStripBounds_.getBottom() - 8.0f);

    g.setColour(pitchEnabledState_ ? ui::Palette::kIvoryMuted : ui::Palette::kIvoryDim.withAlpha(0.45f));
    g.setFont(ui::makeRetroFont(7.8f, true));
    g.drawText("key", 716, static_cast<int>(pitchStripBounds_.getY()) + 6, 62, 11, juce::Justification::centred, false);
    g.drawText("scale", 786, static_cast<int>(pitchStripBounds_.getY()) + 6, 94, 11, juce::Justification::centred, false);
    g.drawText("mode", 362, static_cast<int>(pitchStripBounds_.getY()) + 6, 86, 11, juce::Justification::centred, false);

    const int pitchMode = juce::jlimit(
        0, 2, static_cast<int>(std::lround(processor_.getAPVTS().getRawParameterValue(params::kPitchMode)->load())));
    const juce::String statusTxt = !pitchEnabledState_ ? "0% cpu off"
                                 : (pitchMode == 2 ? "mono tune" : "poly shift");
    g.setColour(pitchEnabledState_ ? ui::Palette::kPhosphor : ui::Palette::kIvoryDim.withAlpha(0.45f));
    g.setFont(ui::makeRetroFont(8.4f, true));
    g.drawText(statusTxt, 984, static_cast<int>(pitchStripBounds_.getY()) + 18, 114, 22,
               juce::Justification::centredRight, false);

    // 2. 6 Draggable Module bays arranged left -> right in live signal order
    for (size_t slot = 0; slot < 6; ++slot)
    {
        const int modId = displayedOrder_[slot];
        const auto& mb = slotBounds_[slot];
        const bool isOn = moduleEnabledState_[static_cast<size_t>(modId)];

        ui::drawHardwarePanel(g, mb, 6.0f, true, &steelTexture_, !isOn, false);
        g.setColour(isOn ? ui::Palette::kIvory : ui::Palette::kIvoryDim);
        g.setFont(ui::makeRetroFont(12.0f, true));
        g.drawText(kModuleTitles[modId],
                   static_cast<int>(mb.getX() + 33.0f),
                   static_cast<int>(mb.getY() + 7.0f),
                   static_cast<int>(mb.getWidth() - 56.0f),
                   20, juce::Justification::centredLeft, false);

        drawGripDots(g, mb.getRight() - 18.0f, mb.getY() + 11.0f,
                     isOn ? ui::Palette::kPhosphorDim : ui::Palette::kIvoryDim.withAlpha(0.55f));

        g.setColour(ui::Palette::kPanelBevelDark.withAlpha(0.8f));
        g.drawHorizontalLine(static_cast<int>(mb.getY() + 30.0f),
                             mb.getX() + 10.0f,
                             mb.getRight() - 10.0f);

        if (slot < 5)
        {
            const int nextMod = displayedOrder_[slot + 1];
            const bool activeFlow = isOn || moduleEnabledState_[static_cast<size_t>(nextMod)];
            const float x0 = mb.getRight() + 1.5f;
            const float x1 = slotBounds_[slot + 1].getX() - 1.5f;
            g.setColour(activeFlow ? ui::Palette::kPhosphor.withAlpha(0.85f)
                                   : ui::Palette::kPhosphorDim.withAlpha(0.45f));
            g.drawArrow(juce::Line<float>(x0, mb.getY() + 16.0f, x1, mb.getY() + 16.0f), 1.3f, 4.5f, 4.0f);
            g.setColour(activeFlow ? ui::Palette::kPhosphorDim.withAlpha(0.55f)
                                   : ui::Palette::kPhosphorDim.withAlpha(0.22f));
            g.drawArrow(juce::Line<float>(x0, mb.getCentreY(), x1, mb.getCentreY()), 1.1f, 4.0f, 3.5f);
        }
    }
}

void CratewarmerAudioProcessorEditor::paintOverChildren(juce::Graphics& g)
{
    if (!dragActive_ || dragSourceSlot_ < 0 || dragTargetSlot_ < 0)
        return;

    const auto& srcBounds = slotBounds_[static_cast<size_t>(dragSourceSlot_)];
    g.setColour(ui::Palette::kPhosphor.withAlpha(0.10f));
    g.fillRoundedRectangle(srcBounds, 6.0f);
    g.setColour(ui::Palette::kPhosphor.withAlpha(0.75f));
    g.drawRoundedRectangle(srcBounds.reduced(0.5f), 6.0f, 1.6f);

    if (dragTargetSlot_ != dragSourceSlot_)
    {
        float insertX = 0.0f;
        if (dragTargetSlot_ > dragSourceSlot_)
            insertX = slotBounds_[static_cast<size_t>(dragTargetSlot_)].getRight() + 5.0f;
        else
            insertX = slotBounds_[static_cast<size_t>(dragTargetSlot_)].getX() - 5.0f;
        insertX = juce::jlimit(6.0f, static_cast<float>(getWidth() - 6), insertX);

        g.setColour(ui::Palette::kPhosphor.withAlpha(0.28f));
        g.fillRect(insertX - 3.5f, srcBounds.getY(), 7.0f, srcBounds.getHeight());
        g.setColour(ui::Palette::kPhosphorBright);
        g.fillRect(insertX - 1.2f, srcBounds.getY() - 2.0f, 2.4f, srcBounds.getHeight() + 4.0f);
    }

    const int modId = displayedOrder_[static_cast<size_t>(dragSourceSlot_)];
    const float pillW = 128.0f;
    const float pillH = 26.0f;
    const float pillX = juce::jlimit(12.0f, static_cast<float>(getWidth()) - pillW - 12.0f, dragCurrentX_ - pillW * 0.5f);
    const float pillY = srcBounds.getY() + 3.0f;
    const juce::Rectangle<float> pill(pillX, pillY, pillW, pillH);

    g.setColour(juce::Colour(0xf20a130d));
    g.fillRoundedRectangle(pill, 4.0f);
    g.setColour(ui::Palette::kPhosphorBright);
    g.drawRoundedRectangle(pill.reduced(0.5f), 4.0f, 1.3f);
    g.setFont(ui::makeRetroFont(10.5f, true));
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
        moduleLeds_[static_cast<size_t>(modId)].button->setBounds(mx + 9, modY + 6, 20, 20);
    }

    auto colX = [&](size_t modId) { return static_cast<int>(moduleBounds_[modId].getX()); };
    const int innerW = colW - 20; // 155 px
    const int dispY = modY + 36;
    const int dispH = 60;

    // 0 — tape [0..6]
    {
        const int x = colX(0) + 10;
        tapeReelDisplay_.setBounds(x, dispY, innerW, dispH);
        tapePersCombo_.box->setBounds(x, dispY + 66, innerW, 22);
        tapeSpeedCombo_.box->setBounds(x, dispY + 92, innerW, 21);

        placeKnob(*moduleKnobs_[0], x, dispY + 120, 48, 58);      // bias
        placeKnob(*moduleKnobs_[1], x + 53, dispY + 120, 48, 58); // drive
        placeKnob(*moduleKnobs_[5], x + 106, dispY + 120, 48, 58);// comp

        placeKnob(*moduleKnobs_[2], x, dispY + 183, 48, 58);      // low
        placeKnob(*moduleKnobs_[3], x + 53, dispY + 183, 48, 58); // high
        placeKnob(*moduleKnobs_[4], x + 106, dispY + 183, 48, 58);// harm
        placeKnob(*moduleKnobs_[6], x + 51, dispY + 244, 52, 56); // mix
    }

    // 1 — sampler [7..11] + native spec snap button
    {
        const int x = colX(1) + 10;
        samplerLcdDisplay_.setBounds(x, dispY, innerW, dispH);
        samplerModelCombo_.box->setBounds(x, dispY + 66, 104, 22);
        samplerSnapBtn_.setBounds(x + 108, dispY + 66, 47, 22);

        placeKnob(*moduleKnobs_[7], x + 4, dispY + 96, 70, 68);   // bits
        placeKnob(*moduleKnobs_[8], x + 81, dispY + 96, 70, 68);  // rate

        placeKnob(*moduleKnobs_[9], x, dispY + 172, 48, 60);      // recon
        placeKnob(*moduleKnobs_[10], x + 53, dispY + 172, 48, 60);// alias
        placeKnob(*moduleKnobs_[11], x + 106, dispY + 172, 48, 60);// resmpl

        samplerQuantCombo_.box->setBounds(x, dispY + 242, innerW, 22);
        spOutCombo_.box->setBounds(x, dispY + 270, innerW, 22);
    }

    // 2 — saturation [12..16]
    {
        const int x = colX(2) + 10;
        tubeGlowDisplay_.setBounds(x, dispY, innerW, dispH);
        satModelCombo_.box->setBounds(x, dispY + 66, innerW, 22);

        placeKnob(*moduleKnobs_[12], x + 8, dispY + 106, 64, 68);  // drive
        placeKnob(*moduleKnobs_[13], x + 83, dispY + 106, 64, 68); // char

        placeKnob(*moduleKnobs_[14], x, dispY + 194, 48, 64);      // even
        placeKnob(*moduleKnobs_[15], x + 53, dispY + 194, 48, 64); // odd
        placeKnob(*moduleKnobs_[16], x + 106, dispY + 194, 48, 64);// mix
    }

    // 3 — tone [17..25] (3x3 spacious grid)
    {
        const int x = colX(3) + 10;
        eqCurveDisplay_.setBounds(x, dispY, innerW, dispH);
        tonePlaceCombo_.box->setBounds(x, dispY + 66, innerW, 22);

        placeKnob(*moduleKnobs_[17], x, dispY + 95, 48, 62);        // low
        placeKnob(*moduleKnobs_[18], x + 53, dispY + 95, 48, 62);   // mid
        placeKnob(*moduleKnobs_[19], x + 106, dispY + 95, 48, 62);  // high

        placeKnob(*moduleKnobs_[20], x, dispY + 163, 48, 62);       // hpf
        placeKnob(*moduleKnobs_[21], x + 53, dispY + 163, 48, 62);  // lpf
        placeKnob(*moduleKnobs_[22], x + 106, dispY + 163, 48, 62); // res (Q)

        placeKnob(*moduleKnobs_[23], x, dispY + 231, 48, 62);       // mid hz
        placeKnob(*moduleKnobs_[24], x + 53, dispY + 231, 48, 62);  // lo emph
        placeKnob(*moduleKnobs_[25], x + 106, dispY + 231, 48, 62); // hf soft
    }

    // 4 — dynamics [26..30] + ratio / sc hpf / ext sidechain
    {
        const int x = colX(4) + 10;
        grMeter_.setBounds(x, dispY, innerW, dispH);
        dynRatioCombo_.box->setBounds(x, dispY + 66, 56, 21);
        dynScHpfBtn_.setBounds(x + 59, dispY + 66, 52, 21);
        dynExtScBtn_.setBounds(x + 114, dispY + 66, 41, 21);

        placeKnob(*moduleKnobs_[26], x + 46, dispY + 94, 62, 60);  // comp
        placeKnob(*moduleKnobs_[27], x + 4, dispY + 158, 70, 64);  // attack
        placeKnob(*moduleKnobs_[28], x + 81, dispY + 158, 70, 64); // release
        placeKnob(*moduleKnobs_[29], x + 10, dispY + 228, 62, 60); // density
        placeKnob(*moduleKnobs_[30], x + 83, dispY + 228, 62, 60); // mix
    }

    // 5 — movement [31..37] + vintage noise flavor selector
    {
        const int x = colX(5) + 10;
        movementWaveDisplay_.setBounds(x, dispY, innerW, dispH);
        movNoiseFlavorCombo_.box->setBounds(x, dispY + 66, innerW, 21);

        placeKnob(*moduleKnobs_[31], x, dispY + 95, 48, 58);       // wow
        placeKnob(*moduleKnobs_[32], x + 53, dispY + 95, 48, 58);  // flut
        placeKnob(*moduleKnobs_[33], x + 106, dispY + 95, 48, 58); // drift

        placeKnob(*moduleKnobs_[34], x + 8, dispY + 160, 64, 60);  // noise
        placeKnob(*moduleKnobs_[35], x + 83, dispY + 160, 64, 60); // jitter

        placeKnob(*moduleKnobs_[36], x + 8, dispY + 226, 64, 60);  // width
        placeKnob(*moduleKnobs_[37], x + 81, dispY + 226, 70, 68); // seed
    }
}

void CratewarmerAudioProcessorEditor::resized()
{
    // 1. Top utility bar (1120 px wide, balanced spacing with undo/redo, hq, scale, about, bypass)
    prevPresetBtn_.setBounds(254, 17, 22, 26);
    presetDisplayBtn_.setBounds(279, 17, 178, 26);
    nextPresetBtn_.setBounds(460, 17, 22, 26);

    savePresetBtn_.setBounds(490, 17, 42, 26);
    dupPresetBtn_.setBounds(535, 17, 36, 26);
    resetBtn_.setBounds(574, 17, 46, 26);

    undoBtn_.setBounds(628, 17, 42, 26);
    redoBtn_.setBounds(673, 17, 42, 26);

    slotABtn_.setBounds(724, 17, 24, 26);
    slotBBtn_.setBounds(751, 17, 24, 26);
    copySlotBtn_.setBounds(778, 17, 34, 26);

    hqBtn_.setBounds(822, 17, 56, 26);
    scaleBtn_.setBounds(882, 17, 46, 26);
    aboutBtn_.setBounds(932, 17, 50, 26);
    bypassBtn_.setBounds(996, 17, 104, 26);

    // 2. Pre-chain Vintage Pitch & Tune 1U CRT rack strip
    pitchStripBounds_ = { 10.0f, 58.0f, static_cast<float>(getWidth() - 20), 58.0f };
    pitchLed_.button->setBounds(20, 77, 20, 20);
    pitchTunerDisplay_.setBounds(148, 66, 204, 42);
    pitchModeCombo_.box->setBounds(362, 77, 86, 22);

    placeKnob(*pitchKnobs_[0], 464, 62, 68, 52); // semi
    placeKnob(*pitchKnobs_[1], 542, 62, 68, 52); // cents
    placeKnob(*pitchKnobs_[2], 620, 62, 68, 52); // formant

    pitchKeyCombo_.box->setBounds(716, 77, 62, 22);
    pitchScaleCombo_.box->setBounds(786, 77, 94, 22);
    placeKnob(*pitchKnobs_[3], 892, 62, 68, 52); // retune

    // 3. 6 Draggable Module bays
    layoutModuleBays();

    // 4. Master / post-chain & output metering deck
    masterDeckBounds_ = { 10.0f, 476.0f, static_cast<float>(getWidth() - 20), 160.0f };

    topSliders_[0]->setBounds(34, 508, 96, 96);
    topLabels_[0]->setBounds(34, 607, 96, 13);

    const int coreStartX = 166;
    const int coreStep = 106;
    for (size_t i = 0; i < 5; ++i)
    {
        const int cx = coreStartX + static_cast<int>(i) * coreStep + 50;
        topSliders_[i + 1]->setBounds(cx - 30, 486, 60, 50);
        topLabels_[i + 1]->setBounds(cx - 36, 536, 72, 12);
    }

    fxDeckBounds_ = { 162.0f, 554.0f, 532.0f, 72.0f };
    fxSyncBtn_.setBounds(168, 582, 48, 24);
    const int fxStartX = 232;
    const int fxStep = 114;
    for (size_t i = 0; i < 4; ++i)
    {
        const int cx = fxStartX + static_cast<int>(i) * fxStep + 54;
        topSliders_[i + 6]->setBounds(cx - 30, 559, 60, 49);
        topLabels_[i + 6]->setBounds(cx - 36, 608, 72, 12);
    }

    // Studio metering, headroom & mono/bass-mono deck
    vuL_.setBounds(710, 488, 114, 74);
    vuR_.setBounds(832, 488, 114, 74);
    outputTelemetry_.setBounds(710, 566, 236, 32);
    autoGainBtn_.setBounds(710, 603, 75, 22);
    softClipBtn_.setBounds(790, 603, 75, 22);
    stereoModeBtn_.setBounds(870, 603, 76, 22);

    inputTrimLabel_.setBounds(958, 488, 70, 11);
    inputTrimSlider_.setBounds(958, 499, 70, 52);

    outputGainLabel_.setBounds(958, 558, 70, 11);
    outputGainSlider_.setBounds(958, 569, 70, 52);

    ledMeter_.setBounds(1038, 488, 52, 137);

    rebuildCachedBackground();

    if (presetOverlay_)
        presetOverlay_->setBounds(getLocalBounds());
    if (saveOverlay_)
        saveOverlay_->setBounds(getLocalBounds());
    if (aboutOverlay_)
        aboutOverlay_->setBounds(getLocalBounds());
}
} // namespace cratewarmer
