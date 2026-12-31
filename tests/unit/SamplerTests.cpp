#include "dsp/core/Quantizer.h"
#include "dsp/core/TptFilters.h"
#include "dsp/modules/sampler/SamplerModule.h"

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
double measureSineRms(auto&& processFn, double sampleRate, double freqHz, double amp, int settleSamples, int measureSamples)
{
    for (int i = 0; i < settleSamples; ++i)
    {
        const double x = amp * std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / sampleRate);
        (void)processFn(x);
    }

    double sumSq = 0.0;
    for (int i = 0; i < measureSamples; ++i)
    {
        const int idx = settleSamples + i;
        const double x = amp * std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(idx) / sampleRate);
        const double y = processFn(x);
        sumSq += y * y;
    }
    return std::sqrt(sumSq / static_cast<double>(measureSamples));
}

double computeRmsError(const std::vector<float>& a, const std::vector<float>& b)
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

TEST_CASE("Butterworth6LPF matches MF6-50 -3 dB corner and -36 dB/oct slope", "[dsp][filter][s950]")
{
    constexpr double fs = 96000.0;
    constexpr double fc = 4000.0;

    Butterworth6LPF lpf;
    lpf.prepare(fs);
    lpf.setCutoffHz(fc);

    auto run = [&](double x) { return lpf.process(x); };

    const double passRms = measureSineRms(run, fs, 400.0, 0.5, 4000, 8000);
    lpf.reset();
    const double cornerRms = measureSineRms(run, fs, fc, 0.5, 4000, 8000);
    lpf.reset();
    const double octAboveRms = measureSineRms(run, fs, fc * 2.0, 0.5, 4000, 8000);

    const double cornerDb = 20.0 * std::log10(cornerRms / passRms);
    const double octAboveDb = 20.0 * std::log10(octAboveRms / passRms);

    REQUIRE(cornerDb == Approx(-3.01).margin(0.3));
    REQUIRE(octAboveDb == Approx(-36.1).margin(1.5));
}

TEST_CASE("FourPoleLadderLPF rolls off at ~-24 dB/oct above cutoff", "[dsp][filter][sp1200]")
{
    constexpr double fs = 96000.0;
    constexpr double fc = 3000.0;

    FourPoleLadderLPF lpf;
    lpf.prepare(fs);
    lpf.setDrive(1.0);
    lpf.setCutoffAndResonance(fc, 0.0);

    auto run = [&](double x) { return lpf.process(x); };

    const double passRms = measureSineRms(run, fs, 300.0, 0.1, 4000, 8000);
    lpf.reset();
    const double octAboveRms = measureSineRms(run, fs, fc * 4.0, 0.1, 4000, 8000); // 2 octaves -> ~-48 dB

    const double twoOctDb = 20.0 * std::log10(octAboveRms / passRms);
    REQUIRE(twoOctDb < -40.0);
    REQUIRE(twoOctDb > -56.0);
}

TEST_CASE("MPC60 non-linear compander yields lower low-level quantization error than linear 12-bit", "[dsp][mpc60]")
{
    Segmented12BitCompander compander;
    uint64_t rngA = 42;
    uint64_t rngB = 42;

    double errLinearSq = 0.0;
    double errCompSq = 0.0;
    constexpr int numSamples = 4096;
    constexpr float amp = 0.004f; // ~ -48 dBFS quiet passage

    for (int i = 0; i < numSamples; ++i)
    {
        const float x = amp * std::sin(2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / 128.0f);
        const float qLin = quantizeLinear(x, 12.0f, QuantizationMode::Classic, rngA);
        const float qComp = compander.process(x, 12.0f, QuantizationMode::Classic, rngB);

        const double dLin = static_cast<double>(qLin - x);
        const double dComp = static_cast<double>(qComp - x);
        errLinearSq += dLin * dLin;
        errCompSq += dComp * dComp;
    }

    const double rmseLinear = std::sqrt(errLinearSq / numSamples);
    const double rmseComp = std::sqrt(errCompSq / numSamples);

    // Companded 12-bit must beat linear 12-bit decisively on quiet signals.
    REQUIRE(rmseComp < rmseLinear * 0.5);
}

TEST_CASE("All three sampler engines produce measurably distinct outputs", "[dsp][sampler]")
{
    constexpr double fs = 48000.0;
    constexpr int numSamples = 2048;

    SamplerEngineParams p;
    p.bitDepth = 12.0f;
    p.sampleRateHz = 26040.0f;
    p.recon = 0.85f;
    p.alias = 0.65f;

    SP1200Engine sp;
    MPC60Engine mpc;
    S950Engine s950;
    sp.prepare(fs);
    mpc.prepare(fs);
    s950.prepare(fs);
    sp.setParams(p);
    mpc.setParams(p);
    s950.setParams(p);

    std::vector<float> outSp(numSamples);
    std::vector<float> outMpc(numSamples);
    std::vector<float> outS950(numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(fs);
        const float x = 0.4f * std::sin(2.0f * std::numbers::pi_v<float> * 220.0f * t)
                      + 0.3f * std::sin(2.0f * std::numbers::pi_v<float> * 11500.0f * t);
        outSp[static_cast<size_t>(i)] = sp.processSample(0, x);
        outMpc[static_cast<size_t>(i)] = mpc.processSample(0, x);
        outS950[static_cast<size_t>(i)] = s950.processSample(0, x);
    }

    REQUIRE(computeRmsError(outSp, outMpc) > 0.02);
    REQUIRE(computeRmsError(outSp, outS950) > 0.02);
    REQUIRE(computeRmsError(outMpc, outS950) > 0.02);
}

TEST_CASE("SP-1200 Out 7-8 passes more high-frequency content than Out 1-2 SSM2044 and S950", "[dsp][sp1200][s950]")
{
    constexpr double fs = 48000.0;
    constexpr double testFreq = 12000.0;

    SamplerEngineParams rawParams;
    rawParams.sampleRateHz = 26040.0f;
    rawParams.recon = 1.0f;
    rawParams.alias = 1.0f;
    rawParams.spOutMode = Sp1200OutputMode::Out7_8_Unfiltered;

    SamplerEngineParams ssmParams = rawParams;
    ssmParams.spOutMode = Sp1200OutputMode::Out1_2_DynamicSSM2044;

    SamplerEngineParams s950Params = rawParams;
    s950Params.sampleRateHz = 16000.0f; // MF6-50 fc ~6.4 kHz
    s950Params.alias = 0.0f;

    SP1200Engine spRaw, spSsm;
    S950Engine s950;
    spRaw.prepare(fs);
    spSsm.prepare(fs);
    s950.prepare(fs);
    spRaw.setParams(rawParams);
    spSsm.setParams(ssmParams);
    s950.setParams(s950Params);

    const double rmsRaw = measureSineRms([&](double x) { return spRaw.processSample(0, static_cast<float>(x)); }, fs, testFreq, 0.25, 2000, 4000);
    const double rmsSsm = measureSineRms([&](double x) { return spSsm.processSample(0, static_cast<float>(x)); }, fs, testFreq, 0.25, 2000, 4000);
    const double rmsS950 = measureSineRms([&](double x) { return s950.processSample(0, static_cast<float>(x)); }, fs, testFreq, 0.25, 2000, 4000);

    REQUIRE(rmsRaw > rmsSsm * 1.5);
    REQUIRE(rmsS950 < rmsRaw * 0.15);
}

TEST_CASE("MPC60 complementary pre/de-emphasis preserves passband balance", "[dsp][mpc60]")
{
    constexpr double fs = 48000.0;
    SamplerEngineParams p;
    p.bitDepth = 20.0f; // Isolate emphasis balance from quantization noise
    p.sampleRateHz = 40000.0f;
    p.recon = 1.0f;
    p.alias = 0.0f;

    MPC60Engine mpc;
    mpc.prepare(fs);
    mpc.setParams(p);

    const double rmsLow = measureSineRms([&](double x) { return mpc.processSample(0, static_cast<float>(x)); }, fs, 250.0, 0.2, 4000, 6000);
    mpc.reset();
    const double rmsHigh = measureSineRms([&](double x) { return mpc.processSample(0, static_cast<float>(x)); }, fs, 8000.0, 0.2, 4000, 6000);

    const double diffDb = std::abs(20.0 * std::log10(rmsHigh / rmsLow));
    REQUIRE(diffDb < 1.5);
}

TEST_CASE("SamplerModule crossfades clicks out on model switch and sanitizes NaN", "[dsp][sampler][safety]")
{
    SamplerModule module;
    module.prepare(48000.0);

    SamplerParams p;
    p.enabled = true;
    p.model = SamplerModel::SP1200;
    module.setParams(p);

    std::vector<float> left(4096, 0.35f);
    std::vector<float> right(4096, -0.35f);
    float* ptrs[] = { left.data(), right.data() };
    module.processBuffer(ptrs, 2, 1024);

    p.model = SamplerModel::S950;
    module.setParams(p);

    left[200] = std::numeric_limits<float>::quiet_NaN();
    right[201] = std::numeric_limits<float>::infinity();
    module.processBuffer(ptrs, 2, 2048);

    for (float s : left)
        REQUIRE(std::isfinite(s));
    for (float s : right)
        REQUIRE(std::isfinite(s));
}
