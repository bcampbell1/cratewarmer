#include "dsp/modules/movement/MovementModule.h"
#include "dsp/core/Quantizer.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace chonkbox::dsp
{
namespace
{
int nextPowerOfTwo(int v) noexcept
{
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}
} // namespace

void MovementModule::prepare(double sampleRate)
{
    sampleRate_ = std::max(1.0, sampleRate);
    // Max 45 ms delay buffer (power of two for fast masking, zero callback allocation).
    const int minSamples = static_cast<int>(std::ceil(sampleRate_ * 0.045)) + 16;
    const int bufSize = nextPowerOfTwo(std::max(256, minSamples));
    delayMask_ = bufSize - 1;

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        delayBuf_[static_cast<size_t>(ch)].assign(static_cast<size_t>(bufSize), 0.0f);
        noiseLP_[static_cast<size_t>(ch)].prepare(sampleRate_);
        noiseLP_[static_cast<size_t>(ch)].setCutoffHz(9500.0);
    }

    wowSmooth_.prepare(sampleRate_, 0.025);
    flutterSmooth_.prepare(sampleRate_, 0.025);
    driftSmooth_.prepare(sampleRate_, 0.030);
    noiseSmooth_.prepare(sampleRate_, 0.015);
    jitterSmooth_.prepare(sampleRate_, 0.020);
    widthSmooth_.prepare(sampleRate_, 0.015);
    activeSmooth_.prepare(sampleRate_, 0.006);

    reset();
}

void MovementModule::reset() noexcept
{
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        auto& buf = delayBuf_[static_cast<size_t>(ch)];
        std::fill(buf.begin(), buf.end(), 0.0f);
        noiseLP_[static_cast<size_t>(ch)].reset();
    }

    writePos_ = 0;
    wowPhase_ = 0.0;
    flutterPhaseA_ = 0.0;
    flutterPhaseB_ = 0.0;
    driftState_ = 0.0;
    driftTarget_ = 0.0;
    driftCounter_ = 0;
    pinkState0_.fill(0.0);
    pinkState1_.fill(0.0);
    pinkState2_.fill(0.0);

    lastSeed_ = params_.seed;
    rngState_ = static_cast<uint64_t>(params_.seed) * 0x9e3779b97f4a7c15ULL + 1ULL;
    currentJitterRatio_ = 0.0f;

    wowSmooth_.setCurrentAndTargetValue(clampValue(params_.wow, 0.0f, 1.0f));
    flutterSmooth_.setCurrentAndTargetValue(clampValue(params_.flutter, 0.0f, 1.0f));
    driftSmooth_.setCurrentAndTargetValue(clampValue(params_.drift, 0.0f, 1.0f));
    noiseSmooth_.setCurrentAndTargetValue(clampValue(params_.noise, 0.0f, 1.0f));
    jitterSmooth_.setCurrentAndTargetValue(clampValue(params_.clockInstability, 0.0f, 1.0f));
    widthSmooth_.setCurrentAndTargetValue(clampValue(params_.width, 0.0f, 1.0f));
    activeSmooth_.setCurrentAndTargetValue(params_.enabled ? 1.0f : 0.0f);
}

void MovementModule::setParams(const MovementParams& params) noexcept
{
    if (params.seed != lastSeed_)
    {
        lastSeed_ = params.seed;
        rngState_ = static_cast<uint64_t>(params.seed) * 0x9e3779b97f4a7c15ULL + 1ULL;
    }

    params_ = params;
    wowSmooth_.setTargetValue(clampValue(params_.wow, 0.0f, 1.0f));
    flutterSmooth_.setTargetValue(clampValue(params_.flutter, 0.0f, 1.0f));
    driftSmooth_.setTargetValue(clampValue(params_.drift, 0.0f, 1.0f));
    noiseSmooth_.setTargetValue(clampValue(params_.noise, 0.0f, 1.0f));
    jitterSmooth_.setTargetValue(clampValue(params_.clockInstability, 0.0f, 1.0f));
    widthSmooth_.setTargetValue(clampValue(params_.width, 0.0f, 1.0f));
    activeSmooth_.setTargetValue(params_.enabled ? 1.0f : 0.0f);
}

void MovementModule::advanceModulation() noexcept
{
    const double twoPi = 2.0 * std::numbers::pi;
    wowPhase_ += (0.55 / sampleRate_) * twoPi;
    if (wowPhase_ >= twoPi) wowPhase_ -= twoPi;

    flutterPhaseA_ += (5.8 / sampleRate_) * twoPi;
    if (flutterPhaseA_ >= twoPi) flutterPhaseA_ -= twoPi;

    flutterPhaseB_ += (8.3 / sampleRate_) * twoPi;
    if (flutterPhaseB_ >= twoPi) flutterPhaseB_ -= twoPi;

    // Slow random drift updated roughly every 350 ms.
    if (++driftCounter_ >= static_cast<int>(sampleRate_ * 0.35))
    {
        driftCounter_ = 0;
        driftTarget_ = static_cast<double>(nextUniformBipolar(rngState_)) * 2.0;
    }
    driftState_ += (driftTarget_ - driftState_) * (1.0 / (sampleRate_ * 1.4));

    // Clock instability jitter ratio fed into SamplerModule.
    const double jitterAmt = static_cast<double>(jitterSmooth_.getCurrentValue());
    if (jitterAmt > 1.0e-5)
    {
        const double randStep = static_cast<double>(nextUniformBipolar(rngState_)) * 2.0;
        const double modJitter = 0.65 * randStep + 0.35 * std::sin(flutterPhaseB_);
        currentJitterRatio_ = static_cast<float>(std::clamp(modJitter * jitterAmt * 0.045, -0.08, 0.08));
    }
    else
    {
        currentJitterRatio_ = 0.0f;
    }
}

double MovementModule::readCubic(size_t ch, double delaySamples) const noexcept
{
    const auto& buf = delayBuf_[ch];
    if (buf.empty())
        return 0.0;

    const double maxDelay = static_cast<double>(delayMask_ - 3);
    const double clampedDelay = std::clamp(delaySamples, 1.0, maxDelay);
    const double readPos = static_cast<double>(writePos_) - clampedDelay;
    const int idx1 = static_cast<int>(std::floor(readPos));
    const double frac = readPos - static_cast<double>(idx1);

    const auto at = [&](int i) noexcept -> double {
        return static_cast<double>(buf[static_cast<size_t>(i & delayMask_)]);
    };

    const double y0 = at(idx1 - 1);
    const double y1 = at(idx1);
    const double y2 = at(idx1 + 1);
    const double y3 = at(idx1 + 2);

    // 4-point cubic Hermite interpolation (smooth HF preservation under pitch wobble).
    const double c0 = y1;
    const double c1 = 0.5 * (y2 - y0);
    const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

void MovementModule::processFrame(float* const* channelData, int numChannels, int sampleIndex) noexcept
{
    const float wow = wowSmooth_.getNextValue();
    const float flutter = flutterSmooth_.getNextValue();
    const float drift = driftSmooth_.getNextValue();
    const float noise = noiseSmooth_.getNextValue();
    jitterSmooth_.advance();
    const float width = widthSmooth_.getNextValue();
    const float active = activeSmooth_.getNextValue();

    advanceModulation();

    if (active <= 1.0e-5f || channelData == nullptr || numChannels <= 0)
    {
        currentJitterRatio_ = 0.0f;
        return;
    }

    const int safeChannels = std::min(numChannels, kMaxChannels);
    const double baseDelayMs = 10.0;
    const double wowDepthMs = static_cast<double>(wow) * 3.8;
    const double flutterDepthMs = static_cast<double>(flutter) * 0.65;
    const double driftDepthMs = static_cast<double>(drift) * 4.5;

    std::array<double, 2> outFrame{ 0.0, 0.0 };
    std::array<double, 2> dryFrame{ 0.0, 0.0 };

    const bool modActive = (wow > 1.0e-4f || flutter > 1.0e-4f || drift > 1.0e-4f);

    for (int ch = 0; ch < safeChannels; ++ch)
    {
        if (channelData[ch] == nullptr)
            continue;
        const size_t idx = static_cast<size_t>(ch);
        const float rawIn = sanitizeSample(channelData[ch][sampleIndex]);
        dryFrame[idx] = static_cast<double>(rawIn);
        delayBuf_[idx][static_cast<size_t>(writePos_)] = rawIn;

        double sig = dryFrame[idx];
        if (modActive)
        {
            // Subtle stereo phase offset between L & R modulation.
            const double stereoOffset = (ch == 1) ? (0.45 * static_cast<double>(width)) : 0.0;
            const double wowVal = std::sin(wowPhase_ + stereoOffset);
            const double flutterVal = 0.65 * std::sin(flutterPhaseA_ + stereoOffset * 1.3)
                                    + 0.35 * std::sin(flutterPhaseB_ - stereoOffset);
            const double delayMs = baseDelayMs + wowVal * wowDepthMs
                                 + flutterVal * flutterDepthMs + driftState_ * driftDepthMs;
            sig = readCubic(idx, delayMs * 0.001 * sampleRate_);
        }

        // Subtle pink-tilted analog tape noise / sparse micro-dust when NOISE > 0.
        if (noise > 1.0e-4f)
        {
            const double white = static_cast<double>(nextUniformBipolar(rngState_)) * 2.0;
            pinkState0_[idx] = 0.997 * pinkState0_[idx] + white * 0.029;
            pinkState1_[idx] = 0.985 * pinkState1_[idx] + white * 0.032;
            pinkState2_[idx] = 0.950 * pinkState2_[idx] + white * 0.048;
            const double pink = (pinkState0_[idx] + pinkState1_[idx] + pinkState2_[idx] + white * 0.08) * 0.5;
            double dust = 0.0;
            if (noise > 0.25f)
            {
                const float r = nextUniformBipolar(rngState_);
                if (r > 0.4992f)
                    dust = static_cast<double>(r - 0.4992f) * 320.0 * static_cast<double>(noise - 0.25f);
            }
            const double hiss = noiseLP_[idx].processLowPass(pink + dust);
            // Kept tasteful: -60 dB at gentle settings up to ~-28 dB at 100%.
            const double noiseGain = static_cast<double>(noise) * static_cast<double>(noise) * 0.038;
            sig += hiss * noiseGain;
        }

        outFrame[idx] = sig;
    }

    // Mid/Side stereo width adjustment (width = 0.5 is neutral).
    if (safeChannels == 2)
    {
        const double mid = 0.5 * (outFrame[0] + outFrame[1]);
        const double side = 0.5 * (outFrame[0] - outFrame[1]) * (static_cast<double>(width) * 2.0);
        outFrame[0] = mid + side;
        outFrame[1] = mid - side;
    }

    for (int ch = 0; ch < safeChannels; ++ch)
    {
        if (channelData[ch] == nullptr)
            continue;
        const size_t idx = static_cast<size_t>(ch);
        const double blended = dryFrame[idx] + static_cast<double>(active) * (outFrame[idx] - dryFrame[idx]);
        channelData[ch][sampleIndex] = sanitizeSample(static_cast<float>(blended));
    }

    writePos_ = (writePos_ + 1) & delayMask_;
}
} // namespace chonkbox::dsp
