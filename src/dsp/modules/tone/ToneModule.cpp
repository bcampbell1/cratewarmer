#include "dsp/modules/tone/ToneModule.h"
#include "dsp/core/Safety.h"

#include <algorithm>
#include <cmath>

namespace cratewarmer::dsp
{
namespace
{
// Helper high-pass via 2-pole SVF (subtract LP + k*BP? Better: compute exact HP directly).
// Since TptSvf currently exposes processLowPass, implement clean 2-pole Butterworth HP
// via TPT 2nd-order difference from LP with Q=0.7071: note exact HP requires BP too.
// We'll use a gentle 2-pole cascaded TptOnePole in ToneModule for guaranteed artifact-free HPF.
} // namespace

void ToneModule::prepare(double sampleRate)
{
    sampleRate_ = std::max(1.0, sampleRate);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        hpf_[idx].prepare(sampleRate_);
        lpf_[idx].prepare(sampleRate_);
        lowShelf_[idx].prepare(sampleRate_);
        lowEmphBell_[idx].prepare(sampleRate_);
        midBell_[idx].prepare(sampleRate_);
        highShelf_[idx].prepare(sampleRate_);
        hfSoftFilter_[idx].prepare(sampleRate_);
    }

    lowDbSmooth_.prepare(sampleRate_, 0.015);
    midDbSmooth_.prepare(sampleRate_, 0.015);
    midHzSmooth_.prepare(sampleRate_, 0.015);
    highDbSmooth_.prepare(sampleRate_, 0.015);
    hpfSmooth_.prepare(sampleRate_, 0.015);
    lpfSmooth_.prepare(sampleRate_, 0.015);
    lpfResSmooth_.prepare(sampleRate_, 0.015);
    lowEmphSmooth_.prepare(sampleRate_, 0.015);
    hfSoftSmooth_.prepare(sampleRate_, 0.015);

    reset();
}

void ToneModule::reset() noexcept
{
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        hpf_[idx].reset();
        lpf_[idx].reset();
        lowShelf_[idx].reset();
        lowEmphBell_[idx].reset();
        midBell_[idx].reset();
        highShelf_[idx].reset();
        hfSoftFilter_[idx].reset();
    }

    lowDbSmooth_.setCurrentAndTargetValue(clampValue(params_.lowDb, -12.0f, 12.0f));
    midDbSmooth_.setCurrentAndTargetValue(clampValue(params_.midDb, -12.0f, 12.0f));
    midHzSmooth_.setCurrentAndTargetValue(clampValue(params_.midHz, 200.0f, 4500.0f));
    highDbSmooth_.setCurrentAndTargetValue(clampValue(params_.highDb, -12.0f, 12.0f));
    hpfSmooth_.setCurrentAndTargetValue(clampValue(params_.hpfHz, 20.0f, 2000.0f));
    lpfSmooth_.setCurrentAndTargetValue(clampValue(params_.lpfHz, 200.0f, 20000.0f));
    lpfResSmooth_.setCurrentAndTargetValue(clampValue(params_.lpfRes, 0.0f, 1.0f));
    lowEmphSmooth_.setCurrentAndTargetValue(clampValue(params_.lowEmph, 0.0f, 1.0f));
    hfSoftSmooth_.setCurrentAndTargetValue(clampValue(params_.hfSoften, 0.0f, 1.0f));
    updateCounter_ = 0;
    updateFilters();
}

void ToneModule::setParams(const ToneParams& params) noexcept
{
    params_ = params;
    lowDbSmooth_.setTargetValue(clampValue(params_.lowDb, -12.0f, 12.0f));
    midDbSmooth_.setTargetValue(clampValue(params_.midDb, -12.0f, 12.0f));
    midHzSmooth_.setTargetValue(clampValue(params_.midHz, 200.0f, 4500.0f));
    highDbSmooth_.setTargetValue(clampValue(params_.highDb, -12.0f, 12.0f));
    hpfSmooth_.setTargetValue(clampValue(params_.hpfHz, 20.0f, 2000.0f));
    lpfSmooth_.setTargetValue(clampValue(params_.lpfHz, 200.0f, 20000.0f));
    lpfResSmooth_.setTargetValue(clampValue(params_.lpfRes, 0.0f, 1.0f));
    lowEmphSmooth_.setTargetValue(clampValue(params_.lowEmph, 0.0f, 1.0f));
    hfSoftSmooth_.setTargetValue(clampValue(params_.hfSoften, 0.0f, 1.0f));
}

void ToneModule::updateFilters() noexcept
{
    const double lowDb = static_cast<double>(lowDbSmooth_.getCurrentValue());
    const double midDb = static_cast<double>(midDbSmooth_.getCurrentValue());
    const double midHz = std::clamp(static_cast<double>(midHzSmooth_.getCurrentValue()), 200.0, 4500.0);
    const double highDb = static_cast<double>(highDbSmooth_.getCurrentValue());
    const double hpfHz = static_cast<double>(hpfSmooth_.getCurrentValue());
    const double lpfHz = static_cast<double>(lpfSmooth_.getCurrentValue());
    const double lpfRes = static_cast<double>(lpfResSmooth_.getCurrentValue());
    const double lowEmph = static_cast<double>(lowEmphSmooth_.getCurrentValue());
    const double hfSoft = static_cast<double>(hfSoftSmooth_.getCurrentValue());

    // Musical quadratic taper: 0 -> Butterworth 0.707, 0.5 -> warm MPC bump ~2.1, 1.0 -> juicy Q ~6.2
    const double lpfQ = 0.7071067811865476 + (lpfRes * lpfRes) * 5.5;

    // HF softening sweeps smoothly from open (0.45 * Fs) down to silky 7.5 kHz.
    const double maxFc = 0.45 * sampleRate_;
    const double softCutoff = maxFc * std::pow(7500.0 / std::max(7500.0, maxFc), hfSoft);

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        const size_t idx = static_cast<size_t>(ch);
        hpf_[idx].setCutoffAndQ(hpfHz, 0.7071067811865476);
        lpf_[idx].setCutoffAndQ(lpfHz, lpfQ);
        lowShelf_[idx].setLowShelf(110.0, lowDb, 0.78);
        lowEmphBell_[idx].setPeakingEQ(65.0, 0.9, lowEmph * 4.5);
        midBell_[idx].setPeakingEQ(midHz, 0.90, midDb);
        highShelf_[idx].setHighShelf(6800.0, highDb, 0.78);
        hfSoftFilter_[idx].setCutoffHz(softCutoff);
    }
}

double ToneModule::applyFilterStage(size_t ch, double x) noexcept
{
    double y = x;
    if (hpfSmooth_.getCurrentValue() > 22.0f)
    {
        // Clean 2-pole Butterworth high-pass derived from TPT SVF (exact when using HP output).
        y = hpf_[ch].processHighPass(y);
    }
    if (lpfSmooth_.getCurrentValue() < 19950.0f)
        y = lpf_[ch].processLowPass(y);
    return y;
}

double ToneModule::applyEqStage(size_t ch, double x) noexcept
{
    double y = lowShelf_[ch].process(x);
    if (lowEmphSmooth_.getCurrentValue() > 0.001f)
        y = lowEmphBell_[ch].process(y);
    y = midBell_[ch].process(y);
    y = highShelf_[ch].process(y);
    if (hfSoftSmooth_.getCurrentValue() > 0.001f)
        y = hfSoftFilter_[ch].processLowPass(y);
    return y;
}

float ToneModule::processPre(int channel, float input) noexcept
{
    const float safeIn = sanitizeSample(input);
    if (!params_.enabled || params_.placement == TonePlacement::Post)
        return safeIn;

    if (channel == 0)
    {
        lowDbSmooth_.advance();
        midDbSmooth_.advance();
        midHzSmooth_.advance();
        highDbSmooth_.advance();
        hpfSmooth_.advance();
        lpfSmooth_.advance();
        lpfResSmooth_.advance();
        lowEmphSmooth_.advance();
        hfSoftSmooth_.advance();
        if ((updateCounter_++ & 7) == 0)
            updateFilters();
    }

    const size_t ch = static_cast<size_t>(std::clamp(channel, 0, kMaxChannels - 1));
    double y = applyFilterStage(ch, static_cast<double>(safeIn));
    if (params_.placement == TonePlacement::Pre)
        y = applyEqStage(ch, y);
    return sanitizeSample(static_cast<float>(y));
}

float ToneModule::processPost(int channel, float input) noexcept
{
    const float safeIn = sanitizeSample(input);
    if (!params_.enabled || params_.placement == TonePlacement::Pre)
        return safeIn;

    if (channel == 0)
    {
        lowDbSmooth_.advance();
        midDbSmooth_.advance();
        midHzSmooth_.advance();
        highDbSmooth_.advance();
        hpfSmooth_.advance();
        lpfSmooth_.advance();
        lpfResSmooth_.advance();
        lowEmphSmooth_.advance();
        hfSoftSmooth_.advance();
        if ((updateCounter_++ & 7) == 0)
            updateFilters();
    }

    const size_t ch = static_cast<size_t>(std::clamp(channel, 0, kMaxChannels - 1));
    double y = static_cast<double>(safeIn);
    if (params_.placement == TonePlacement::Post)
        y = applyFilterStage(ch, y);
    y = applyEqStage(ch, y);
    return sanitizeSample(static_cast<float>(y));
}
} // namespace cratewarmer::dsp
