#pragma once

#include "dsp/engine/ChonkboxEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace chonkbox
{
class ChonkboxAudioProcessor final : public juce::AudioProcessor
{
public:
    ChonkboxAudioProcessor();
    ~ChonkboxAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CHONKBOX"; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int index) override { juce::ignoreUnused(index); }
    const juce::String getProgramName(int index) override
    {
        juce::ignoreUnused(index);
        return "Balanced Vintage";
    }
    void changeProgramName(int index, const juce::String& newName) override
    {
        juce::ignoreUnused(index, newName);
    }

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const noexcept { return apvts_; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void syncEngineParams() noexcept;

    juce::AudioProcessorValueTreeState apvts_;
    std::atomic<float>* inputGainParam_ = nullptr;
    std::atomic<float>* outputGainParam_ = nullptr;
    std::atomic<float>* mixParam_ = nullptr;
    std::atomic<float>* bypassParam_ = nullptr;

    std::atomic<float>* samplerEnabledParam_ = nullptr;
    std::atomic<float>* samplerModelParam_ = nullptr;
    std::atomic<float>* samplerBitDepthParam_ = nullptr;
    std::atomic<float>* samplerRateHzParam_ = nullptr;
    std::atomic<float>* samplerReconParam_ = nullptr;
    std::atomic<float>* samplerAliasParam_ = nullptr;
    std::atomic<float>* samplerQuantModeParam_ = nullptr;
    std::atomic<float>* sp1200OutModeParam_ = nullptr;

    dsp::ChonkboxEngine engine_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChonkboxAudioProcessor)
};
} // namespace chonkbox
