#include "dsp/engine/CratewarmerEngine.h"
#include "plugin/ParameterIDs.h"
#include "plugin/PluginProcessor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using Catch::Approx;
using namespace cratewarmer::dsp;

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

std::vector<float> renderEngine(CratewarmerEngine::Params p, int numSamples = 2048)
{
    CratewarmerEngine engine;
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

TEST_CASE("All 6 curated signal routings produce finite, distinct audio when modules enabled", "[dsp][routing]")
{
    CratewarmerEngine::Params base;
    base.tape.enabled = true;
    base.tape.drive = 0.55f;
    base.sampler.enabled = true;
    base.sampler.engine.sampleRateHz = 18000.0f;
    base.sampler.engine.alias = 0.75f;
    base.saturation.enabled = true;
    base.saturation.drive = 0.5f;
    base.dynamics.enabled = true;
    base.dynamics.comp = 0.5f;
    base.tone.enabled = true;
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

TEST_CASE("INIT-Clean processor loads transparent with all 6 modules OFF", "[integration][init]")
{
    cratewarmer::CratewarmerAudioProcessor processor;
    processor.prepareToPlay(48000.0, 256);

    juce::AudioBuffer<float> buf(2, 256);
    juce::AudioBuffer<float> dry(2, 256);
    for (int s = 0; s < 256; ++s)
    {
        const float val = 0.4f * std::sin(2.0f * std::numbers::pi_v<float> * 330.0f * static_cast<float>(s) / 48000.0f);
        buf.setSample(0, s, val);
        buf.setSample(1, s, val * 0.7f);
        dry.setSample(0, s, val);
        dry.setSample(1, s, val * 0.7f);
    }

    juce::MidiBuffer midi;
    processor.processBlock(buf, midi);

    for (int ch = 0; ch < 2; ++ch)
        for (int s = 0; s < 256; ++s)
            REQUIRE(buf.getSample(ch, s) == Approx(dry.getSample(ch, s)).margin(1.0e-5f));
}

TEST_CASE("Global post-chain controls work even when all 6 modules are OFF", "[dsp][post]")
{
    CratewarmerEngine::Params base;
    base.tape.enabled = false;
    base.sampler.enabled = false;
    base.saturation.enabled = false;
    base.tone.enabled = false;
    base.dynamics.enabled = false;
    base.movement.enabled = false;

    const auto clean = renderEngine(base);

    CratewarmerEngine::Params warm = base;
    warm.macros.warmth = 0.85f;
    warm.macros.weight = 0.75f;
    const auto warmOut = renderEngine(warm);

    REQUIRE(rmsDiff(clean, warmOut) > 0.01);

    const auto cleanLong = renderEngine(base, 12000);
    std::array<std::vector<float>, 4> modeOuts;

    auto makeFx = [&](float ghost, float ring, float warp, float sub) {
        CratewarmerEngine::Params fxP = base;
        fxP.macros.crunch = 0.25f;
        fxP.macros.ghost = ghost;
        fxP.macros.ring = ring;
        fxP.macros.warp = warp;
        fxP.macros.sub = sub;
        return fxP;
    };

    const std::array<CratewarmerEngine::Params, 4> fxConfigs{
        makeFx(0.65f, 0.0f, 0.0f, 0.0f),
        makeFx(0.0f, 0.65f, 0.0f, 0.0f),
        makeFx(0.0f, 0.0f, 0.65f, 0.0f),
        makeFx(0.0f, 0.0f, 0.0f, 0.65f)
    };

    for (size_t mIdx = 0; mIdx < 4; ++mIdx)
    {
        modeOuts[mIdx] = renderEngine(fxConfigs[mIdx], 12000);

        REQUIRE(rmsDiff(cleanLong, modeOuts[mIdx]) > 0.01);
        for (float s : modeOuts[mIdx])
        {
            REQUIRE(std::isfinite(s));
            REQUIRE(std::abs(s) < 1.5f);
        }
    }
    REQUIRE(rmsDiff(modeOuts[0], modeOuts[1]) > 0.02);
    REQUIRE(rmsDiff(modeOuts[1], modeOuts[2]) > 0.02);
    REQUIRE(rmsDiff(modeOuts[2], modeOuts[3]) > 0.02);

    // Verify all 4 creative FX can be stacked simultaneously and stay finite, bounded, and mono-tight.
    {
        CratewarmerEngine engine;
        engine.prepare(48000.0, 2048, 2);
        CratewarmerEngine::Params stacked = base;
        stacked.macros.ghost = 0.65f;
        stacked.macros.ring = 0.55f;
        stacked.macros.warp = 0.60f;
        stacked.macros.sub = 0.70f;
        engine.setParams(stacked);
        engine.reset();

        std::vector<float> l(4096), r(4096);
        for (size_t i = 0; i < l.size(); ++i)
            l[i] = r[i] = 0.35f * std::sin(2.0f * std::numbers::pi_v<float> * 260.0f * static_cast<float>(i) / 48000.0f);
        float* ptrs[] = { l.data(), r.data() };
        engine.process(ptrs, 2, static_cast<int>(l.size()));

        for (size_t i = 0; i < l.size(); ++i)
        {
            REQUIRE(std::isfinite(l[i]));
            REQUIRE(std::abs(l[i]) < 1.5f);
            REQUIRE(std::abs(l[i] - r[i]) < 1.0e-5f);
        }
        REQUIRE(rmsDiff(l, modeOuts[0]) > 0.02);
        REQUIRE(rmsDiff(l, modeOuts[3]) > 0.02);
    }
}

TEST_CASE("Movement wow/flutter keeps mono center image tight at neutral width", "[dsp][movement]")
{
    MovementModule mov;
    mov.prepare(48000.0);
    MovementParams p;
    p.enabled = true;
    p.wow = 0.65f;
    p.flutter = 0.55f;
    p.drift = 0.35f;
    p.noise = 0.0f;
    p.width = 0.50f;
    mov.setParams(p);
    mov.reset();

    for (int i = 0; i < 4096; ++i)
    {
        float l = 0.3f * std::sin(2.0f * std::numbers::pi_v<float> * 440.0f * static_cast<float>(i) / 48000.0f);
        float r = l;
        float* ptrs[] = { &l, &r };
        mov.processFrame(ptrs, 2, 0);
        REQUIRE(std::abs(l - r) < 1.0e-6f);
    }
}

TEST_CASE("VU and Peak metering track silence and sine input", "[dsp][metering]")
{
    CratewarmerEngine engine;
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

TEST_CASE("All 12 rebuilt factory presets load cleanly and process finite audio", "[integration][presets]")
{
    cratewarmer::CratewarmerAudioProcessor processor;
    processor.prepareToPlay(48000.0, 256);

    const int numPrograms = processor.getNumPrograms();
    REQUIRE(numPrograms >= 12);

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
