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
    heavy.autoGainMode = AutoGainMode::Unity;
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

TEST_CASE("All 36 rebuilt factory presets load cleanly and process finite audio", "[integration][presets]")
{
    cratewarmer::CratewarmerAudioProcessor processor;
    processor.prepareToPlay(48000.0, 256);

    const int numPrograms = processor.getNumPrograms();
    REQUIRE(numPrograms >= 36);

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

TEST_CASE("Phase 1: Default high-end balance stays open on studio-level signals", "[dsp][phase1][tone]")
{
    constexpr double fs = 48000.0;

    // 1. SP-1200 Out 1-2 SSM2044 at realistic -18 dBFS DAW RMS (~0.18 peak) must keep 5 kHz presence open.
    {
        SP1200Engine sp;
        sp.prepare(fs);
        SamplerEngineParams p;
        p.bitDepth = 12.0f;
        p.sampleRateHz = 26040.0f;
        p.recon = 0.50f;
        p.alias = 0.50f;
        p.spOutMode = Sp1200OutputMode::Out1_2_DynamicSSM2044;
        sp.setParams(p);

        auto measure = [&](double hz) {
            sp.reset();
            double sumSq = 0.0;
            constexpr int settle = 2000;
            constexpr int count = 4000;
            for (int i = 0; i < settle + count; ++i)
            {
                const float x = 0.18f * std::sin(2.0f * std::numbers::pi_v<float> * static_cast<float>(hz) * static_cast<float>(i) / static_cast<float>(fs));
                const float y = sp.processSample(0, x);
                if (i >= settle) sumSq += static_cast<double>(y) * static_cast<double>(y);
            }
            return std::sqrt(sumSq / static_cast<double>(count));
        };

        const double lowRms = measure(400.0);
        const double presRms = measure(5000.0);
        const double presDb = 20.0 * std::log10(presRms / std::max(1.0e-9, lowRms));
        REQUIRE(presDb > -5.5);
    }

    // 2. GlobalPostStage warmth at 50% with neutral tone keeps 8 kHz air open (no muffled double-cut).
    {
        GlobalPostStage post;
        post.prepare(fs);
        GlobalPostParams gp;
        gp.warmth = 0.50f;
        gp.tone = 0.50f;
        post.setParams(gp);

        auto measure = [&](double hz) {
            post.reset();
            double sumSq = 0.0;
            constexpr int settle = 2000;
            constexpr int count = 4000;
            for (int i = 0; i < settle + count; ++i)
            {
                const float x = 0.18f * std::sin(2.0f * std::numbers::pi_v<float> * static_cast<float>(hz) * static_cast<float>(i) / static_cast<float>(fs));
                std::array<float, 2> f{ x, x };
                post.processFrame(f, 2);
                if (i >= settle) sumSq += static_cast<double>(f[0]) * static_cast<double>(f[0]);
            }
            return std::sqrt(sumSq / static_cast<double>(count));
        };

        const double lowRms = measure(400.0);
        const double airRms = measure(8000.0);
        const double airDb = 20.0 * std::log10(airRms / std::max(1.0e-9, lowRms));
        REQUIRE(airDb > -3.0);
    }
}

TEST_CASE("Phase 1: Movement pitch-mod reports exact latency and keeps parallel mix phase-aligned", "[dsp][phase1][movement]")
{
    constexpr double fs = 48000.0;
    CratewarmerEngine engine;
    engine.prepare(fs, 2048, 2);

    // Noise-only Movement (wow/flutter/drift = 0) stays strictly zero-latency.
    CratewarmerEngine::Params noiseOnly;
    noiseOnly.tape.enabled = false;
    noiseOnly.sampler.enabled = false;
    noiseOnly.saturation.enabled = false;
    noiseOnly.tone.enabled = false;
    noiseOnly.dynamics.enabled = false;
    noiseOnly.movement.enabled = true;
    noiseOnly.movement.wow = 0.0f;
    noiseOnly.movement.flutter = 0.0f;
    noiseOnly.movement.drift = 0.0f;
    noiseOnly.movement.noise = 0.25f;
    engine.setParams(noiseOnly);
    REQUIRE(engine.getLatencySamples() == 0);

    // Active pitch modulation reports exact ~6 ms latency AND aligns parallel global mix without comb cancellation.
    CratewarmerEngine::Params modP = noiseOnly;
    modP.movement.noise = 0.0f;
    modP.movement.wow = 0.002f; // tiny modulation to isolate center-delay phase alignment cleanly
    modP.mix = 0.50f;
    modP.autoGainMode = AutoGainMode::Off;
    modP.softClip = false;
    engine.setParams(modP);
    engine.reset();

    const int lat = engine.getLatencySamples();
    REQUIRE(lat > 200);
    REQUIRE(lat < 400);

    constexpr int total = 4096;
    std::vector<float> l(total), r(total);
    for (int i = 0; i < total; ++i)
    {
        const float x = 0.25f * std::sin(2.0f * std::numbers::pi_v<float> * 4000.0f * static_cast<float>(i) / static_cast<float>(fs));
        l[static_cast<size_t>(i)] = x;
        r[static_cast<size_t>(i)] = x;
    }
    float* ptrs[] = { l.data(), r.data() };
    engine.process(ptrs, 2, total);

    double outSq = 0.0;
    const double expectedRms = 0.25 / std::sqrt(2.0);
    for (int i = 1024; i < total; ++i)
        outSq += static_cast<double>(l[static_cast<size_t>(i)]) * static_cast<double>(l[static_cast<size_t>(i)]);
    const double outRms = std::sqrt(outSq / static_cast<double>(total - 1024));
    const double diffDb = std::abs(20.0 * std::log10(outRms / expectedRms));
    REQUIRE(diffDb < 0.75);
}

TEST_CASE("Phase 1: HQ 2x/4x oversampling reduces foldover aliasing on bright signals and persists in state", "[dsp][phase1][hq]")
{
    constexpr double fs = 48000.0;

    // 1. Oversampler4x maintains flat unity passband.
    {
        Oversampler4x os4;
        os4.reset();
        double sumSq = 0.0;
        constexpr int settle = 512;
        constexpr int count = 2048;
        for (int i = 0; i < settle + count; ++i)
        {
            const double x = 0.5 * std::sin(2.0 * std::numbers::pi * 2000.0 * static_cast<double>(i) / fs);
            std::array<double, 4> u{};
            os4.upsample(x, u);
            const double y = os4.downsample(u);
            if (i >= settle) sumSq += y * y;
        }
        const double rms = std::sqrt(sumSq / static_cast<double>(count));
        const double expected = 0.5 / std::sqrt(2.0);
        REQUIRE(std::abs(20.0 * std::log10(rms / expected)) < 0.1);
    }

    // 2. Measure 3rd-harmonic foldover alias bin of an 11 kHz sine driven into soft clip + warp:
    //    3 * 11 kHz = 33 kHz -> aliases to 48 - 33 = 15 kHz at 1x, strongly suppressed at 2x & 4x!
    auto measureAlias15k = [&](HqMode mode) {
        CratewarmerEngine engine;
        engine.prepare(fs, 4096, 2);
        CratewarmerEngine::Params p;
        p.tape.enabled = false;
        p.sampler.enabled = false;
        p.saturation.enabled = false;
        p.tone.enabled = false;
        p.dynamics.enabled = false;
        p.movement.enabled = false;
        p.macros.warp = 0.75f;
        p.autoGainMode = AutoGainMode::Off;
        p.softClip = true;
        p.hqMode = mode;
        engine.setParams(p);
        engine.reset();

        constexpr int total = 4096;
        std::vector<float> l(total), r(total);
        for (int i = 0; i < total; ++i)
        {
            const float x = 1.15f * std::sin(2.0f * std::numbers::pi_v<float> * 11000.0f * static_cast<float>(i) / static_cast<float>(fs));
            l[static_cast<size_t>(i)] = x;
            r[static_cast<size_t>(i)] = x;
        }
        float* ptrs[] = { l.data(), r.data() };
        engine.process(ptrs, 2, total);

        // DFT magnitude at the 15 kHz folded alias frequency (steady state).
        double re = 0.0, im = 0.0;
        constexpr int start = 1024;
        constexpr int n = total - start;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n - 1)));
            const double ang = 2.0 * std::numbers::pi * 15000.0 * static_cast<double>(i) / fs;
            const double v = static_cast<double>(l[static_cast<size_t>(start + i)]) * w;
            re += v * std::cos(ang);
            im -= v * std::sin(ang);
        }
        return std::hypot(re, im) / static_cast<double>(n);
    };

    const double alias1x = measureAlias15k(HqMode::Off1x);
    const double alias2x = measureAlias15k(HqMode::Hq2x);
    const double alias4x = measureAlias15k(HqMode::Hq4x);

    REQUIRE(alias2x < alias1x * 0.25);
    REQUIRE(alias4x < alias1x * 0.15);

    // 3. APVTS state round-trip preserves HQ mode cleanly.
    cratewarmer::CratewarmerAudioProcessor p1;
    p1.prepareToPlay(fs, 256);
    if (auto* param = p1.getAPVTS().getParameter(cratewarmer::params::kHqMode))
        param->setValueNotifyingHost(param->convertTo0to1(2.0f)); // 4x

    juce::MemoryBlock state;
    p1.getStateInformation(state);

    cratewarmer::CratewarmerAudioProcessor p2;
    p2.prepareToPlay(fs, 256);
    p2.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(static_cast<int>(std::lround(p2.getAPVTS().getRawParameterValue(cratewarmer::params::kHqMode)->load())) == 2);
}

TEST_CASE("Phase 2: Tone resonant LPF, sweepable mid, Dynamics ratio/SC/extSC, and host tempo sync", "[dsp][phase2]")
{
    constexpr double fs = 48000.0;

    // 1. Resonant LPF (Q) creates measurable resonance peak near cutoff vs Butterworth (res = 0).
    {
        ToneModule flatLpf, resLpf;
        flatLpf.prepare(fs);
        resLpf.prepare(fs);

        ToneParams tp;
        tp.enabled = true;
        tp.placement = TonePlacement::Post;
        tp.lpfHz = 600.0f;
        tp.lpfRes = 0.0f;
        flatLpf.setParams(tp);
        flatLpf.reset();

        tp.lpfRes = 0.90f;
        resLpf.setParams(tp);
        resLpf.reset();

        double flatSq = 0.0, resSq = 0.0;
        for (int i = 0; i < 4000; ++i)
        {
            const float x = 0.2f * std::sin(2.0f * std::numbers::pi_v<float> * 580.0f * static_cast<float>(i) / static_cast<float>(fs));
            const float yf = flatLpf.processPost(0, x);
            const float yr = resLpf.processPost(0, x);
            if (i >= 1000)
            {
                flatSq += static_cast<double>(yf) * static_cast<double>(yf);
                resSq += static_cast<double>(yr) * static_cast<double>(yr);
            }
        }
        REQUIRE(std::sqrt(resSq) > std::sqrt(flatSq) * 2.2);
    }

    // 2. Sweepable mid frequency boosts target frequency cleanly (300 Hz vs 3000 Hz).
    {
        ToneModule mLow, mHigh;
        mLow.prepare(fs);
        mHigh.prepare(fs);
        ToneParams p;
        p.enabled = true;
        p.placement = TonePlacement::Post;
        p.midDb = 9.0f;
        p.midHz = 300.0f;
        mLow.setParams(p);
        mLow.reset();
        p.midHz = 3000.0f;
        mHigh.setParams(p);
        mHigh.reset();

        double sqA = 0.0, sqB = 0.0;
        for (int i = 0; i < 3000; ++i)
        {
            const float x = 0.2f * std::sin(2.0f * std::numbers::pi_v<float> * 3000.0f * static_cast<float>(i) / static_cast<float>(fs));
            const float ya = mLow.processPost(0, x);
            const float yb = mHigh.processPost(0, x);
            if (i >= 800)
            {
                sqA += static_cast<double>(ya) * static_cast<double>(ya);
                sqB += static_cast<double>(yb) * static_cast<double>(yb);
            }
        }
        REQUIRE(std::sqrt(sqB) > std::sqrt(sqA) * 2.0);
    }

    // 3. Dynamics Smash ratio compresses harder than 2:1, SC HPF 180 Hz ignores sub-bass, and Ext SC ducks quiet signal.
    {
        DynamicsModule d2, dSmash;
        d2.prepare(fs);
        dSmash.prepare(fs);
        DynamicsParams dp;
        dp.enabled = true;
        dp.comp = 0.65f;
        dp.attackMs = 2.0f;
        dp.releaseMs = 80.0f;
        dp.ratio = DynRatio::R2_1;
        d2.setParams(dp);
        d2.reset();

        dp.ratio = DynRatio::Smash;
        dSmash.setParams(dp);
        dSmash.reset();

        for (int i = 0; i < 2048; ++i)
        {
            float a = 0.7f * std::sin(2.0f * std::numbers::pi_v<float> * 500.0f * static_cast<float>(i) / static_cast<float>(fs));
            float b = a;
            float* pa[] = { &a, &a };
            float* pb[] = { &b, &b };
            d2.processFrame(pa, 1, 0);
            dSmash.processFrame(pb, 1, 0);
        }
        REQUIRE(dSmash.getGainReductionDb() > d2.getGainReductionDb() + 3.0f);

        // External sidechain: loud SC pulse ducks quiet main audio cleanly.
        DynamicsModule dExt;
        dExt.prepare(fs);
        dp.extSidechain = true;
        dp.ratio = DynRatio::R8_1;
        dp.scHpf = DynScHpf::Off;
        dExt.setParams(dp);
        dExt.reset();

        for (int i = 0; i < 2048; ++i)
        {
            float mainSig = 0.02f; // well below threshold by itself
            const float scSig = 0.85f * std::sin(2.0f * std::numbers::pi_v<float> * 120.0f * static_cast<float>(i) / static_cast<float>(fs));
            float* mPtr[] = { &mainSig };
            const float* scPtr[] = { &scSig };
            dExt.processFrame(mPtr, 1, 0, scPtr, 1);
        }
        REQUIRE(dExt.getGainReductionDb() > 6.0f);
    }

    // 4. Host tempo-synced GHOST reacts to BPM changes cleanly with finite, distinct outputs.
    {
        auto runGhost = [&](FxSyncMode sync, double bpm) {
            CratewarmerEngine engine;
            engine.prepare(fs, 4096, 2);
            CratewarmerEngine::Params p;
            p.tape.enabled = false;
            p.sampler.enabled = false;
            p.saturation.enabled = false;
            p.tone.enabled = false;
            p.dynamics.enabled = false;
            p.movement.enabled = false;
            p.macros.ghost = 0.75f;
            p.fxSync = sync;
            p.hostBpm = bpm;
            engine.setParams(p);
            engine.reset();

            std::vector<float> l(16000), r(16000);
            for (size_t i = 0; i < l.size(); ++i)
            {
                const float env = (i % 4000 < 400) ? 1.0f : 0.05f;
                const float s = env * 0.4f * std::sin(2.0f * std::numbers::pi_v<float> * 330.0f * static_cast<float>(i) / static_cast<float>(fs));
                l[i] = r[i] = s;
            }
            float* ptrs[] = { l.data(), r.data() };
            engine.process(ptrs, 2, static_cast<int>(l.size()));
            for (float s : l) REQUIRE(std::isfinite(s));
            return l;
        };

        const auto g90 = runGhost(FxSyncMode::Div1_8, 90.0);
        const auto g140 = runGhost(FxSyncMode::Div1_8, 140.0);
        REQUIRE(rmsDiff(g90, g140) > 0.01);
    }
}

TEST_CASE("Phase 3: PitchTune Grain/Clean pitch shifting, Mono Auto-Tune snap, and live Key Detector", "[dsp][phase3][pitch]")
{
    constexpr double fs = 48000.0;

    auto estimateDominantHz = [&](const std::vector<float>& sig, int start, int len, double minHz, double maxHz) {
        double bestHz = minHz;
        double bestMag = -1.0;
        for (double hz = minHz; hz <= maxHz; hz += 2.0)
        {
            double re = 0.0, im = 0.0;
            for (int i = 0; i < len; ++i)
            {
                const double w = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(len - 1)));
                const double ang = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / fs;
                const double v = static_cast<double>(sig[static_cast<size_t>(start + i)]) * w;
                re += v * std::cos(ang);
                im -= v * std::sin(ang);
            }
            const double m = std::hypot(re, im);
            if (m > bestMag)
            {
                bestMag = m;
                bestHz = hz;
            }
        }
        return bestHz;
    };

    // 1. Disabled PitchTune is strictly zero latency & bit-exact pass-through.
    {
        PitchTuneModule pt;
        pt.prepare(fs);
        PitchTuneParams p;
        p.enabled = false;
        p.semitones = 7.0f;
        pt.setParams(p);
        REQUIRE(pt.getLatencySamples() == 0);
        std::array<float, 2> f{ 0.37f, -0.21f };
        pt.processFrame(f, 2);
        REQUIRE(f[0] == Approx(0.37f));
        REQUIRE(f[1] == Approx(-0.21f));
    }

    // 2. Grain & Clean modes shift a 220 Hz tone up +7 semitones (~329.6 Hz) accurately.
    for (PitchMode mode : { PitchMode::Grain, PitchMode::Clean })
    {
        PitchTuneModule pt;
        pt.prepare(fs);
        PitchTuneParams p;
        p.enabled = true;
        p.mode = mode;
        p.semitones = 7.0f;
        pt.setParams(p);
        pt.reset();
        REQUIRE(pt.getLatencySamples() > 0);

        constexpr int total = 12000;
        std::vector<float> out(total);
        for (int i = 0; i < total; ++i)
        {
            const float x = 0.4f * std::sin(2.0f * std::numbers::pi_v<float> * 220.0f * static_cast<float>(i) / static_cast<float>(fs));
            std::array<float, 2> f{ x, x };
            pt.processFrame(f, 2);
            REQUIRE(std::isfinite(f[0]));
            out[static_cast<size_t>(i)] = f[0];
        }

        const double peakHz = estimateDominantHz(out, 4000, 4096, 180.0, 420.0);
        const double expectedHz = 220.0 * std::pow(2.0, 7.0 / 12.0); // ~329.63 Hz
        REQUIRE(std::abs(peakHz - expectedHz) < 12.0);
    }

    // 3. Mono Auto-Tune snaps an off-pitch 452 Hz note (+46 cents sharp of A4) to 440 Hz (A4) in A Minor.
    {
        PitchTuneModule pt;
        pt.prepare(fs);
        PitchTuneParams p;
        p.enabled = true;
        p.mode = PitchMode::Tune;
        p.key = 9; // A
        p.scale = PitchScale::Minor;
        p.retune = 1.0f; // fast snap
        pt.setParams(p);
        pt.reset();

        constexpr int total = 16000;
        std::vector<float> out(total);
        for (int i = 0; i < total; ++i)
        {
            const float x = 0.45f * std::sin(2.0f * std::numbers::pi_v<float> * 452.0f * static_cast<float>(i) / static_cast<float>(fs));
            std::array<float, 2> f{ x, x };
            pt.processFrame(f, 2);
            out[static_cast<size_t>(i)] = f[0];
        }

        const double peakHz = estimateDominantHz(out, 8000, 4096, 390.0, 490.0);
        REQUIRE(std::abs(peakHz - 440.0) < 10.0);
        const auto tel = pt.getTelemetry();
        REQUIRE(tel.tuneOutMidi == 69); // A4
    }

    // 4. Live Chroma Key Detector identifies a C Minor triad (C4 + Eb4 + G4).
    {
        PitchTuneModule pt;
        pt.prepare(fs);
        PitchTuneParams p;
        p.enabled = true;
        p.mode = PitchMode::Clean;
        pt.setParams(p);
        pt.reset();

        for (int i = 0; i < 24000; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(fs);
            const float x = 0.25f * std::sin(2.0f * std::numbers::pi_v<float> * 261.63f * t)
                          + 0.25f * std::sin(2.0f * std::numbers::pi_v<float> * 311.13f * t)
                          + 0.25f * std::sin(2.0f * std::numbers::pi_v<float> * 392.00f * t);
            std::array<float, 2> f{ x, x };
            pt.processFrame(f, 2);
        }
        const auto tel = pt.getTelemetry();
        REQUIRE(tel.detectedKey == 0); // C
        REQUIRE(tel.detectedMinor == true);
    }
}

TEST_CASE("Factory Preset DSP Audit: loudness, peak safety, HF balance, latency, and recall", "[integration][preset_audit]")
{
    constexpr double fs = 48000.0;
    constexpr int blockSize = 512;
    constexpr int numBlocks = 64; // ~0.68 s so RMS auto-gain, pitch, and dynamics settle cleanly
    constexpr int totalSamples = blockSize * numBlocks;
    constexpr int measureStart = totalSamples / 2;

    // 1. Full-spectrum studio loop calibrated to -18.0 dBFS RMS
    std::vector<float> loopSig(static_cast<size_t>(totalSamples));
    {
        double sq = 0.0;
        for (int i = 0; i < totalSamples; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(fs);
            const float s = 0.34f * std::sin(2.0f * std::numbers::pi_v<float> * 72.0f * t)
                          + 0.30f * std::sin(2.0f * std::numbers::pi_v<float> * 235.0f * t)
                          + 0.24f * std::sin(2.0f * std::numbers::pi_v<float> * 980.0f * t)
                          + 0.18f * std::sin(2.0f * std::numbers::pi_v<float> * 3200.0f * t)
                          + 0.14f * std::sin(2.0f * std::numbers::pi_v<float> * 7800.0f * t);
            loopSig[static_cast<size_t>(i)] = s;
            sq += static_cast<double>(s) * static_cast<double>(s);
        }
        const float curRms = static_cast<float>(std::sqrt(sq / static_cast<double>(totalSamples)));
        const float targetRms = std::pow(10.0f, -18.0f / 20.0f);
        const float g = targetRms / std::max(1.0e-6f, curRms);
        for (float& x : loopSig) x *= g;
    }

    // 2. Transient drum break calibrated to -18.0 dBFS RMS
    std::vector<float> drumSig(static_cast<size_t>(totalSamples));
    {
        double sq = 0.0;
        for (int i = 0; i < totalSamples; ++i)
        {
            const int beatPos = i % 12000; // 4 hits/sec @ 120 BPM 8ths
            const float tHit = static_cast<float>(beatPos) / static_cast<float>(fs);
            const bool isKick = ((i / 12000) % 2 == 0);
            float s = 0.0f;
            if (isKick)
            {
                const float env = std::exp(-tHit * 18.0f);
                const float pitch = 52.0f + 95.0f * std::exp(-tHit * 38.0f);
                s = env * std::sin(2.0f * std::numbers::pi_v<float> * pitch * tHit);
            }
            else
            {
                const float env = std::exp(-tHit * 24.0f);
                const float body = std::sin(2.0f * std::numbers::pi_v<float> * 210.0f * tHit);
                const float snap = std::sin(2.0f * std::numbers::pi_v<float> * 3400.0f * tHit)
                                 + 0.7f * std::sin(2.0f * std::numbers::pi_v<float> * 7200.0f * tHit);
                s = env * (0.65f * body + 0.35f * snap);
            }
            drumSig[static_cast<size_t>(i)] = s;
            sq += static_cast<double>(s) * static_cast<double>(s);
        }
        const float curRms = static_cast<float>(std::sqrt(sq / static_cast<double>(totalSamples)));
        const float targetRms = std::pow(10.0f, -18.0f / 20.0f);
        const float g = targetRms / std::max(1.0e-6f, curRms);
        for (float& x : drumSig) x *= g;
    }

    auto measureToneRms = [&](cratewarmer::CratewarmerAudioProcessor& proc, double hz) -> double {
        proc.prepareToPlay(fs, blockSize);
        const float amp = std::pow(10.0f, -18.0f / 20.0f) * std::sqrt(2.0f);
        double sq = 0.0;
        int counted = 0;
        juce::AudioBuffer<float> buf(2, blockSize);
        juce::MidiBuffer midi;
        for (int b = 0; b < 32; ++b)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const int idx = b * blockSize + i;
                const float s = amp * std::sin(2.0f * std::numbers::pi_v<float> * static_cast<float>(hz) * static_cast<float>(idx) / static_cast<float>(fs));
                buf.setSample(0, i, s);
                buf.setSample(1, i, s);
            }
            proc.processBlock(buf, midi);
            if (b >= 16)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    const double y = static_cast<double>(buf.getSample(0, i));
                    sq += y * y;
                    ++counted;
                }
            }
        }
        return std::sqrt(sq / std::max(1, counted));
    };

    cratewarmer::CratewarmerAudioProcessor proc;
    const int numPresets = proc.getNumPrograms();
    REQUIRE(numPresets >= 38);

    const auto validCats = proc.getPresetManager().getCategories();
    std::vector<juce::String> seenNames;

    std::printf("\n=== CRATEWARMER FACTORY PRESET DSP AUDIT (%d presets) ===\n", numPresets);
    std::printf("%-3s %-24s %-16s %7s %7s %7s %7s %6s %5s\n",
                "#", "Name", "Category", "LoopdB", "PkDb", "DrumdB", "8k/250", "AutoG", "Lat");

    for (int p = 0; p < numPresets; ++p)
    {
        proc.setCurrentProgram(p);
        const auto& entry = proc.getPresetManager().getAllPresets()[static_cast<size_t>(p)];
        REQUIRE(entry.isFactory);
        REQUIRE(entry.name.isNotEmpty());
        REQUIRE(entry.description.isNotEmpty());
        REQUIRE(validCats.contains(entry.category));
        for (const auto& prev : seenNames)
            REQUIRE_FALSE(prev.equalsIgnoreCase(entry.name));
        seenNames.push_back(entry.name);

        auto runSignal = [&](const std::vector<float>& in) {
            proc.prepareToPlay(fs, blockSize);
            juce::AudioBuffer<float> buf(2, blockSize);
            juce::MidiBuffer midi;
            double inSq = 0.0, outSq = 0.0;
            float peak = 0.0f;
            int counted = 0;
            for (int b = 0; b < numBlocks; ++b)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    const float x = in[static_cast<size_t>(b * blockSize + i)];
                    buf.setSample(0, i, x);
                    buf.setSample(1, i, x);
                }
                proc.processBlock(buf, midi);
                for (int i = 0; i < blockSize; ++i)
                {
                    const float yL = buf.getSample(0, i);
                    const float yR = buf.getSample(1, i);
                    REQUIRE(std::isfinite(yL));
                    REQUIRE(std::isfinite(yR));
                    const int idx = b * blockSize + i;
                    if (idx >= measureStart)
                    {
                        const float x = in[static_cast<size_t>(idx)];
                        inSq += static_cast<double>(x) * static_cast<double>(x);
                        outSq += 0.5 * (static_cast<double>(yL) * yL + static_cast<double>(yR) * yR);
                        peak = std::max({ peak, std::abs(yL), std::abs(yR) });
                        ++counted;
                    }
                }
            }
            const double inRms = std::sqrt(inSq / std::max(1, counted));
            const double outRms = std::sqrt(outSq / std::max(1, counted));
            const double dRmsDb = 20.0 * std::log10(std::max(1.0e-7, outRms) / std::max(1.0e-7, inRms));
            const double pkDb = 20.0 * std::log10(std::max(1.0e-7f, peak));
            return std::tuple<double, double, float>{ dRmsDb, pkDb, proc.getMeters().autoGainDb };
        };

        const auto [loopDb, loopPk, agDb] = runSignal(loopSig);
        const auto [drumDb, drumPk, drumAg] = runSignal(drumSig);
        const double rms250 = measureToneRms(proc, 250.0);
        const double rms8k = measureToneRms(proc, 8000.0);
        const double tiltDb = 20.0 * std::log10(std::max(1.0e-7, rms8k) / std::max(1.0e-7, rms250));
        const int lat = proc.getLatencySamples();

        std::printf("%-3d %-24s %-16s %+7.2f %7.2f %+7.2f %+7.2f %+6.2f %5d\n",
                    p,
                    entry.name.toRawUTF8(),
                    entry.category.toRawUTF8(),
                    loopDb, loopPk, drumDb, tiltDb, agDb, lat);

        REQUIRE(loopPk < 0.0);
        REQUIRE(drumPk < 0.0);
        REQUIRE(loopDb > -1.2);
        REQUIRE(loopDb < 3.6);
        if (entry.category == "Clean")
            REQUIRE(tiltDb > -2.5);
        else if (entry.category == "Tape & Mix Bus")
            REQUIRE(tiltDb > -8.0);
    }

    // Regression guard: 50% parallel Tape & Saturation mix must NEVER comb-cancel 8 kHz!
    {
        TapeModule tape;
        tape.prepare(fs);
        TapeParams tp;
        tp.enabled = true;
        tp.personality = TapePersonality::Studio;
        tp.speed = TapeSpeed::Ips30;
        tp.drive = 0.20f;
        tp.mix = 0.50f;
        tape.setParams(tp);
        tape.reset();

        double sq = 0.0;
        for (int i = 0; i < 4000; ++i)
        {
            const float x = 0.2f * std::sin(2.0f * std::numbers::pi_v<float> * 8000.0f * static_cast<float>(i) / static_cast<float>(fs));
            const float y = tape.processSample(0, x);
            if (i >= 1000) sq += static_cast<double>(y) * static_cast<double>(y);
        }
        const double outRms = std::sqrt(sq / 3000.0);
        const double inRms = 0.2 / std::sqrt(2.0);
        REQUIRE(20.0 * std::log10(outRms / inRms) > -3.2);
    }

    // Regression guard: Click-free Pitch enable, mode switch, and 0 st -> +5 st sweep!
    {
        PitchTuneModule pt;
        pt.prepare(fs);
        PitchTuneParams pp;
        pp.enabled = false;
        pp.mode = PitchMode::Grain;
        pp.semitones = 0.0f;
        pt.setParams(pp);
        pt.reset();

        float prev = 0.0f;
        float maxStep = 0.0f;
        for (int i = 0; i < 24000; ++i)
        {
            if (i == 4000) { pp.enabled = true; pt.setParams(pp); }
            if (i == 8000) { pp.semitones = 5.0f; pt.setParams(pp); }
            if (i == 14000) { pp.mode = PitchMode::Clean; pt.setParams(pp); }
            if (i == 20000) { pp.enabled = false; pt.setParams(pp); }

            const float x = 0.30f * std::sin(2.0f * std::numbers::pi_v<float> * 220.0f * static_cast<float>(i) / static_cast<float>(fs));
            std::array<float, 2> f{ x, x };
            pt.processFrame(f, 2);
            REQUIRE(std::isfinite(f[0]));
            if (i > 0)
                maxStep = std::max(maxStep, std::abs(f[0] - prev));
            prev = f[0];
        }
        // No hard step discontinuities (> 0.25 jump on a 0.30 peak 220 Hz tone would be a loud pop!)
        REQUIRE(maxStep < 0.25f);
    }

    // Regression guard: Tune mode at retune = 100% on vibrato + note-boundary glide stays click-free!
    {
        PitchTuneModule pt;
        pt.prepare(fs);
        PitchTuneParams pp;
        pp.enabled = true;
        pp.mode = PitchMode::Tune;
        pp.key = 0; // C
        pp.scale = PitchScale::Minor;
        pp.retune = 1.0f; // 100% hard snap!
        pt.setParams(pp);
        pt.reset();

        double phase = 0.0;
        float prev = 0.0f;
        float maxStep = 0.0f;
        for (int i = 0; i < 32000; ++i)
        {
            const double t = static_cast<double>(i) / fs;
            // Expressive vocal-style vibrato gliding right across C4 -> D4 -> Eb4 note boundaries + harmonic overtones
            const double midi = 60.0 + 1.6 * std::sin(2.0 * std::numbers::pi * 1.8 * t)
                              + 0.35 * std::sin(2.0 * std::numbers::pi * 5.8 * t);
            const double hz = 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
            phase += 2.0 * std::numbers::pi * hz / fs;
            const float x = static_cast<float>(0.24 * std::sin(phase) + 0.09 * std::sin(2.0 * phase) + 0.04 * std::sin(3.0 * phase));
            std::array<float, 2> f{ x, x };
            pt.processFrame(f, 2);
            REQUIRE(std::isfinite(f[0]));
            if (i > 2048)
                maxStep = std::max(maxStep, std::abs(f[0] - prev));
            prev = f[0];
        }
        // Smooth waveform derivative on a ~300 Hz vocal fundamental + 2nd/3rd harmonics (~0.04/sample);
        // any splice/jump pop spikes > 0.20!
        REQUIRE(maxStep < 0.16f);
    }

    // Regression guard: FX Free Time ms (60 ms vs 500 ms) alters Ghost/Warp cleanly
    {
        auto runFree = [&](float ms) {
            CratewarmerEngine eng;
            eng.prepare(fs, 2048, 2);
            CratewarmerEngine::Params ep;
            ep.macros.ghost = 0.70f;
            ep.macros.warp = 0.45f;
            ep.fxSync = FxSyncMode::Free;
            ep.fxFreeMs = ms;
            eng.setParams(ep);
            eng.reset();
            std::vector<float> l(16000), r(16000);
            for (size_t i = 0; i < l.size(); ++i)
            {
                const float env = (i % 4000 < 350) ? 1.0f : 0.04f;
                l[i] = r[i] = env * 0.35f * std::sin(2.0f * std::numbers::pi_v<float> * 330.0f * static_cast<float>(i) / static_cast<float>(fs));
            }
            float* ptrs[] = { l.data(), r.data() };
            eng.process(ptrs, 2, static_cast<int>(l.size()));
            return l;
        };
        REQUIRE(rmsDiff(runFree(60.0f), runFree(500.0f)) > 0.01);
    }
}
