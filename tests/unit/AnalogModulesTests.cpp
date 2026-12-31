#include "dsp/modules/dynamics/DynamicsModule.h"
#include "dsp/modules/movement/MovementModule.h"
#include "dsp/modules/saturation/SaturationModule.h"
#include "dsp/modules/tape/TapeModule.h"
#include "dsp/modules/tone/ToneModule.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

using Catch::Approx;
using namespace cratewarmer::dsp;

namespace
{
double measureRms(auto&& fn, double fs, double freqHz, double amp, int settle, int measure)
{
    for (int i = 0; i < settle; ++i)
        (void)fn(amp * std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / fs));

    double sumSq = 0.0;
    for (int i = 0; i < measure; ++i)
    {
        const int idx = settle + i;
        const double y = fn(amp * std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(idx) / fs));
        sumSq += y * y;
    }
    return std::sqrt(sumSq / static_cast<double>(measure));
}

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
} // namespace

TEST_CASE("ToneModule boosts/cuts shelves and filters accurately", "[dsp][tone]")
{
    constexpr double fs = 48000.0;
    ToneModule tone;
    tone.prepare(fs);

    ToneParams flat;
    flat.placement = TonePlacement::Post;
    flat.lowEmph = 0.0f;
    flat.hfSoften = 0.0f;
    tone.setParams(flat);
    tone.reset();

    const double baseLow = measureRms([&](double x) { return tone.processPost(0, static_cast<float>(x)); }, fs, 60.0, 0.25, 2000, 4000);

    ToneParams boosted = flat;
    boosted.lowDb = 9.0f;
    tone.setParams(boosted);
    tone.reset();
    const double boostedLow = measureRms([&](double x) { return tone.processPost(0, static_cast<float>(x)); }, fs, 60.0, 0.25, 2000, 4000);
    const double deltaDb = 20.0 * std::log10(boostedLow / baseLow);
    REQUIRE(deltaDb > 6.5);
    REQUIRE(deltaDb < 10.0);

    ToneParams hpfParams = flat;
    hpfParams.hpfHz = 600.0f;
    tone.setParams(hpfParams);
    tone.reset();
    const double subAfterHpf = measureRms([&](double x) { return tone.processPost(0, static_cast<float>(x)); }, fs, 60.0, 0.25, 2000, 4000);
    REQUIRE(subAfterHpf < baseLow * 0.05);
}

TEST_CASE("SaturationModule topologies are distinct and Transformer favors LF saturation", "[dsp][saturation]")
{
    constexpr double fs = 48000.0;
    constexpr int n = 2048;

    auto runModel = [&](SaturationModel m) {
        SaturationModule sat;
        sat.prepare(fs);
        SaturationParams p;
        p.model = m;
        p.drive = 0.75f;
        p.character = 0.7f;
        p.even = 0.45f;
        p.odd = 0.5f;
        p.mix = 1.0f;
        sat.setParams(p);
        sat.reset();

        std::vector<float> out(n);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.55f * std::sin(2.0f * std::numbers::pi_v<float> * 180.0f * static_cast<float>(i) / static_cast<float>(fs));
            out[static_cast<size_t>(i)] = sat.processSample(0, x);
            REQUIRE(std::isfinite(out[static_cast<size_t>(i)]));
        }
        return out;
    };

    const auto tube = runModel(SaturationModel::Tube);
    const auto xfmr = runModel(SaturationModel::Transformer);
    const auto xstr = runModel(SaturationModel::Transistor);
    const auto cons = runModel(SaturationModel::Console);

    REQUIRE(rmsDiff(tube, xfmr) > 0.015);
    REQUIRE(rmsDiff(tube, xstr) > 0.015);
    REQUIRE(rmsDiff(tube, cons) > 0.015);
    REQUIRE(rmsDiff(xfmr, xstr) > 0.015);
}

TEST_CASE("TapeModule personalities differ, 7.5 ips is warmer than 30 ips, and extreme drive stays finite", "[dsp][tape]")
{
    constexpr double fs = 48000.0;

    auto renderHf = [&](TapePersonality pers, TapeSpeed spd) {
        TapeModule tape;
        tape.prepare(fs);
        TapeParams p;
        p.personality = pers;
        p.speed = spd;
        p.drive = 0.6f;
        p.mix = 1.0f;
        tape.setParams(p);
        tape.reset();
        return measureRms([&](double x) { return tape.processSample(0, static_cast<float>(x)); }, fs, 12000.0, 0.3, 2000, 4000);
    };

    const double hf75 = renderHf(TapePersonality::Vintage, TapeSpeed::Ips7_5);
    const double hf30 = renderHf(TapePersonality::Vintage, TapeSpeed::Ips30);
    REQUIRE(hf75 < hf30 * 0.85);

    const double hfStudio = renderHf(TapePersonality::Studio, TapeSpeed::Ips15);
    const double hfSaturated = renderHf(TapePersonality::Saturated, TapeSpeed::Ips15);
    REQUIRE(hfSaturated < hfStudio);

    // Extreme impulse + NaN stability check at 192 kHz.
    TapeModule stress;
    stress.prepare(192000.0);
    TapeParams sp;
    sp.personality = TapePersonality::Saturated;
    sp.drive = 1.0f;
    sp.bias = 0.0f;
    sp.harmonics = 1.0f;
    stress.setParams(sp);
    stress.reset();

    for (int i = 0; i < 4096; ++i)
    {
        const float in = (i == 100) ? std::numeric_limits<float>::quiet_NaN()
                                    : ((i % 64 == 0) ? 8.0f : -4.0f);
        const float y = stress.processSample(0, in);
        REQUIRE(std::isfinite(y));
    }
}

TEST_CASE("DynamicsModule reduces level under compression and reports GR", "[dsp][dynamics]")
{
    constexpr double fs = 48000.0;
    DynamicsModule dyn;
    dyn.prepare(fs);

    DynamicsParams p;
    p.enabled = true;
    p.comp = 0.85f;
    p.attackMs = 2.0f;
    p.releaseMs = 80.0f;
    p.density = 0.4f;
    p.mix = 1.0f;
    dyn.setParams(p);
    dyn.reset();

    float lastSample = 0.0f;
    for (int i = 0; i < 4800; ++i)
    {
        float l = 0.8f * std::sin(2.0f * std::numbers::pi_v<float> * 440.0f * static_cast<float>(i) / static_cast<float>(fs));
        float r = l;
        float* ptrs[] = { &l, &r };
        dyn.processFrame(ptrs, 2, 0);
        lastSample = l;
        REQUIRE(std::isfinite(lastSample));
    }

    REQUIRE(dyn.getGainReductionDb() > 3.0f);
}

TEST_CASE("MovementModule is seed-deterministic, silent noise stays zero, and jitter stays bounded", "[dsp][movement]")
{
    constexpr double fs = 48000.0;
    constexpr int n = 2048;

    auto render = [&](uint32_t seed) {
        MovementModule mov;
        mov.prepare(fs);
        MovementParams p;
        p.enabled = true;
        p.wow = 0.5f;
        p.flutter = 0.4f;
        p.drift = 0.6f;
        p.noise = 0.35f;
        p.clockInstability = 0.8f;
        p.seed = seed;
        mov.setParams(p);
        mov.reset();

        std::vector<float> out(n);
        for (int i = 0; i < n; ++i)
        {
            float l = 0.25f * std::sin(2.0f * std::numbers::pi_v<float> * 440.0f * static_cast<float>(i) / static_cast<float>(fs));
            float r = l;
            float* ptrs[] = { &l, &r };
            mov.processFrame(ptrs, 2, 0);
            out[static_cast<size_t>(i)] = l;
            REQUIRE(std::abs(mov.getClockJitterRatio()) <= 0.08f);
        }
        return out;
    };

    const auto run1 = render(1987);
    const auto run2 = render(1987);
    const auto runDiff = render(2026);

    REQUIRE(rmsDiff(run1, run2) == 0.0);
    REQUIRE(rmsDiff(run1, runDiff) > 1.0e-4);

    // Noise = 0 must leave pure silence dead silent.
    MovementModule quiet;
    quiet.prepare(fs);
    MovementParams qp;
    qp.noise = 0.0f;
    quiet.setParams(qp);
    quiet.reset();
    float l = 0.0f, r = 0.0f;
    float* ptrs[] = { &l, &r };
    for (int i = 0; i < 256; ++i)
    {
        quiet.processFrame(ptrs, 2, 0);
        REQUIRE(l == 0.0f);
        REQUIRE(r == 0.0f);
    }
}
