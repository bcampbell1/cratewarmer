#include "dsp/modules/movement/MovementModule.h"
#include "dsp/core/Quantizer.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cratewarmer::dsp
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
    baseDelaySamples_ = std::max(4, static_cast<int>(std::lround(sampleRate_ * 0.006))); // tight 6.0 ms nominal center
    const int minSamples = static_cast<int>(std::ceil(sampleRate_ * 0.045)) + 16;
    const int bufSize = nextPowerOfTwo(std::max(256, minSamples));
    delayMask_ = bufSize - 1;

    envAttackCoeff_ = std::exp(-1.0 / (sampleRate_ * 0.035));
    envReleaseCoeff_ = std::exp(-1.0 / (sampleRate_ * 0.320));

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        delayBuf_[idx].assign(static_cast<size_t>(bufSize), 0.0f);
        noiseLP_[idx].prepare(sampleRate_);
        noiseLP_[idx].setCutoffHz(9500.0);
        crackleHP_[idx].prepare(sampleRate_);
        crackleHP_[idx].setCutoffHz(1400.0);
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
        const size_t idx = static_cast<size_t>(ch);
        std::fill(delayBuf_[idx].begin(), delayBuf_[idx].end(), 0.0f);
        noiseLP_[idx].reset();
        crackleHP_[idx].reset();
    }

    writePos_ = 0;
    wowPhase_ = 0.0;
    flutterPhaseA_ = 0.0;
    flutterPhaseB_ = 0.0;
    humPhase_ = 0.0;
    driftState_ = 0.0;
    driftTarget_ = 0.0;
    driftCounter_ = 0;
    signalEnv_ = 0.0;
    pinkState0_.fill(0.0);
    pinkState1_.fill(0.0);
    pinkState2_.fill(0.0);
    crackleState_.fill(0.0);
    sparkleDecay_ = 0.0;
    dustSparkle_.store(0.0f, std::memory_order_relaxed);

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
        rngState_ = static_cast<uint64_t>(params_.seed) * 0x9e3779b97f4a7c15ULL + 1ULL;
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

    humPhase_ += (60.0 / sampleRate_) * twoPi;
    if (humPhase_ >= twoPi) humPhase_ -= twoPi;

    if (++driftCounter_ >= static_cast<int>(sampleRate_ * 0.35))
    {
        driftCounter_ = 0;
        driftTarget_ = static_cast<double>(nextUniformBipolar(rngState_)) * 2.0;
    }
    driftState_ += (driftTarget_ - driftState_) * (1.0 / (sampleRate_ * 1.4));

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

    if (channelData == nullptr || numChannels <= 0)
    {
        currentJitterRatio_ = 0.0f;
        sparkleDecay_ = 0.0;
        dustSparkle_.store(0.0f, std::memory_order_relaxed);
        return;
    }

    const int safeChannels = std::min(numChannels, kMaxChannels);

    // Keep the delay line continuously fed even when bypassed so toggling Movement ON never bursts stale audio.
    if (active <= 1.0e-5f)
    {
        for (int ch = 0; ch < safeChannels; ++ch)
        {
            if (channelData[ch] != nullptr)
                delayBuf_[static_cast<size_t>(ch)][static_cast<size_t>(writePos_)] = sanitizeSample(channelData[ch][sampleIndex]);
        }
        writePos_ = (writePos_ + 1) & delayMask_;
        currentJitterRatio_ = 0.0f;
        sparkleDecay_ = 0.0;
        dustSparkle_.store(0.0f, std::memory_order_relaxed);
        return;
    }

    // Tight 6.0 ms nominal center (max total excursion 2.6 + 0.5 + 2.4 = 5.5 ms -> stays >= 0.5 ms safely).
    const double baseDelaySamp = static_cast<double>(baseDelaySamples_);
    const double wowDepthMs = static_cast<double>(wow) * 2.6;
    const double flutterDepthMs = static_cast<double>(flutter) * 0.50;
    const double driftDepthMs = static_cast<double>(drift) * 2.4;

    std::array<double, 2> outFrame{ 0.0, 0.0 };
    std::array<double, 2> dryFrame{ 0.0, 0.0 };

    // Track stereo input envelope for musical noise auto-ducking (breathes with audio, ducks in silence)
    double frameAbs = 0.0;
    for (int ch = 0; ch < safeChannels; ++ch)
    {
        if (channelData[ch] != nullptr)
            frameAbs = std::max(frameAbs, std::abs(static_cast<double>(sanitizeSample(channelData[ch][sampleIndex]))));
    }
    const double envCoeff = (frameAbs > signalEnv_) ? envAttackCoeff_ : envReleaseCoeff_;
    signalEnv_ = frameAbs + envCoeff * (signalEnv_ - frameAbs);
    const double duckScale = 0.24 + 0.76 * std::clamp(signalEnv_ * 6.5, 0.0, 1.0);

    const bool modActive = isPitchModActive() || (wow > 1.0e-4f || flutter > 1.0e-4f || drift > 1.0e-4f);
    double popImpulseThisFrame = 0.0;

    for (int ch = 0; ch < safeChannels; ++ch)
    {
        if (channelData[ch] == nullptr)
            continue;
        const size_t idx = static_cast<size_t>(ch);
        const float rawIn = sanitizeSample(channelData[ch][sampleIndex]);
        delayBuf_[idx][static_cast<size_t>(writePos_)] = rawIn;

        // Time-aligned dry reference prevents comb-filtering during active enable/disable crossfades.
        const double alignedDry = modActive
            ? static_cast<double>(delayBuf_[idx][static_cast<size_t>((writePos_ - baseDelaySamples_) & delayMask_)])
            : static_cast<double>(rawIn);
        dryFrame[idx] = alignedDry;

        double sig = alignedDry;
        if (modActive)
        {
            // Strictly in-phase across L & R like a real tape capstan (mono-tight center image).
            const double wowVal = std::sin(wowPhase_);
            const double flutterVal = 0.65 * std::sin(flutterPhaseA_)
                                    + 0.35 * std::sin(flutterPhaseB_);
            const double modOffsetSamples = (wowVal * wowDepthMs
                                           + flutterVal * flutterDepthMs
                                           + driftState_ * driftDepthMs) * 0.001 * sampleRate_;
            sig = readCubic(idx, baseDelaySamp + modOffsetSamples);
        }

        // Selectable vintage noise floor with signal-following breathing.
        if (noise > 1.0e-4f)
        {
            const double white = static_cast<double>(nextUniformBipolar(rngState_)) * 2.0;
            pinkState0_[idx] = 0.997 * pinkState0_[idx] + white * 0.029;
            pinkState1_[idx] = 0.985 * pinkState1_[idx] + white * 0.032;
            pinkState2_[idx] = 0.950 * pinkState2_[idx] + white * 0.048;
            const double pink = (pinkState0_[idx] + pinkState1_[idx] + pinkState2_[idx] + white * 0.08) * 0.5;

            crackleState_[idx] *= 0.86;
            double noiseSample = 0.0;

            switch (params_.noiseFlavor)
            {
                case NoiseFlavor::TapeHiss:
                {
                    noiseSample = noiseLP_[idx].processLowPass(pink * 1.15);
                    break;
                }
                case NoiseFlavor::VinylCrackle:
                {
                    const float r = nextUniformBipolar(rngState_);
                    const float thresh = 0.4994f - noise * 0.0012f;
                    if (r > thresh)
                    {
                        const double pop = static_cast<double>(r - thresh) * 650.0;
                        const double sign = (nextUniformBipolar(rngState_) >= 0.0f) ? 1.0 : -1.0;
                        crackleState_[idx] += sign * std::clamp(pop, 0.3, 3.2);
                        popImpulseThisFrame = std::max(popImpulseThisFrame, std::clamp(pop * 0.45, 0.2, 1.0));
                    }
                    const double shapedPop = crackleHP_[idx].processHighPass(crackleState_[idx]);
                    noiseSample = noiseLP_[idx].processLowPass(pink * 0.35 + shapedPop * 1.65);
                    break;
                }
                case NoiseFlavor::CrateDust:
                {
                    const float r = nextUniformBipolar(rngState_);
                    const float thresh = 0.4986f - noise * 0.0018f;
                    if (r > thresh)
                    {
                        const double pop = static_cast<double>(r - thresh) * 420.0;
                        const double sign = (nextUniformBipolar(rngState_) >= 0.0f) ? 1.0 : -1.0;
                        crackleState_[idx] += sign * std::clamp(pop, 0.15, 2.0);
                        popImpulseThisFrame = std::max(popImpulseThisFrame, std::clamp(pop * 0.35, 0.15, 0.85));
                    }
                    const double shapedPop = crackleHP_[idx].processHighPass(crackleState_[idx]);
                    noiseSample = noiseLP_[idx].processLowPass(pink * 0.82 + shapedPop * 1.15);
                    break;
                }
                case NoiseFlavor::AmpHum:
                {
                    const double hum = 0.62 * std::sin(humPhase_)
                                     + 0.26 * std::sin(humPhase_ * 2.0)
                                     + 0.12 * std::sin(humPhase_ * 3.0);
                    noiseSample = hum * 0.85 + noiseLP_[idx].processLowPass(pink * 0.32);
                    break;
                }
            }

            const double noiseGain = static_cast<double>(noise) * static_cast<double>(noise) * 0.042 * duckScale;
            sig += noiseSample * noiseGain;
        }

        outFrame[idx] = sig;
    }

    sparkleDecay_ = std::max(popImpulseThisFrame, sparkleDecay_ * 0.9965);
    dustSparkle_.store(static_cast<float>(sparkleDecay_), std::memory_order_relaxed);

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
} // namespace cratewarmer::dsp
