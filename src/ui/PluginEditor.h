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
 * Dusty phosphor green 1988 drum-sampler UI for CRATEWARMER (by Crates).
 * - Always uppercase "CRATEWARMER" + 3D angled milk crate logo, NO tagline.
 * - All-lowercase Menlo monospace typography across controls, meters, and overlays.
 * - Clean top-to-bottom signal flow:
 *     Pre-chain Pitch & Tune 1U CRT rack -> 6 draggable module bays (left -> right)
 *     -> Master / post-chain & studio metering deck.
 * - Static background caching for silky-smooth 30 Hz audio-reactive CRT visuals.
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

    MiniKnob& makeKnob(const char* paramId, const juce::String& title, bool showTextBox = false);
    ComboItem makeCombo(const char* paramId, const juce::StringArray& items);
    PowerLed makePowerLed(const char* paramId);
    void placeKnob(MiniKnob& k, int x, int y, int w, int h);
    void layoutModuleBays();
    void rebuildCachedBackground();
    [[nodiscard]] int hitTestModuleHeaderSlot(juce::Point<float> pos) const noexcept;
    void updatePresetLabel();
    void updateStereoModeButton();
    void updateHqButton();
    void updateFxSyncButton();
    void updateDynScHpfButton();
    void updateUndoRedoButtons();
    void snapSamplerToNativeSpec();
    void cycleVuCalibration();
    void togglePresetBrowser(bool show);
    void toggleAboutOverlay(bool show);
    void toggleSaveOverlay(bool show);
    void timerCallback() override;

    CratewarmerAudioProcessor& processor_;
    ui::CratewarmerLookAndFeel lookAndFeel_;
    juce::Image steelTexture_;
    juce::Image cachedBg_;

    // Top bar
    juce::TextButton prevPresetBtn_{ "<" };
    juce::TextButton presetDisplayBtn_{ "init - clean" };
    juce::TextButton nextPresetBtn_{ ">" };
    juce::TextButton savePresetBtn_{ "save" };
    juce::TextButton dupPresetBtn_{ "dup" };
    juce::TextButton resetBtn_{ "reset" };
    juce::TextButton undoBtn_{ "undo" };
    juce::TextButton redoBtn_{ "redo" };
    juce::TextButton slotABtn_{ "a" };
    juce::TextButton slotBBtn_{ "b" };
    juce::TextButton copySlotBtn_{ "a>b" };
    juce::TextButton hqBtn_{ "hq 1x" };
    juce::TextButton scaleBtn_{ "100%" };
    juce::TextButton aboutBtn_{ "about" };
    juce::ToggleButton bypassBtn_{ "bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt_;
    int scaleMode_ = 1; // 0=85%, 1=100%, 2=115%

    // Pre-chain Vintage Pitch & Tune 1U CRT rack strip
    PowerLed pitchLed_;
    bool pitchEnabledState_ = false;
    ui::PitchTunerDisplay pitchTunerDisplay_;
    ComboItem pitchModeCombo_;
    ComboItem pitchKeyCombo_;
    ComboItem pitchScaleCombo_;
    std::vector<std::unique_ptr<MiniKnob>> pitchKnobs_; // [0]=semi, [1]=cents, [2]=formant, [3]=retune

    // Master / post-chain global strip (bottom deck):
    // [0] texture, [1..5] warmth, crunch, weight, tone, mix, [6..9] ghost, ring, warp, sub
    std::array<std::unique_ptr<juce::Slider>, 10> topSliders_;
    std::array<std::unique_ptr<juce::Label>, 10> topLabels_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> topAtts_;
    juce::TextButton fxSyncBtn_{ "free" };

    ui::VuMeterComponent vuL_{ "l" };
    ui::VuMeterComponent vuR_{ "r" };
    int vuRefMode_ = 0; // 0=-18 dBFS, 1=-14 dBFS, 2=-12 dBFS
    ui::OutputTelemetryDisplay outputTelemetry_;
    ui::LedBarMeterComponent ledMeter_;
    juce::ToggleButton autoGainBtn_{ "auto" };
    juce::ToggleButton softClipBtn_{ "clip" };
    juce::TextButton stereoModeBtn_{ "stereo" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> softClipAtt_;
    juce::Slider inputTrimSlider_;
    juce::Slider outputGainSlider_;
    juce::Label inputTrimLabel_{ {}, "input" };
    juce::Label outputGainLabel_{ {}, "output" };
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
    ComboItem tapeSpeedCombo_;
    ComboItem samplerModelCombo_;
    juce::TextButton samplerSnapBtn_{ "snap" };
    ComboItem samplerQuantCombo_;
    ComboItem spOutCombo_;
    ComboItem satModelCombo_;
    ComboItem tonePlaceCombo_;
    ComboItem dynRatioCombo_;
    ComboItem movNoiseFlavorCombo_;
    juce::TextButton dynScHpfBtn_{ "sc 90" };
    juce::ToggleButton dynExtScBtn_{ "ext" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dynExtScAtt_;

    std::vector<std::unique_ptr<MiniKnob>> moduleKnobs_;

    // Reusable UI-thread scratch buffers for lock-free audio visualization (zero heap allocations)
    std::array<float, dsp::CratewarmerEngine::kScopeSize> samplerWaveScratch_{};
    std::array<float, dsp::CratewarmerEngine::kSpecSize> toneSpecScratch_{};

    // Full CRT Overlays (Preset Browser, Save Preset, About)
    std::unique_ptr<ui::PresetBrowserOverlay> presetOverlay_;
    std::unique_ptr<ui::SavePresetOverlay> saveOverlay_;
    std::unique_ptr<ui::AboutOverlay> aboutOverlay_;

    // Hover helper text window (parented inside the editor for clean DAW compatibility)
    juce::TooltipWindow tooltipWindow_{ this, 380 };

    // Cached panel geometry
    juce::Rectangle<float> pitchStripBounds_;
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
