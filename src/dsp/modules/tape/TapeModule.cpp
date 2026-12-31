#include "dsp/modules/tape/TapeModule.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
namespace
{
// Safe Langevin function L(x) = coth(x) - 1/x with Taylor approximation near zero.
[[nodiscard]] inline double langevin(double x) noexcept
{
    const double absX = std::abs(x);
    if (absX < 1.0e-3)
        return x / 3.0;
    return (1.0 / std::tanh(x)) - (1.0 / x);
}

[[nodiscard]] inline double langevinDeriv(double x) noexcept
{
    const double absX = std::abs(x);
    if (absX < 1.0e-3)
        return 1.0 / 3.0;
    const double sinhX = std::sinh(x);
    if (!std::isfinite(sinhX) || std::abs(sinhX) > 1.0e12)
        return 1.0 / (x * x);
    return (1.0 / (x * x)) - (1.0 / (sinhX * sinhX));
}
} // namespace

void TapeModule::prepare(double sampleRate)
{
    sampleRate_ = std::max(1.0, sampleRate);
    osRate_ = sampleRate_ * 2.0;

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        headBump_[idx].prepare(sampleRate_);
        preEmph_[idx].prepare(sampleRate_);
        deEmph_[idx].prepare(sampleRate_);
        hfLoss_[idx].prepare(sampleRate_);
        dcBlockers_[idx].prepare(sampleRate_);
    }

    driveSmooth_.prepare(sampleRate_, 0.012);
    biasSmooth_.prepare(sampleRate_, 0.015);
    harmSmooth_.prepare(sampleRate_, 0.012);
    lowEmphSmooth_.prepare(sampleRate_, 0.015);
    highEmphSmooth_.prepare(sampleRate_, 0.015);
    compSmooth_.prepare(sampleRate_, 0.012);
    mixSmooth_.prepare(sampleRate_, 0.008);
    activeSmooth_.prepare(sampleRate_, 0.005);

    reset();
}

void TapeModule::reset() noexcept
{
    compEnv_.fill(0.0);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        oversamplers_[idx].reset();
        dryOversamplers_[idx].reset();
        hyst_[idx].reset();
        headBump_[idx].reset();
        preEmph_[idx].reset();
        deEmph_[idx].reset();
        hfLoss_[idx].reset();
        dcBlockers_[idx].reset();
    }

    driveSmooth_.setCurrentAndTargetValue(clampValue(params_.drive, 0.0f, 1.0f));
    biasSmooth_.setCurrentAndTargetValue(clampValue(params_.bias, 0.0f, 1.0f));
    harmSmooth_.setCurrentAndTargetValue(clampValue(params_.harmonics, 0.0f, 1.0f));
    lowEmphSmooth_.setCurrentAndTargetValue(clampValue(params_.lowEmph, 0.0f, 1.0f));
    highEmphSmooth_.setCurrentAndTargetValue(clampValue(params_.highEmph, 0.0f, 1.0f));
    compSmooth_.setCurrentAndTargetValue(clampValue(params_.comp, 0.0f, 1.0f));
    mixSmooth_.setCurrentAndTargetValue(clampValue(params_.mix, 0.0f, 1.0f));
    activeSmooth_.setCurrentAndTargetValue(params_.enabled ? 1.0f : 0.0f);
    filterUpdateCounter_ = 0;
    updateToneFilters();
}

void TapeModule::setParams(const TapeParams& params) noexcept
{
    params_ = params;
    driveSmooth_.setTargetValue(clampValue(params_.drive, 0.0f, 1.0f));
    biasSmooth_.setTargetValue(clampValue(params_.bias, 0.0f, 1.0f));
    harmSmooth_.setTargetValue(clampValue(params_.harmonics, 0.0f, 1.0f));
    lowEmphSmooth_.setTargetValue(clampValue(params_.lowEmph, 0.0f, 1.0f));
    highEmphSmooth_.setTargetValue(clampValue(params_.highEmph, 0.0f, 1.0f));
    compSmooth_.setTargetValue(clampValue(params_.comp, 0.0f, 1.0f));
    mixSmooth_.setTargetValue(clampValue(params_.mix, 0.0f, 1.0f));
    activeSmooth_.setTargetValue(params_.enabled ? 1.0f : 0.0f);
}

void TapeModule::updateToneFilters() noexcept
{
    double bumpHz = 72.0;
    double baseLossHz = 16500.0;
    double speedBumpScale = 1.0;

    switch (params_.speed)
    {
        case TapeSpeed::Ips7_5:
            bumpHz = 52.0;
            baseLossHz = 12200.0;
            speedBumpScale = 1.25;
            break;
        case TapeSpeed::Ips15:
            bumpHz = 72.0;
            baseLossHz = 18500.0;
            speedBumpScale = 1.0;
            break;
        case TapeSpeed::Ips30:
            bumpHz = 96.0;
            baseLossHz = 22000.0;
            speedBumpScale = 0.72;
            break;
    }

    double personalityBump = 0.0;
    double personalityLossScale = 1.0;
    switch (params_.personality)
    {
        case TapePersonality::Studio:
            personalityBump = 0.75;
            personalityLossScale = 1.22;
            break;
        case TapePersonality::Vintage:
            personalityBump = 1.0;
            personalityLossScale = 1.0;
            break;
        case TapePersonality::Saturated:
            personalityBump = 1.28;
            personalityLossScale = 0.80;
            break;
    }

    const double lowEmph = static_cast<double>(lowEmphSmooth_.getCurrentValue());
    const double highEmph = static_cast<double>(highEmphSmooth_.getCurrentValue());
    const double bias = static_cast<double>(biasSmooth_.getCurrentValue());

    const double bumpGainDb = lowEmph * 4.8 * speedBumpScale * personalityBump;
    const double biasDarken = 1.0 - (bias - 0.5) * 0.28;
    const double highScale = 0.62 + highEmph * 0.88;
    const double lossHz = std::clamp(baseLossHz * personalityLossScale * biasDarken * highScale,
                                     4600.0, 0.45 * sampleRate_);

    // Subtle pre/de-emphasis around 3.2 kHz for authentic tape HF saturation character.
    // Studio stays open & airy, Vintage adds balanced warmth, Saturated rolls highs off warmest.
    const double emphDb = (params_.personality == TapePersonality::Saturated) ? 4.2
                        : (params_.personality == TapePersonality::Vintage)   ? 3.0
                                                                              : 1.8;
    const double sheenDb = (params_.personality == TapePersonality::Studio)    ? 0.65
                         : (params_.personality == TapePersonality::Vintage)   ? 0.25
                                                                               : -0.35;

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        headBump_[idx].setPeakingEQ(bumpHz, 1.35, bumpGainDb);
        preEmph_[idx].setHighShelf(3200.0, emphDb, 0.7);
        deEmph_[idx].setHighShelf(3200.0, -emphDb + sheenDb + (highEmph - 0.5) * 4.0, 0.7);
        hfLoss_[idx].setCutoffHz(lossHz);
    }
}

double TapeModule::processHysteresis(size_t ch, double H, double k, double c,
                                     double alpha, double M_s, double biasOffset) noexcept
{
    auto& st = hyst_[ch];
    const double hIn = std::clamp(H + biasOffset, -12.0, 12.0);
    const double dH = hIn - st.H_prev;

    // Bounded Jiles-Atherton-inspired RK2 midpoint step with graceful saturation fallback.
    auto deriv = [&](double mCur, double hCur, double dh) noexcept -> double {
        const double Q = std::clamp((hCur + alpha * mCur) / std::max(1.0e-3, M_s), -20.0, 20.0);
        const double M_an = M_s * langevin(Q);
        const double dMan = langevinDeriv(Q);
        const double delta = (dh >= 0.0) ? 1.0 : -1.0;
        const double diff = M_an - mCur;
        const double denom = (1.0 - c) * (delta * k - alpha * diff);
        const double dM_irr = (std::abs(denom) > 1.0e-4) ? (diff / denom) : 0.0;
        const double raw = (1.0 - c) * dM_irr + c * dMan;
        return std::clamp(raw, -4.0, 4.0) * dh;
    };

    const double k1 = deriv(st.M, st.H_prev, dH);
    const double mMid = std::clamp(st.M + 0.5 * k1, -M_s * 1.5, M_s * 1.5);
    const double hMid = 0.5 * (st.H_prev + hIn);
    const double k2 = deriv(mMid, hMid, dH);

    double mNew = st.M + 0.5 * (k1 + k2);
    // Soft memory bleed prevents DC latch-up on extreme impulses while retaining magnetic loop shape.
    mNew *= 0.9992;
    mNew = std::clamp(mNew, -M_s * 1.3, M_s * 1.3);
    if (!std::isfinite(mNew))
        mNew = 0.0;

    st.M = mNew;
    st.H_prev = hIn;
    st.dM_prev = k2;

    // Blend magnetic hysteresis memory smoothly with static Langevin soft-clip for rock-solid response.
    const double cleanSat = std::tanh(hIn * 0.95) - std::tanh(biasOffset * 0.95);
    const double hystNorm = mNew / std::max(0.25, M_s);
    return 0.62 * hystNorm + 0.38 * cleanSat;
}

float TapeModule::processSample(int channel, float input) noexcept
{
    const float safeIn = sanitizeSample(input);
    if (channel == 0)
    {
        driveSmooth_.advance();
        biasSmooth_.advance();
        harmSmooth_.advance();
        lowEmphSmooth_.advance();
        highEmphSmooth_.advance();
        compSmooth_.advance();
        mixSmooth_.advance();
        activeSmooth_.advance();
        if ((filterUpdateCounter_++ & 7) == 0)
            updateToneFilters();
    }

    const float active = activeSmooth_.getCurrentValue();
    const float mix = mixSmooth_.getCurrentValue();
    if (active <= 1.0e-5f || mix <= 1.0e-5f)
        return safeIn;

    const size_t ch = static_cast<size_t>(std::clamp(channel, 0, kMaxChannels - 1));
    const double drive01 = static_cast<double>(driveSmooth_.getCurrentValue());
    const double bias01 = static_cast<double>(biasSmooth_.getCurrentValue());
    const double harm01 = static_cast<double>(harmSmooth_.getCurrentValue());
    const double comp01 = static_cast<double>(compSmooth_.getCurrentValue());

    // Personality-voiced magnetic parameters.
    double driveMult = 1.0;
    double satBase = 0.55;
    switch (params_.personality)
    {
        case TapePersonality::Studio:
            driveMult = 0.72;
            satBase = 0.35;
            break;
        case TapePersonality::Vintage:
            driveMult = 1.0;
            satBase = 0.58;
            break;
        case TapePersonality::Saturated:
            driveMult = 1.48;
            satBase = 0.85;
            break;
    }

    // Pre-emphasis + head bump + true analog input drive gain (-6.0 dB .. +24.0 dB, 0.20 = 0.0 dB nominal).
    const double pre = preEmph_[ch].process(headBump_[ch].process(static_cast<double>(safeIn)));
    const double driveDb = -6.0 + drive01 * 30.0;
    const double driveGainLin = std::pow(10.0, driveDb / 20.0);
    // Gentle soft-scaled input push so -6 dB under-drives cleanly, 0 dB is sweet studio tape, +24 dB slams tape!
    const double inputGain = (0.5 + 0.5 * std::min(driveGainLin, 1.0) + std::max(0.0, driveGainLin - 1.0) * 0.28) * driveMult;
    const double H_in = pre * inputGain;

    // Hysteresis physics parameters controlled by BIAS & HARMONICS.
    const double k = 0.35 + (1.0 - bias01) * 0.45; // Lower bias -> wider loop / grittier harmonics
    const double c = 0.12 + bias01 * 0.48;         // Higher bias -> more linear reversible magnetization
    const double alpha = 1.2e-3 + (1.0 - bias01) * 2.0e-3;
    const double M_s = 1.05 + (1.0 - satBase) * 0.45;
    // Gate DC asymmetry smoothly at absolute silence so idle tracks stay dead quiet (no DC step thump).
    const double biasOffset = harm01 * 0.18 * std::tanh(std::abs(H_in) * 8.0);

    double up0 = 0.0, up1 = 0.0;
    oversamplers_[ch].upsample(H_in, up0, up1);
    const double y0 = processHysteresis(ch, up0, k, c, alpha, M_s, biasOffset);
    const double y1 = processHysteresis(ch, up1, k, c, alpha, M_s, biasOffset);
    double wet = oversamplers_[ch].downsample(y0, y1);

    // Musical output compensation so 0.0 dB nominal drive sits right at unity without clipping when pushed.
    const double compGain = 1.0 / std::max(0.48, 0.68 + (inputGain - 0.68) * 0.50);
    wet *= compGain;

    // Tape dynamic flux compression (soft program-dependent leveling).
    const double absW = std::abs(wet);
    double& env = compEnv_[ch];
    const double cAtt = std::exp(-1.0 / (sampleRate_ * 0.008));
    const double cRel = std::exp(-1.0 / (sampleRate_ * 0.110));
    const double eCoeff = (absW > env) ? cAtt : cRel;
    env = absW + eCoeff * (env - absW);

    if (comp01 > 1.0e-4)
    {
        const double over = std::max(0.0, env - 0.32);
        const double gr = 1.0 / (1.0 + over * (2.6 * comp01 * driveMult));
        wet *= gr * (1.0 + 0.18 * comp01);
    }

    double dry0 = 0.0, dry1 = 0.0;
    dryOversamplers_[ch].upsample(static_cast<double>(safeIn), dry0, dry1);
    const double dryAligned = dryOversamplers_[ch].downsample(dry0, dry1);

    // De-emphasis + HF spacing loss + DC blocker.
    wet = dcBlockers_[ch].process(hfLoss_[ch].processLowPass(deEmph_[ch].process(wet)));

    const double mixed = dryAligned + static_cast<double>(mix) * (wet - dryAligned);
    const double out = dryAligned + static_cast<double>(active) * (mixed - dryAligned);
    return sanitizeSample(static_cast<float>(out));
}
} // namespace cratewarmer::dsp
