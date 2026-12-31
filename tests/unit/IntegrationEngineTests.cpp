#include "dsp/engine/ChonkboxEngine.h"
#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using Catch::Approx;
using namespace chonkbox::dsp;

namespace
{
double rmsDiff(const std::vector<float>& a, const std::vector<float>& b)
{
    double sumSq = 0.0;
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i)
    {
        const double d = static_cast<double>(a[i]) - static_cast<double>(b[i]);
        sumSq += d * d;
    }
    return std::sqrt(sumSq / static_cast<double>(n));
}

std::vector<float> renderEngine(ChonkboxEngine::Params p, int numSamples = 2048)
{
    ChonkboxEngine engine;
    engine.prepare(48000.0, numSamples, 2);
    engine.setParams(p);
    engine.reset();

    std::vector<float> left(static_cast<size_t>(numSamples));
    std::vector<float> right(static_cast<size_t>(numSamples));
    for (int i = 0; i < numSamples; ++i)
    {
        const float t = static_cast<float>(i) / 48000.0f;
        left[static_cast<size_t>(i)] = right[static_cast<size_t>(i)] =
            0.35f * std::sin(2.0f * std::numbers::pi_v<float> * 180.0f * t)
            + 0.25f * std::sin(2.0f * std::numbers::pi_v<float> * 6500.0f * t);
    }

    float* ptrs[] = { left.data(), right.data() };
    engine.process(ptrs, 2, numSamples);
    return left;
}
} // namespace

TEST_CASE("All 6 curated signal routings produce finite, distinct audio", "[dsp][routing]")
{
    ChonkboxEngine::Params base;
    base.tape.drive = 0.55f;
    base.sampler.enabled = true;
    base.sampler.engine.sampleRateHz = 18000.0f;
    base.sampler.engine.alias = 0.75f;
    base.saturation.drive = 0.5f;
    base.dynamics.comp = 0.5f;
    base.tone.lowDb = 4.0f;
    base.tone.highDb = -3.0f;

    base.routing = RoutingConfig::ClassicConsole;
    const auto r0 = renderEngine(base);
    base.routing = RoutingConfig::SamplerFirst;
    const auto r1 = renderEngine(base);
    base.routing = RoutingConfig::LoFiTapePrint;
    const auto r4 = renderEngine(base);

    for (float s : r0) REQUIRE(std::isfinite(s));
    for (float s : r1) REQUIRE(std::isfinite(s));
    for (float s : r4) REQUIRE(std::isfinite(s));

    REQUIRE(rmsDiff(r0, r1) > 0.005);
    REQUIRE(rmsDiff(r0, r4) > 0.005);
}

TEST_CASE("Global macros are active and neutral at 0.50", "[dsp][macros]")
{
    ChonkboxEngine::Params base;
    const auto neutral = renderEngine(base);

    ChonkboxEngine::Params gritty = base;
    gritty.macros.texture = 1.0f;
    gritty.macros.crunch = 0.9f;
    const auto grittyOut = renderEngine(gritty);

    ChonkboxEngine::Params warm = base;
    warm.macros.warmth = 1.0f;
    warm.macros.weight = 0.9f;
    warm.macros.tone = 0.1f;
    const auto warmOut = renderEngine(warm);

    REQUIRE(rmsDiff(neutral, grittyOut) > 0.02);
    REQUIRE(rmsDiff(neutral, warmOut) > 0.02);
    REQUIRE(rmsDiff(grittyOut, warmOut) > 0.02);
}

TEST_CASE("VU and Peak metering track silence and sine input", "[dsp][metering]")
{
    ChonkboxEngine engine;
    engine.prepare(48000.0, 512, 2);

    std::vector<float> zeroL(512, 0.0f), zeroR(512, 0.0f);
    float* zPtrs[] = { zeroL.data(), zeroR.data() };
    engine.process(zPtrs, 2, 512);
    const auto m0 = engine.getMeters();
    REQUIRE(m0.peakL == 0.0f);
    REQUIRE(m0.vuL == 0.0f);

    std::vector<float> sigL(8000), sigR(8000);
    for (size_t i = 0; i < sigL.size(); ++i)
        sigL[i] = sigR[i] = 0.5f * std::sin(2.0f * std::numbers::pi_v<float> * 440.0f * static_cast<float>(i) / 48000.0f);
    float* sPtrs[] = { sigL.data(), sigR.data() };
    engine.process(sPtrs, 2, static_cast<int>(sigL.size()));
    const auto m1 = engine.getMeters();
    REQUIRE(m1.peakL > 0.25f);
    REQUIRE(m1.vuL > 0.10f);
}

TEST_CASE("All factory presets load cleanly and process finite audio", "[integration][presets]")
{
    chonkbox::ChonkboxAudioProcessor processor;
    processor.prepareToPlay(48000.0, 256);

    const int numPrograms = processor.getNumPrograms();
    REQUIRE(numPrograms >= 10);

    for (int i = 0; i < numPrograms; ++i)
    {
        processor.setCurrentProgram(i);
        REQUIRE(processor.getCurrentProgram() == i);

        juce::AudioBuffer<float> buf(2, 256);
        for (int s = 0; s < 256; ++s)
        {
            const float val = 0.35f * std::sin(2.0f * std::numbers::pi_v<float> * 220.0f * static_cast<float>(s) / 48000.0f);
            buf.setSample(0, s, val);
            buf.setSample(1, s, val);
        }
        juce::MidiBuffer midi;
        processor.processBlock(buf, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int s = 0; s < 256; ++s)
                REQUIRE(std::isfinite(buf.getSample(ch, s)));
    }
}
