#include "plugin/PluginProcessor.h"
#include "dsp/core/Safety.h"
#include "plugin/ParameterIDs.h"
#include "ui/PluginEditor.h"

#include <memory>

namespace chonkbox
{
namespace
{
constexpr int kMaxSupportedChannels = 2;
constexpr int kStateSchemaVersion = 1;
} // namespace

ChonkboxAudioProcessor::ChonkboxAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "CHONKBOX_STATE", createParameterLayout())
{
    inputGainParam_ = apvts_.getRawParameterValue(params::kInputGainDb);
    outputGainParam_ = apvts_.getRawParameterValue(params::kOutputGainDb);
    mixParam_ = apvts_.getRawParameterValue(params::kMix);
    bypassParam_ = apvts_.getRawParameterValue(params::kBypass);
}

juce::AudioProcessorValueTreeState::ParameterLayout ChonkboxAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    auto dbFormat = [](float value, int) {
        if (value <= dsp::kMinGainDb + 0.01f)
            return juce::String("-inf dB");
        return juce::String(value, 1) + " dB";
    };

    auto percentFormat = [](float value, int) {
        return juce::String(static_cast<int>(std::lround(value * 100.0f))) + " %";
    };

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kInputGainDb, 1 },
        "Input Gain",
        juce::NormalisableRange<float>{ dsp::kMinGainDb, dsp::kMaxGainDb, 0.1f },
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbFormat)));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kOutputGainDb, 1 },
        "Output Gain",
        juce::NormalisableRange<float>{ dsp::kMinGainDb, dsp::kMaxGainDb, 0.1f },
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbFormat)));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kMix, 1 },
        "Mix",
        juce::NormalisableRange<float>{ 0.0f, 1.0f, 0.001f },
        1.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(percentFormat)));

    layout.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ params::kBypass, 1 },
        "Bypass",
        false));

    return { layout.begin(), layout.end() };
}

void ChonkboxAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const int numChannels = juce::jlimit(1, kMaxSupportedChannels, getTotalNumOutputChannels());
    syncEngineParams();
    engine_.prepare(sampleRate, samplesPerBlock, numChannels);
    setLatencySamples(engine_.getLatencySamples());
}

void ChonkboxAudioProcessor::releaseResources()
{
    engine_.reset();
}

bool ChonkboxAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainOut == juce::AudioChannelSet::mono()
        || mainOut == juce::AudioChannelSet::stereo();
}

void ChonkboxAudioProcessor::syncEngineParams() noexcept
{
    dsp::PassThroughEngine::Params p;
    p.inputGainDb = inputGainParam_ != nullptr ? inputGainParam_->load(std::memory_order_relaxed) : 0.0f;
    p.outputGainDb = outputGainParam_ != nullptr ? outputGainParam_->load(std::memory_order_relaxed) : 0.0f;
    p.mix = mixParam_ != nullptr ? mixParam_->load(std::memory_order_relaxed) : 1.0f;
    p.bypassed = bypassParam_ != nullptr && bypassParam_->load(std::memory_order_relaxed) >= 0.5f;
    engine_.setParams(p);
}

void ChonkboxAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear(ch, 0, numSamples);

    syncEngineParams();
    engine_.process(buffer.getArrayOfWritePointers(), totalNumOutputChannels, numSamples);
}

juce::AudioProcessorEditor* ChonkboxAudioProcessor::createEditor()
{
    return new ChonkboxAudioProcessorEditor(*this);
}

void ChonkboxAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    state.setProperty("schemaVersion", kStateSchemaVersion, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void ChonkboxAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState == nullptr)
        return;

    if (!xmlState->hasTagName(apvts_.state.getType()))
        return;

    const auto restored = juce::ValueTree::fromXml(*xmlState);
    if (restored.isValid())
        apvts_.replaceState(restored);
}
} // namespace chonkbox
