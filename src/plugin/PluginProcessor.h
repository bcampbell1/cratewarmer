#pragma once

#include "dsp/engine/CratewarmerEngine.h"
#include "plugin/PresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace cratewarmer
{
class CratewarmerAudioProcessor final : public juce::AudioProcessor
{
public:
    CratewarmerAudioProcessor();
    ~CratewarmerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CRATEWARMER"; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override
    {
        juce::ignoreUnused(index, newName);
    }

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const noexcept { return apvts_; }
    juce::UndoManager& getUndoManager() noexcept { return undoManager_; }
    PresetManager& getPresetManager() noexcept { return presetManager_; }

    // A/B state comparison slots
    void selectSlotA();
    void selectSlotB();
    void copyActiveSlotToOther();
    [[nodiscard]] bool isSlotBActive() const noexcept { return slotBActive_; }

    // Signal chain module order (curated presets 0..5 or drag-and-drop Custom = 6)
    [[nodiscard]] std::array<int, 6> getModuleOrder() const noexcept;
    void setCustomModuleOrder(const std::array<int, 6>& newOrder);
    void syncCustomOrderFromTree() noexcept;

    [[nodiscard]] float getGainReductionDb() const noexcept { return engine_.getGainReductionDb(); }
    [[nodiscard]] dsp::MeterSnapshot getMeters() const noexcept { return engine_.getMeters(); }
    [[nodiscard]] dsp::PitchTelemetry getPitchTelemetry() const noexcept { return engine_.getPitchTelemetry(); }
    /** Call on the message thread to propagate any latency change (e.g., Movement pitch-mod PDC) to the host. */
    void syncHostLatency();
    void copySamplerWaveform(std::array<float, dsp::CratewarmerEngine::kScopeSize>& out) const noexcept
    {
        engine_.copySamplerWaveform(out);
    }
    void copyToneSpectrumBuffer(std::array<float, dsp::CratewarmerEngine::kSpecSize>& out) const noexcept
    {
        engine_.copyToneSpectrumBuffer(out);
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void syncEngineParams() noexcept;
    [[nodiscard]] float loadParam(const std::atomic<float>* p, float fallback) const noexcept;

    juce::UndoManager undoManager_;
    juce::AudioProcessorValueTreeState apvts_;

    // Global
    std::atomic<float>* inputGainParam_ = nullptr;
    std::atomic<float>* outputGainParam_ = nullptr;
    std::atomic<float>* mixParam_ = nullptr;
    std::atomic<float>* bypassParam_ = nullptr;
    std::atomic<float>* routingParam_ = nullptr;
    std::atomic<float>* autoGainParam_ = nullptr;
    std::atomic<float>* softClipParam_ = nullptr;
    std::atomic<float>* stereoModeParam_ = nullptr;
    std::atomic<float>* hqModeParam_ = nullptr;
    std::atomic<float>* fxSyncParam_ = nullptr;
    std::atomic<float>* fxFreeMsParam_ = nullptr;

    // Global post-chain controls
    std::atomic<float>* macroTextureParam_ = nullptr;
    std::atomic<float>* macroWarmthParam_ = nullptr;
    std::atomic<float>* macroCrunchParam_ = nullptr;
    std::atomic<float>* macroGhostParam_ = nullptr;
    std::atomic<float>* macroRingParam_ = nullptr;
    std::atomic<float>* macroWarpParam_ = nullptr;
    std::atomic<float>* macroSubParam_ = nullptr;
    std::atomic<float>* macroWeightParam_ = nullptr;
    std::atomic<float>* macroToneParam_ = nullptr;

    // Tape
    std::atomic<float>* tapeEnabledParam_ = nullptr;
    std::atomic<float>* tapePersonalityParam_ = nullptr;
    std::atomic<float>* tapeSpeedParam_ = nullptr;
    std::atomic<float>* tapeDriveParam_ = nullptr;
    std::atomic<float>* tapeBiasParam_ = nullptr;
    std::atomic<float>* tapeHarmonicsParam_ = nullptr;
    std::atomic<float>* tapeLowEmphParam_ = nullptr;
    std::atomic<float>* tapeHighEmphParam_ = nullptr;
    std::atomic<float>* tapeCompParam_ = nullptr;
    std::atomic<float>* tapeMixParam_ = nullptr;

    // Sampler
    std::atomic<float>* samplerEnabledParam_ = nullptr;
    std::atomic<float>* samplerModelParam_ = nullptr;
    std::atomic<float>* samplerBitDepthParam_ = nullptr;
    std::atomic<float>* samplerRateHzParam_ = nullptr;
    std::atomic<float>* samplerReconParam_ = nullptr;
    std::atomic<float>* samplerAliasParam_ = nullptr;
    std::atomic<float>* samplerResampleParam_ = nullptr;
    std::atomic<float>* samplerQuantModeParam_ = nullptr;
    std::atomic<float>* sp1200OutModeParam_ = nullptr;

    // Saturation
    std::atomic<float>* satEnabledParam_ = nullptr;
    std::atomic<float>* satModelParam_ = nullptr;
    std::atomic<float>* satDriveParam_ = nullptr;
    std::atomic<float>* satCharacterParam_ = nullptr;
    std::atomic<float>* satEvenParam_ = nullptr;
    std::atomic<float>* satOddParam_ = nullptr;
    std::atomic<float>* satMixParam_ = nullptr;

    // Tone
    std::atomic<float>* toneEnabledParam_ = nullptr;
    std::atomic<float>* tonePlacementParam_ = nullptr;
    std::atomic<float>* toneLowDbParam_ = nullptr;
    std::atomic<float>* toneMidDbParam_ = nullptr;
    std::atomic<float>* toneMidHzParam_ = nullptr;
    std::atomic<float>* toneHighDbParam_ = nullptr;
    std::atomic<float>* toneHpfHzParam_ = nullptr;
    std::atomic<float>* toneLpfHzParam_ = nullptr;
    std::atomic<float>* toneLpfResParam_ = nullptr;
    std::atomic<float>* toneLowEmphParam_ = nullptr;
    std::atomic<float>* toneHfSoftenParam_ = nullptr;

    // Dynamics
    std::atomic<float>* dynEnabledParam_ = nullptr;
    std::atomic<float>* dynCompParam_ = nullptr;
    std::atomic<float>* dynRatioParam_ = nullptr;
    std::atomic<float>* dynScHpfParam_ = nullptr;
    std::atomic<float>* dynExtScParam_ = nullptr;
    std::atomic<float>* dynAttackMsParam_ = nullptr;
    std::atomic<float>* dynReleaseMsParam_ = nullptr;
    std::atomic<float>* dynDensityParam_ = nullptr;
    std::atomic<float>* dynMixParam_ = nullptr;

    // Movement
    std::atomic<float>* movEnabledParam_ = nullptr;
    std::atomic<float>* movWowParam_ = nullptr;
    std::atomic<float>* movFlutterParam_ = nullptr;
    std::atomic<float>* movDriftParam_ = nullptr;
    std::atomic<float>* movNoiseParam_ = nullptr;
    std::atomic<float>* movNoiseFlavorParam_ = nullptr;
    std::atomic<float>* movClockInstabParam_ = nullptr;
    std::atomic<float>* movWidthParam_ = nullptr;
    std::atomic<float>* movSeedParam_ = nullptr;

    // Pitch & Tune
    std::atomic<float>* pitchEnabledParam_ = nullptr;
    std::atomic<float>* pitchModeParam_ = nullptr;
    std::atomic<float>* pitchSemitonesParam_ = nullptr;
    std::atomic<float>* pitchCentsParam_ = nullptr;
    std::atomic<float>* pitchFormantParam_ = nullptr;
    std::atomic<float>* pitchKeyParam_ = nullptr;
    std::atomic<float>* pitchScaleParam_ = nullptr;
    std::atomic<float>* pitchRetuneParam_ = nullptr;

    dsp::CratewarmerEngine engine_;
    PresetManager presetManager_;

    std::array<std::atomic<int>, 6> customOrder_{ { 0, 1, 2, 3, 4, 5 } };
    std::atomic<int> desiredLatencySamples_{ 0 };
    double hostBpm_ = 120.0;

    juce::ValueTree slotAState_;
    juce::ValueTree slotBState_;
    bool slotBActive_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CratewarmerAudioProcessor)
};
} // namespace cratewarmer
