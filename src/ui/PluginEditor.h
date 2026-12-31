#pragma once

#include "dsp/engine/CratewarmerEngine.h"
#include "ui/AboutOverlay.h"
#include "ui/CratewarmerLookAndFeel.h"
#include "ui/HardwareDisplays.h"
#include "ui/PresetBrowserOverlay.h"
#include "ui/SavePresetOverlay.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

namespace cratewarmer
{
class CratewarmerAudioProcessor;

/**
 * Tactile Minimalist Akai MPC60 II UI for CRATEWARMER (by Crates).
 * - Always uppercase pure vintage "CRATEWARMER" wordmark (Option A — no logo, no tagline).
 * - 100% vector Retina rendering (zero low-res raster caching).
 * - All-lowercase Menlo monospace typography across controls, meters, and overlays.
 */
class CratewarmerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit CratewarmerAudioProcessorEditor(CratewarmerAudioProcessor& proc);
    ~CratewarmerAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    struct MiniKnob
    {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    struct HorizontalMixFader
    {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> nameLabel;
        std::unique_ptr<juce::Label> pctLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    struct ComboItem
    {
        std::unique_ptr<juce::ComboBox> box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };

    struct PowerLed
    {
        std::unique_ptr<juce::ToggleButton> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    };

    MiniKnob& makeKnob(const char* paramId,
                       const juce::String& title,
                       const juce::String& knobStyle = "pad",
                       bool bipolar = false,
                       bool showTextBox = false);
    HorizontalMixFader makeHorizontalMixFader(const char* paramId, const juce::String& title, const juce::String& tip);
    ComboItem makeCombo(const char* paramId, const juce::StringArray& items);
    PowerLed makePowerLed(const char* paramId);
    void placeKnob(MiniKnob& k, int x, int y, int w, int h, int knobHeightOverride = 0);
    void placeHorizontalFader(HorizontalMixFader& f, int x, int y, int w);
    void layoutModuleBays();
    [[nodiscard]] int hitTestModuleHeaderSlot(juce::Point<float> pos) const noexcept;
    void updatePresetLabel();
    void updateUndoRedoButtons();
    void snapSamplerToNativeSpec();
    void cycleVuCalibration();
    void togglePresetBrowser(bool show);
    void toggleAboutOverlay(bool show);
    void toggleSaveOverlay(bool show);
    void timerCallback() override;

    CratewarmerAudioProcessor& processor_;
    ui::CratewarmerLookAndFeel lookAndFeel_;

    // 3-Zone Dark Charcoal Top Bar
    juce::TextButton prevPresetBtn_{ "<" };
    juce::TextButton presetDisplayBtn_{ "init - clean" };
    juce::TextButton nextPresetBtn_{ ">" };
    juce::TextButton savePresetBtn_{ "save" };
    juce::TextButton dupPresetBtn_{ "dup" };
    juce::TextButton resetBtn_{ "reset" };
    juce::TextButton undoBtn_{ "undo" };
    juce::TextButton redoBtn_{ "redo" };
    ui::SegmentedSwitch slotSwitch_{ { "a", "b" }, ui::SegmentedSwitch::Style::DarkCrimson };
    juce::TextButton copySlotBtn_{ "a>b" };
    ui::SegmentedSwitch hqSwitch_{ { "1x", "2x", "4x" }, ui::SegmentedSwitch::Style::DarkTeal };
    juce::ComboBox scaleCombo_;
    juce::TextButton aboutBtn_{ "about" };
    juce::ToggleButton bypassBtn_{ "bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt_;

    // Pre-chain Vintage Pitch & Tune 1U Strip
    PowerLed pitchLed_;
    bool pitchEnabledState_ = false;
    ui::PitchTunerDisplay pitchTunerDisplay_;
    ui::SegmentedSwitch pitchModeSwitch_{ { "grain", "clean", "tune" }, ui::SegmentedSwitch::Style::LightTeal };
    ui::SemitoneStepper pitchSemiStepper_;
    ComboItem pitchKeyCombo_;
    ComboItem pitchScaleCombo_;
    std::vector<std::unique_ptr<MiniKnob>> pitchKnobs_; // [0]=cents, [1]=formant, [2]=retune

    // Master / post-chain global strip (bottom deck):
    // [0] texture (crimson hero), [1..5] warmth, crunch, weight, tone, mix, [6..9] ghost, warp, ring, sub
    std::array<std::unique_ptr<juce::Slider>, 10> topSliders_;
    std::array<std::unique_ptr<juce::Label>, 10> topLabels_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> topAtts_;

    // Dark FX Island timing bay: free|sync switch + rotary free ms knob OR synced division dropdown
    ui::SegmentedSwitch fxSyncToggle_{ { "free", "sync" }, ui::SegmentedSwitch::Style::DarkTeal };
    juce::Slider fxFreeMsSlider_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fxFreeMsAtt_;
    juce::ComboBox fxDivCombo_;
    int lastSyncDiv_ = 2; // defaults to 1/8 when toggling Free -> Sync

    ui::VuMeterComponent vuL_{ "l" };
    ui::VuMeterComponent vuR_{ "r" };
    int vuRefMode_ = 0; // 0=-18 dBFS, 1=-14 dBFS, 2=-12 dBFS
    ui::OutputTelemetryDisplay outputTelemetry_;
    ui::LedBarMeterComponent ledMeter_;
    ui::SegmentedSwitch autoGainSwitch_{ { "off", "punch", "0db" }, ui::SegmentedSwitch::Style::LightTeal };
    juce::ToggleButton softClipBtn_{ "clip" };
    ui::SegmentedSwitch stereoSwitch_{ { "st", "sub", "m" }, ui::SegmentedSwitch::Style::LightTeal };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> softClipAtt_;

    // Vertical console faders for Input & Output directly beside Stereo LED meter
    juce::Slider inputTrimSlider_;
    juce::Slider outputGainSlider_;
    juce::Label inputTrimLabel_{ {}, "in" };
    juce::Label outputGainLabel_{ {}, "out" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAtt_;

    // 6 Draggable Module bays
    std::array<PowerLed, 6> moduleLeds_;
    std::array<bool, 6> moduleEnabledState_{};
    std::array<int, 6> displayedOrder_{ 0, 1, 2, 3, 4, 5 };
    ui::TapeReelDisplay tapeReelDisplay_;
    ui::SamplerLcdDisplay samplerLcdDisplay_;
    ui::TubeGlowDisplay tubeGlowDisplay_;
    ui::EqCurveDisplay eqCurveDisplay_;
    ui::GrArcMeterComponent grMeter_;
    ui::MovementWaveDisplay movementWaveDisplay_;

    ComboItem tapePersCombo_;
    ui::SegmentedSwitch tapeSpeedSwitch_{ { "7.5", "15 ips", "30" }, ui::SegmentedSwitch::Style::LightTeal };
    ui::SegmentedSwitch samplerModelSwitch_{ { "sp12", "mpc60", "s950" }, ui::SegmentedSwitch::Style::LightTeal };
    juce::TextButton samplerSnapBtn_{ "snap" };
    ComboItem samplerQuantCombo_;
    ComboItem spOutCombo_;
    ui::SpecBadgeDisplay samplerSpecBadge_;
    ComboItem satModelCombo_;
    ui::SegmentedSwitch tonePlaceSwitch_{ { "pre", "split", "post" }, ui::SegmentedSwitch::Style::LightTeal, { 0, 2, 1 } };
    ComboItem dynRatioCombo_;
    ComboItem dynScHpfCombo_;
    juce::ToggleButton dynExtScBtn_{ "ext" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dynExtScAtt_;
    ComboItem movNoiseFlavorCombo_;

    // Horizontal micro-faders (Tape/Sat/Dyn parallel mix + Movement grouped Noise level)
    HorizontalMixFader tapeMixFader_;
    HorizontalMixFader satMixFader_;
    HorizontalMixFader dynMixFader_;
    HorizontalMixFader movNoiseFader_;

    // Deterministic Seed LCD badge + one-click re-roll button in Movement
    juce::Label movSeedLabel_{ {}, "seed" };
    ui::SeedRerollControl movSeedControl_;

    // Module rotary knobs:
    // tape [0..5]: bias, drive, low, high, harm, comp
    // sampler [6..10]: bits, rate, recon, alias, resmpl
    // saturation [11..14]: drive, char, even, odd
    // tone [15..23]: low, mid, high, hpf, lpf, res, mid hz, lo emph, hf soft
    // dynamics [24..27]: comp, attack, release, density
    // movement [28..32]: wow, flut, drift, jitter, width
    std::vector<std::unique_ptr<MiniKnob>> moduleKnobs_;

    // Reusable UI-thread scratch buffers for lock-free audio visualization
    std::array<float, dsp::CratewarmerEngine::kScopeSize> samplerWaveScratch_{};
    std::array<float, dsp::CratewarmerEngine::kSpecSize> toneSpecScratch_{};

    // Matching MPC60 II Overlays
    std::unique_ptr<ui::PresetBrowserOverlay> presetOverlay_;
    std::unique_ptr<ui::SavePresetOverlay> saveOverlay_;
    std::unique_ptr<ui::AboutOverlay> aboutOverlay_;

    juce::TooltipWindow tooltipWindow_{ this, 380 };

    // Cached panel geometry
    juce::Rectangle<float> pitchStripBounds_;
    juce::Rectangle<float> autoTuneBoxBounds_;
    juce::Rectangle<float> movNoiseBoxBounds_;
    std::array<juce::Rectangle<float>, 6> slotBounds_{};   // indexed by visual slot 0..5
    std::array<juce::Rectangle<float>, 6> moduleBounds_{}; // indexed by module id 0..5
    juce::Rectangle<float> masterDeckBounds_;
    juce::Rectangle<float> fxDeckBounds_;

    // Drag-to-reorder state for the 6 module bays
    int dragSourceSlot_ = -1;
    int dragTargetSlot_ = -1;
    float dragStartX_ = 0.0f;
    float dragCurrentX_ = 0.0f;
    bool dragActive_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CratewarmerAudioProcessorEditor)
};
} // namespace cratewarmer
