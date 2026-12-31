#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>

using Catch::Approx;

TEST_CASE("Processor identity and zero latency", "[integration][identity]")
{
    cratewarmer::CratewarmerAudioProcessor processor;
    REQUIRE(processor.getName() == "CRATEWARMER");
    REQUIRE_FALSE(processor.acceptsMidi());
    REQUIRE_FALSE(processor.producesMidi());
    REQUIRE_FALSE(processor.isMidiEffect());
    REQUIRE(processor.getLatencySamples() == 0);
}

TEST_CASE("Processor handles multiple sample rates and odd block sizes", "[integration][rates]")
{
    cratewarmer::CratewarmerAudioProcessor processor;
    constexpr std::array<double, 5> sampleRates{ 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
    constexpr std::array<int, 7> blockSizes{ 32, 64, 128, 257, 512, 1024, 4096 };

    for (double sr : sampleRates)
    {
        processor.prepareToPlay(sr, 4096);
        for (int blockSize : blockSizes)
        {
            juce::AudioBuffer<float> buffer(2, blockSize);
            for (int ch = 0; ch < 2; ++ch)
            {
                for (int i = 0; i < blockSize; ++i)
                    buffer.setSample(ch, i, std::sin(static_cast<float>(i) * 0.1f));
            }
            juce::MidiBuffer midi;
            processor.processBlock(buffer, midi);

            for (int ch = 0; ch < 2; ++ch)
            {
                for (int i = 0; i < blockSize; ++i)
                    REQUIRE(std::isfinite(buffer.getSample(ch, i)));
            }
        }
        processor.releaseResources();
    }
}

TEST_CASE("Processor supports mono-to-mono and stereo-to-stereo layouts", "[integration][buses]")
{
    cratewarmer::CratewarmerAudioProcessor processor;

    juce::AudioProcessor::BusesLayout monoLayout;
    monoLayout.inputBuses.add(juce::AudioChannelSet::mono());
    monoLayout.outputBuses.add(juce::AudioChannelSet::mono());
    REQUIRE(processor.isBusesLayoutSupported(monoLayout));

    juce::AudioProcessor::BusesLayout stereoLayout;
    stereoLayout.inputBuses.add(juce::AudioChannelSet::stereo());
    stereoLayout.outputBuses.add(juce::AudioChannelSet::stereo());
    REQUIRE(processor.isBusesLayoutSupported(stereoLayout));

    juce::AudioProcessor::BusesLayout mismatchedLayout;
    mismatchedLayout.inputBuses.add(juce::AudioChannelSet::mono());
    mismatchedLayout.outputBuses.add(juce::AudioChannelSet::stereo());
    REQUIRE_FALSE(processor.isBusesLayoutSupported(mismatchedLayout));
}

TEST_CASE("Processor saves and restores APVTS state round-trip", "[integration][state]")
{
    cratewarmer::CratewarmerAudioProcessor src;
    auto& srcApvts = src.getAPVTS();

    srcApvts.getParameter(cratewarmer::params::kInputGainDb)->setValueNotifyingHost(
        srcApvts.getParameterRange(cratewarmer::params::kInputGainDb).convertTo0to1(4.5f));
    srcApvts.getParameter(cratewarmer::params::kOutputGainDb)->setValueNotifyingHost(
        srcApvts.getParameterRange(cratewarmer::params::kOutputGainDb).convertTo0to1(-3.0f));
    srcApvts.getParameter(cratewarmer::params::kMix)->setValueNotifyingHost(0.65f);
    srcApvts.getParameter(cratewarmer::params::kBypass)->setValueNotifyingHost(1.0f);

    juce::MemoryBlock state;
    src.getStateInformation(state);
    REQUIRE(state.getSize() > 0);

    cratewarmer::CratewarmerAudioProcessor dst;
    dst.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

    auto& dstApvts = dst.getAPVTS();
    REQUIRE(dstApvts.getRawParameterValue(cratewarmer::params::kInputGainDb)->load() == Approx(4.5f).margin(0.11f));
    REQUIRE(dstApvts.getRawParameterValue(cratewarmer::params::kOutputGainDb)->load() == Approx(-3.0f).margin(0.11f));
    REQUIRE(dstApvts.getRawParameterValue(cratewarmer::params::kMix)->load() == Approx(0.65f).margin(0.01f));
    REQUIRE(dstApvts.getRawParameterValue(cratewarmer::params::kBypass)->load() == Approx(1.0f));
}
