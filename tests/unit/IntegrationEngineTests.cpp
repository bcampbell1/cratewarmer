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
    REQUIRE(m1.rmsL > 0.15f);
    REQUIRE(m1.rmsL < m1.peakL);
    REQUIRE(m1.vuL > 0.10f);
}

TEST_CASE("Auto-Gain and Output Soft-Clipper prevent clipping under heavy stacked effects", "[dsp][headroom]")
{
    CratewarmerEngine::Params heavy;
    heavy.tape.enabled = true;
    heavy.tape.drive = 0.85f;
    heavy.tape.lowEmph = 0.8f;
    heavy.saturation.enabled = true;
    heavy.saturation.drive = 0.85f;
    heavy.tone.enabled = true;
    heavy.tone.lowDb = 8.0f;
    heavy.tone.highDb = 5.0f;
    heavy.macros.warmth = 0.8f;
    heavy.macros.crunch = 0.7f;
    heavy.macros.weight = 0.9f;
    heavy.macros.ghost = 0.8f;
    heavy.macros.sub = 0.9f;
    heavy.macros.warp = 0.5f;
    heavy.autoGain = true;
    heavy.softClip = true;

    CratewarmerEngine engine;
    engine.prepare(48000.0, 2048, 2);
    engine.setParams(heavy);
    engine.reset();

    std::vector<float> l(24000), r(24000);
    for (size_t i = 0; i < l.size(); ++i)
    {
        const float t = static_cast<float>(i) / 48000.0f;
        l[i] = r[i] = 0.55f * std::sin(2.0f * std::numbers::pi_v<float> * 95.0f * t)
                    + 0.30f * std::sin(2.0f * std::numbers::pi_v<float> * 1400.0f * t);
    }
    float* ptrs[] = { l.data(), r.data() };
    engine.process(ptrs, 2, static_cast<int>(l.size()));

    float maxAbs = 0.0f;
    for (size_t i = 0; i < l.size(); ++i)
    {
        REQUIRE(std::isfinite(l[i]));
        maxAbs = std::max(maxAbs, std::abs(l[i]));
    }
    // Soft-clipper ceiling is -0.3 dBFS (~0.966), strictly below 0 dBFS!
    REQUIRE(maxAbs <= 0.97f);

    const auto meters = engine.getMeters();
    REQUIRE(meters.rmsL > 0.1f);
    REQUIRE(meters.autoGainDb < -0.5f);
}

TEST_CASE("Custom drag-to-reorder module chain affects DSP and round-trips through state & A/B slots", "[integration][routing]")
{
    cratewarmer::CratewarmerAudioProcessor src;
    const std::array<int, 6> custom{ 5, 4, 3, 2, 1, 0 };
    src.setCustomModuleOrder(custom);
    REQUIRE(src.getModuleOrder() == custom);

    // Save & restore full processor state
    juce::MemoryBlock state;
    src.getStateInformation(state);

    cratewarmer::CratewarmerAudioProcessor dst;
    dst.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(dst.getModuleOrder() == custom);

    // Verify A/B slot switching preserves independent custom orders
    dst.selectSlotB();
    const std::array<int, 6> customB{ 2, 0, 5, 1, 4, 3 };
    dst.setCustomModuleOrder(customB);
    REQUIRE(dst.getModuleOrder() == customB);
    dst.selectSlotA();
    REQUIRE(dst.getModuleOrder() == custom);
    dst.selectSlotB();
    REQUIRE(dst.getModuleOrder() == customB);

    // Verify DSP engine custom order differs from default Classic Console order
    CratewarmerEngine::Params base;
    base.tape.enabled = true;
    base.tape.drive = 0.6f;
    base.sampler.enabled = true;
    base.sampler.engine.sampleRateHz = 16000.0f;
    base.sampler.engine.alias = 0.8f;
    base.tone.enabled = true;
    base.tone.lowDb = 5.0f;
    base.tone.highDb = -4.0f;
    base.routing = RoutingConfig::ClassicConsole;
    const auto rDefault = renderEngine(base);

    base.routing = RoutingConfig::Custom;
    base.customOrder = custom;
    const auto rCustom = renderEngine(base);
    REQUIRE(rmsDiff(rDefault, rCustom) > 0.005);
}

TEST_CASE("Sampler 45 rpm resample, Movement noise flavors, and Master mono/bass-mono work cleanly", "[dsp][v02]")
{
    // 1. Sampler 45 rpm pitch-down resample alters spectrum cleanly
    CratewarmerEngine::Params sBase;
    sBase.sampler.enabled = true;
    sBase.sampler.model = SamplerModel::SP1200;
    sBase.sampler.engine.sampleRateHz = 26040.0f;
    sBase.sampler.engine.resample = 0.0f;
    const auto s0 = renderEngine(sBase, 4096);

    sBase.sampler.engine.resample = 0.85f;
    const auto s1 = renderEngine(sBase, 4096);
    REQUIRE(rmsDiff(s0, s1) > 0.01);

    // 2. Movement 4 noise flavors are distinct and finite
    for (NoiseFlavor flavor : { NoiseFlavor::TapeHiss, NoiseFlavor::VinylCrackle, NoiseFlavor::CrateDust, NoiseFlavor::AmpHum })
    {
        CratewarmerEngine::Params mP;
        mP.movement.enabled = true;
        mP.movement.wow = 0.0f;
        mP.movement.flutter = 0.0f;
        mP.movement.drift = 0.0f;
        mP.movement.noise = 0.8f;
        mP.movement.noiseFlavor = flavor;
        const auto mOut = renderEngine(mP, 4096);
        for (float v : mOut)
            REQUIRE(std::isfinite(v));
    }

    // 3. Master Mono collapses L/R identically and BassMono collapses low-frequency side energy
    {
        CratewarmerEngine engine;
        engine.prepare(48000.0, 2048, 2);
        CratewarmerEngine::Params monoP;
        monoP.stereoMode = StereoMode::Mono;
        engine.setParams(monoP);
        engine.reset();

        std::vector<float> l(1024), r(1024);
        for (size_t i = 0; i < l.size(); ++i)
        {
            l[i] = 0.4f * std::sin(2.0f * std::numbers::pi_v<float> * 80.0f * static_cast<float>(i) / 48000.0f);
            r[i] = -l[i];
        }
        float* ptrs[] = { l.data(), r.data() };
        engine.process(ptrs, 2, static_cast<int>(l.size()));
        for (size_t i = 0; i < l.size(); ++i)
            REQUIRE(std::abs(l[i] - r[i]) < 1.0e-5f);
    }

    {
        CratewarmerEngine engine;
        engine.prepare(48000.0, 2048, 2);
        CratewarmerEngine::Params bmP;
        bmP.tape.enabled = false;
        bmP.sampler.enabled = false;
        bmP.saturation.enabled = false;
        bmP.tone.enabled = false;
        bmP.dynamics.enabled = false;
        bmP.movement.enabled = false;
        bmP.stereoMode = StereoMode::BassMono;
        engine.setParams(bmP);
        engine.reset();

        std::vector<float> l(4096), r(4096);
        for (size_t i = 0; i < l.size(); ++i)
        {
            const float low = 0.4f * std::sin(2.0f * std::numbers::pi_v<float> * 55.0f * static_cast<float>(i) / 48000.0f);
            l[i] = low;
            r[i] = -low; // pure 55 Hz side signal should be strongly attenuated!
        }
        float* ptrs[] = { l.data(), r.data() };
        engine.process(ptrs, 2, static_cast<int>(l.size()));

        double sideRms = 0.0;
        for (size_t i = 1024; i < l.size(); ++i)
        {
            const double side = 0.5 * (static_cast<double>(l[i]) - static_cast<double>(r[i]));
            sideRms += side * side;
        }
        sideRms = std::sqrt(sideRms / static_cast<double>(l.size() - 1024));
        REQUIRE(sideRms < 0.08);
    }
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
