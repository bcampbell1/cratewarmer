#include "dsp/core/Safety.h"
#include "dsp/engine/PassThroughEngine.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <vector>

using Catch::Approx;
using cratewarmer::dsp::PassThroughEngine;

TEST_CASE("Unity pass-through null-tests exactly", "[dsp][passthrough]")
{
    PassThroughEngine engine;
    engine.prepare(48000.0, 256, 2);

    constexpr int numSamples = 128;
    std::vector<float> left(numSamples);
    std::vector<float> right(numSamples);
    std::vector<float> origL(numSamples);
    std::vector<float> origR(numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const float phase = static_cast<float>(i) * 0.17f;
        left[static_cast<size_t>(i)] = origL[static_cast<size_t>(i)] = std::sin(phase);
        right[static_cast<size_t>(i)] = origR[static_cast<size_t>(i)] = std::cos(phase);
    }

    float* ptrs[] = { left.data(), right.data() };
    engine.process(ptrs, 2, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        REQUIRE(left[static_cast<size_t>(i)] == origL[static_cast<size_t>(i)]);
        REQUIRE(right[static_cast<size_t>(i)] == origR[static_cast<size_t>(i)]);
    }
    REQUIRE(engine.getLatencySamples() == 0);
}

TEST_CASE("Gain staging applies accurate dB scaling after smoothing settles", "[dsp][gain]")
{
    PassThroughEngine engine;
    engine.prepare(48000.0, 512, 2);

    PassThroughEngine::Params p;
    p.inputGainDb = 6.0f;
    p.outputGainDb = -12.0f;
    p.mix = 1.0f;
    engine.setParams(p);

    // Run ~100 ms so exponential smoothers settle completely.
    constexpr int numSamples = 4800;
    std::vector<float> left(numSamples, 0.5f);
    std::vector<float> right(numSamples, -0.5f);
    float* ptrs[] = { left.data(), right.data() };
    engine.process(ptrs, 2, numSamples);

    const float expectedScale = cratewarmer::dsp::dbToLinear(-6.0f);
    REQUIRE(left.back() == Approx(0.5f * expectedScale).margin(1.0e-5f));
    REQUIRE(right.back() == Approx(-0.5f * expectedScale).margin(1.0e-5f));
}

TEST_CASE("Dry/wet mix blends input and gained signal smoothly", "[dsp][mix]")
{
    PassThroughEngine engine;
    engine.prepare(48000.0, 512, 1);

    PassThroughEngine::Params p;
    p.inputGainDb = 6.0206f; // ~2x linear
    p.outputGainDb = 0.0f;
    p.mix = 0.5f;
    engine.setParams(p);

    constexpr int numSamples = 4800;
    std::vector<float> mono(numSamples, 0.25f);
    float* ptrs[] = { mono.data() };
    engine.process(ptrs, 1, numSamples);

    const float expected = 0.25f + 0.5f * (0.25f * cratewarmer::dsp::dbToLinear(6.0206f) - 0.25f);
    REQUIRE(mono.back() == Approx(expected).margin(1.0e-5f));
}

TEST_CASE("Bypass crossfades smoothly with no hard jump", "[dsp][bypass]")
{
    PassThroughEngine engine;
    engine.prepare(48000.0, 256, 2);

    PassThroughEngine::Params activeParams;
    activeParams.outputGainDb = -60.0f;
    engine.setParams(activeParams);
    engine.reset();

    // Flip to bypass on a DC signal and check max single-sample jump is small.
    PassThroughEngine::Params bypassParams = activeParams;
    bypassParams.bypassed = true;
    engine.setParams(bypassParams);

    constexpr int numSamples = 4096;
    std::vector<float> left(numSamples, 1.0f);
    std::vector<float> right(numSamples, 1.0f);
    float* ptrs[] = { left.data(), right.data() };
    engine.process(ptrs, 2, numSamples);

    float maxDelta = 0.0f;
    for (int i = 1; i < numSamples; ++i)
    {
        const float delta = std::abs(left[static_cast<size_t>(i)] - left[static_cast<size_t>(i - 1)]);
        if (delta > maxDelta)
            maxDelta = delta;
    }

    REQUIRE(maxDelta < 0.02f);
    REQUIRE(left.back() == Approx(1.0f).margin(1.0e-5f));
}

TEST_CASE("NaN and infinite input samples are sanitized to zero", "[dsp][safety]")
{
    PassThroughEngine engine;
    engine.prepare(48000.0, 64, 2);

    std::vector<float> left = { 0.5f, std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity(), -0.5f };
    std::vector<float> right = { -std::numeric_limits<float>::infinity(), 0.25f,
                                 std::numeric_limits<float>::signaling_NaN(), 0.75f };
    float* ptrs[] = { left.data(), right.data() };
    engine.process(ptrs, 2, static_cast<int>(left.size()));

    for (float s : left)
        REQUIRE(std::isfinite(s));
    for (float s : right)
        REQUIRE(std::isfinite(s));

    REQUIRE(left[1] == 0.0f);
    REQUIRE(left[2] == 0.0f);
    REQUIRE(right[0] == 0.0f);
    REQUIRE(right[2] == 0.0f);
}
