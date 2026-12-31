#include "dsp/modules/post/GlobalPostStage.h"
#include "dsp/core/Quantizer.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>

namespace chonkbox::dsp
{
void GlobalPostStage::prepare(double sampleRate)
{
    sampleRate_ = std::max(1.0, sampleRate);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        weightBell_[idx].prepare(sampleRate_);
        tiltLow_[idx].prepare(sampleRate_);
        tiltHigh_[idx].prepare(sampleRate_);
        warmSoftLP_[idx].prepare(sampleRate_);
        dcBlockers_[idx].prepare(sampleRate_);
    }

    texSmooth_.prepare(sampleRate_, 0.015);
    warmSmooth_.prepare(sampleRate_, 0.015);
    crunchSmooth_.prepare(sampleRate_, 0.012);
    glitchSmooth_.prepare(sampleRate_, 0.012);
    weightSmooth_.prepare(sampleRate_, 0.015);
    toneSmooth_.prepare(sampleRate_, 0.015);

    reset();
}

void GlobalPostStage::reset() noexcept
{
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        weightBell_[idx].reset();
        tiltLow_[idx].reset();
        tiltHigh_[idx].reset();
        warmSoftLP_[idx].reset();
        dcBlockers_[idx].reset();
    }

    glitchHold_.fill(0.0f);
    glitchHoldRemaining_ = 0;
    glitchDropRemaining_ = 0;
    lastSeed_ = params_.seed;
    rngState_ = static_cast<uint64_t>(params_.seed) * 0x517cc1b727220a95ULL + 17ULL;

    texSmooth_.setCurrentAndTargetValue(clampValue(params_.texture, 0.0f, 1.0f));
    warmSmooth_.setCurrentAndTargetValue(clampValue(params_.warmth, 0.0f, 1.0f));
    crunchSmooth_.setCurrentAndTargetValue(clampValue(params_.crunch, 0.0f, 1.0f));
    glitchSmooth_.setCurrentAndTargetValue(clampValue(params_.glitch, 0.0f, 1.0f));
    weightSmooth_.setCurrentAndTargetValue(clampValue(params_.weight, 0.0f, 1.0f));
    toneSmooth_.setCurrentAndTargetValue(clampValue(params_.tone, 0.0f, 1.0f));
    filterCounter_ = 0;
    updateFilters();
}

void GlobalPostStage::setParams(const GlobalPostParams& params) noexcept
{
    if (params.seed != lastSeed_)
    {
        lastSeed_ = params.seed;
        rngState_ = static_cast<uint64_t>(params.seed) * 0x517cc1b727220a95ULL + 17ULL;
    }

    params_ = params;
    texSmooth_.setTargetValue(clampValue(params_.texture, 0.0f, 1.0f));
    warmSmooth_.setTargetValue(clampValue(params_.warmth, 0.0f, 1.0f));
    crunchSmooth_.setTargetValue(clampValue(params_.crunch, 0.0f, 1.0f));
    glitchSmooth_.setTargetValue(clampValue(params_.glitch, 0.0f, 1.0f));
    weightSmooth_.setTargetValue(clampValue(params_.weight, 0.0f, 1.0f));
    toneSmooth_.setTargetValue(clampValue(params_.tone, 0.0f, 1.0f));
}

void GlobalPostStage::updateFilters() noexcept
{
    const double weight = static_cast<double>(weightSmooth_.getCurrentValue());
    const double warm = static_cast<double>(warmSmooth_.getCurrentValue());
    const double texTilt = (static_cast<double>(texSmooth_.getCurrentValue()) - 0.5) * 2.0; // -1..+1
    const double toneTilt = (static_cast<double>(toneSmooth_.getCurrentValue()) - 0.5) * 2.0; // -1..+1

    const double weightDb = weight * 5.2;
    const double lowTiltDb = (-toneTilt * 4.5) + (-std::min(0.0, texTilt) * 2.0);
    const double highTiltDb = (toneTilt * 5.0) - (warm * 2.0);

    const double maxFc = 0.45 * sampleRate_;
    const double softAmount = std::clamp(warm * 0.72 + std::max(0.0, -texTilt) * 0.35, 0.0, 1.0);
    const double softCutoff = maxFc * std::pow(6800.0 / std::max(6800.0, maxFc), softAmount);

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        weightBell_[idx].setPeakingEQ(68.0, 0.92, weightDb);
        tiltLow_[idx].setLowShelf(220.0, lowTiltDb, 0.72);
        tiltHigh_[idx].setHighShelf(3200.0, highTiltDb, 0.72);
        warmSoftLP_[idx].setCutoffHz(softCutoff);
    }
}

void GlobalPostStage::processFrame(std::array<float, 2>& frame, int numChannels) noexcept
{
    const float tex = texSmooth_.getNextValue();
    const float warm = warmSmooth_.getNextValue();
    const float crunch = crunchSmooth_.getNextValue();
    const float glitch = glitchSmooth_.getNextValue();
    const float weight = weightSmooth_.getNextValue();
    const float tone = toneSmooth_.getNextValue();

    const bool isNeutral = (std::abs(tex - 0.5f) < 1.0e-4f)
                        && (warm < 1.0e-4f)
                        && (crunch < 1.0e-4f)
                        && (glitch < 1.0e-4f)
                        && (weight < 1.0e-4f)
                        && (std::abs(tone - 0.5f) < 1.0e-4f);
    if (isNeutral)
        return;

    if ((filterCounter_++ & 7) == 0)
        updateFilters();

    const double texSigned = (static_cast<double>(tex) - 0.5) * 2.0; // -1 (Warm) .. +1 (Grit)
    const double gritAmt = std::max(0.0, texSigned);

    // Zero-latency in-place GLITCH trigger logic (never delays or shifts beat timing!).
    const bool glitchActive = (glitch > 0.005f);
    if (glitchActive)
    {
        if (glitchHoldRemaining_ > 0)
            --glitchHoldRemaining_;
        if (glitchDropRemaining_ > 0)
            --glitchDropRemaining_;

        // Random trigger scaled gently by GLITCH (rare sparkle at low %, choppy weirdness at high %).
        const float triggerProb = glitch * glitch * 0.0022f;
        const float r = nextUniformBipolar(rngState_) + 0.5f; // [0, 1)
        if (glitchHoldRemaining_ == 0 && glitchDropRemaining_ == 0 && r < triggerProb)
        {
            const float kind = nextUniformBipolar(rngState_) + 0.5f;
            if (kind < 0.65f)
            {
                // Ultra-short zero-latency sample-hold freeze (1–18 ms max, snaps back straight to live audio!)
                const float ms = 1.0f + glitch * (nextUniformBipolar(rngState_) + 0.5f) * 16.0f;
                glitchHoldRemaining_ = std::max(2, static_cast<int>(sampleRate_ * ms * 0.001));
                glitchHold_[0] = frame[0];
                glitchHold_[1] = frame[1];
            }
            else
            {
                // Subtle micro-dropout / vinyl dust blip (1–10 ms)
                const float ms = 1.0f + glitch * (nextUniformBipolar(rngState_) + 0.5f) * 8.0f;
                glitchDropRemaining_ = std::max(2, static_cast<int>(sampleRate_ * ms * 0.001));
            }
        }
    }

    const double warmDrive = 1.0 + static_cast<double>(warm) * 2.0 + std::max(0.0, -texSigned) * 0.8;
    const double crunchDrive = 1.0 + static_cast<double>(crunch) * 4.5 + gritAmt * 2.4;

    for (int ch = 0; ch < std::min(numChannels, kMaxChannels); ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        double s = static_cast<double>(sanitizeSample(frame[idx]));

        // 1. Warmth (signal-gated even-harmonic bloom + gentle HF softening)
        if (warm > 1.0e-4f || texSigned < -1.0e-4)
        {
            const double bias = (static_cast<double>(warm) * 0.14) * std::tanh(std::abs(s) * 8.0);
            const double wSat = (std::tanh((s * warmDrive + bias) * 0.9) - std::tanh(bias * 0.9))
                              / std::max(0.8, std::tanh(warmDrive * 0.9));
            const double blend = std::clamp(static_cast<double>(warm) * 0.7 + std::max(0.0, -texSigned) * 0.35, 0.0, 1.0);
            s += blend * (wSat - s);
            s = warmSoftLP_[idx].processLowPass(s);
        }

        // 2. Crunch + Grit side of Texture (tight harmonic bite + light digital step edge)
        if (crunch > 1.0e-4f || gritAmt > 1.0e-4)
        {
            const double amt = std::clamp(static_cast<double>(crunch) + gritAmt * 0.55, 0.0, 1.0);
            const double bits = 16.0 - amt * 8.5; // 16 bit -> ~7.5 bit at full crunch
            const float q = quantizeLinear(static_cast<float>(s), static_cast<float>(bits),
                                           QuantizationMode::Classic, rngState_);
            const double driven = std::tanh(static_cast<double>(q) * crunchDrive)
                                / std::max(0.85, std::tanh(crunchDrive * 0.85));
            s += amt * 0.68 * (driven - s);
        }

        // 3. Glitch (strictly in-place: hold freeze, dropout, subtle bit-XOR sparkle)
        if (glitchActive)
        {
            double gSig = s;
            if (glitchHoldRemaining_ > 0)
            {
                gSig = static_cast<double>(glitchHold_[idx]);
            }
            else if (glitchDropRemaining_ > 0)
            {
                gSig = s * 0.18;
            }
            // Subtle digital bit-masking texture at higher glitch levels (in-place, zero drift).
            if (glitch > 0.20f)
            {
                const int16_t pcm = static_cast<int16_t>(std::clamp(gSig * 32767.0, -32767.0, 32767.0));
                const uint16_t maskAmt = static_cast<uint16_t>(static_cast<int>((glitch - 0.20f) * 8.0f));
                const uint16_t bitFlip = (maskAmt > 0) ? static_cast<uint16_t>(1U << std::min<unsigned>(maskAmt + 3U, 11U)) : 0U;
                const int16_t glitchedPcm = static_cast<int16_t>(pcm ^ (static_cast<int16_t>(bitFlip) * ((nextUniformBipolar(rngState_) > 0.42f) ? 1 : 0)));
                gSig = static_cast<double>(glitchedPcm) / 32767.0;
            }
            s += static_cast<double>(glitch) * 0.85 * (gSig - s);
        }

        // 4. Weight (punchy ~68 Hz bump) & Tone (smooth dark<->bright tilt)
        if (weight > 1.0e-4f)
            s = weightBell_[idx].process(s);
        if (std::abs(tone - 0.5f) > 1.0e-4f || std::abs(texSigned) > 1.0e-4)
            s = tiltHigh_[idx].process(tiltLow_[idx].process(s));

        frame[idx] = sanitizeSample(static_cast<float>(dcBlockers_[idx].process(s)));
    }
}
} // namespace chonkbox::dsp
