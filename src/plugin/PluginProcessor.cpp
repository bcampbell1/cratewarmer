#include "plugin/PluginProcessor.h"
#include "dsp/core/Safety.h"
#include "plugin/ParameterIDs.h"
#include "ui/PluginEditor.h"

#include <cmath>
#include <memory>

namespace chonkbox
{
namespace
{
constexpr int kMaxSupportedChannels = 2;
constexpr int kStateSchemaVersion = 2;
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

    samplerEnabledParam_ = apvts_.getRawParameterValue(params::kSamplerEnabled);
    samplerModelParam_ = apvts_.getRawParameterValue(params::kSamplerModel);
    samplerBitDepthParam_ = apvts_.getRawParameterValue(params::kSamplerBitDepth);
    samplerRateHzParam_ = apvts_.getRawParameterValue(params::kSamplerRateHz);
    samplerReconParam_ = apvts_.getRawParameterValue(params::kSamplerRecon);
    samplerAliasParam_ = apvts_.getRawParameterValue(params::kSamplerAlias);
    samplerQuantModeParam_ = apvts_.getRawParameterValue(params::kSamplerQuantMode);
    sp1200OutModeParam_ = apvts_.getRawParameterValue(params::kSp1200OutMode);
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

    auto bitFormat = [](float value, int) {
        return juce::String(value, 1) + " bit";
    };

    auto khzFormat = [](float value, int) {
        return juce::String(value / 1000.0f, 2) + " kHz";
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

    layout.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ params::kSamplerEnabled, 1 },
        "Sampler On",
        true));

    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kSamplerModel, 1 },
        "Sampler Model",
        juce::StringArray{ "SP-1200", "MPC60", "S950" },
        0));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kSamplerBitDepth, 1 },
        "Bit Depth",
        juce::NormalisableRange<float>{ 4.0f, 24.0f, 0.1f },
        12.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(bitFormat)));

    juce::NormalisableRange<float> rateRange{ 7500.0f, 48000.0f, 10.0f };
    rateRange.setSkewForCentre(26040.0f);
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kSamplerRateHz, 1 },
        "Sample Rate",
        rateRange,
        26040.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(khzFormat)));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kSamplerRecon, 1 },
        "Recon Filter",
        juce::NormalisableRange<float>{ 0.0f, 1.0f, 0.001f },
        0.65f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(percentFormat)));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kSamplerAlias, 1 },
        "Aliasing",
        juce::NormalisableRange<float>{ 0.0f, 1.0f, 0.001f },
        0.50f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(percentFormat)));

    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kSamplerQuantMode, 1 },
        "Quantization",
        juce::StringArray{ "Classic", "Mid-Rise", "Dithered", "Hard Clip" },
        0));

    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kSp1200OutMode, 1 },
        "SP-1200 Output",
        juce::StringArray{ "Out 1-2 (SSM2044)", "Out 3-6 (Static)", "Out 7-8 (Raw)" },
        0));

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
    dsp::ChonkboxEngine::Params p;
    p.inputGainDb = inputGainParam_ != nullptr ? inputGainParam_->load(std::memory_order_relaxed) : 0.0f;
    p.outputGainDb = outputGainParam_ != nullptr ? outputGainParam_->load(std::memory_order_relaxed) : 0.0f;
    p.mix = mixParam_ != nullptr ? mixParam_->load(std::memory_order_relaxed) : 1.0f;
    p.bypassed = bypassParam_ != nullptr && bypassParam_->load(std::memory_order_relaxed) >= 0.5f;

    p.sampler.enabled = samplerEnabledParam_ == nullptr || samplerEnabledParam_->load(std::memory_order_relaxed) >= 0.5f;
    const int modelIdx = samplerModelParam_ != nullptr ? static_cast<int>(std::lround(samplerModelParam_->load(std::memory_order_relaxed))) : 0;
    p.sampler.model = static_cast<dsp::SamplerModel>(juce::jlimit(0, 2, modelIdx));

    p.sampler.engine.bitDepth = samplerBitDepthParam_ != nullptr ? samplerBitDepthParam_->load(std::memory_order_relaxed) : 12.0f;
    p.sampler.engine.sampleRateHz = samplerRateHzParam_ != nullptr ? samplerRateHzParam_->load(std::memory_order_relaxed) : 26040.0f;
    p.sampler.engine.recon = samplerReconParam_ != nullptr ? samplerReconParam_->load(std::memory_order_relaxed) : 0.65f;
    p.sampler.engine.alias = samplerAliasParam_ != nullptr ? samplerAliasParam_->load(std::memory_order_relaxed) : 0.50f;

    const int quantIdx = samplerQuantModeParam_ != nullptr ? static_cast<int>(std::lround(samplerQuantModeParam_->load(std::memory_order_relaxed))) : 0;
    p.sampler.engine.quantMode = static_cast<dsp::QuantizationMode>(juce::jlimit(0, 3, quantIdx));

    const int spOutIdx = sp1200OutModeParam_ != nullptr ? static_cast<int>(std::lround(sp1200OutModeParam_->load(std::memory_order_relaxed))) : 0;
    p.sampler.engine.spOutMode = static_cast<dsp::Sp1200OutputMode>(juce::jlimit(0, 2, spOutIdx));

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
