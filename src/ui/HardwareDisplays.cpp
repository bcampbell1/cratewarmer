#include "ui/HardwareDisplays.h"
#include "ui/CratewarmerLookAndFeel.h"

#include <cmath>

namespace cratewarmer::ui
{
namespace
{
void drawCrtScanlines(juce::Graphics& g, juce::Rectangle<float> b)
{
    g.setColour(juce::Colour(0x16000000));
    for (float y = b.getY() + 2.0f; y < b.getBottom() - 1.0f; y += 3.0f)
        g.drawHorizontalLine(static_cast<int>(y), b.getX() + 1.0f, b.getRight() - 1.0f);
}
} // namespace

// ============================================================================
// VuMeterComponent
// ============================================================================
VuMeterComponent::VuMeterComponent(juce::String channelLabel)
    : channelLabel_(std::move(channelLabel)) {}

void VuMeterComponent::setLevel(float linearLevel)
{
    const float db = (linearLevel > 1.0e-5f) ? (20.0f * std::log10(linearLevel)) : -60.0f;
    const float target = juce::jlimit(0.0f, 1.0f, (db + 23.0f) / 26.0f);
    needlePos_ += (target - needlePos_) * 0.30f;
    repaint();
}

void VuMeterComponent::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(juce::Colour(0xff090b0a));
    g.fillRoundedRectangle(b, 4.0f);

    const auto face = b.reduced(2.5f);
    juce::ColourGradient bg(Palette::kVuFaceLight, face.getCentreX(), face.getY() + 6.0f,
                            Palette::kVuFaceEdge, face.getCentreX(), face.getBottom(), true);
    g.setGradientFill(bg);
    g.fillRoundedRectangle(face, 2.5f);

    const float cx = face.getCentreX();
    const float cy = face.getBottom() + face.getHeight() * 0.44f;
    const float r = face.getHeight() * 1.12f;
    constexpr float aStart = -0.78f;
    constexpr float aEnd = 0.78f;

    juce::Path arcNorm, arcRed;
    const float aZero = aStart + 0.78f * (aEnd - aStart);
    arcNorm.addCentredArc(cx, cy, r, r, 0.0f, aStart, aZero, true);
    arcRed.addCentredArc(cx, cy, r, r, 0.0f, aZero, aEnd, true);

    g.setColour(juce::Colour(0xff1e281f));
    g.strokePath(arcNorm, juce::PathStrokeType(1.3f));
    g.setColour(Palette::kWarnRed);
    g.strokePath(arcRed, juce::PathStrokeType(2.2f));

    struct Tick { float pos; const char* txt; bool red; };
    const Tick ticks[] = {
        { 0.08f, "-20", false }, { 0.28f, "-10", false }, { 0.42f, "-7", false },
        { 0.54f, "-5", false },  { 0.66f, "-3", false },  { 0.78f, "0", false },
        { 0.94f, "+3", true }
    };
    g.setFont(makeRetroFont(7.0f, true));
    for (const auto& t : ticks)
    {
        const float a = aStart + t.pos * (aEnd - aStart);
        g.setColour(t.red ? Palette::kWarnRed : juce::Colour(0xff1e281f));
        g.drawLine(cx + std::sin(a) * (r + 1.0f), cy - std::cos(a) * (r + 1.0f),
                   cx + std::sin(a) * (r - 4.0f), cy - std::cos(a) * (r - 4.0f), 1.0f);
        g.drawText(t.txt, static_cast<int>(cx + std::sin(a) * (r - 11.5f) - 10),
                   static_cast<int>(cy - std::cos(a) * (r - 11.5f) - 4), 20, 9,
                   juce::Justification::centred, false);
    }

    g.setColour(juce::Colour(0xff1c261e));
    g.setFont(makeRetroFont(8.5f, true));
    g.drawText(channelLabel_, face.toNearestInt().withTrimmedTop(3), juce::Justification::centredTop, false);
    g.setFont(makeRetroFont(10.0f, true));
    g.drawText("VU", face.toNearestInt().withTrimmedBottom(6), juce::Justification::centredBottom, false);

    const float needleAngle = aStart + needlePos_ * (aEnd - aStart);
    const float nx = cx + std::sin(needleAngle) * (r + 3.0f);
    const float ny = cy - std::cos(needleAngle) * (r + 3.0f);
    g.setColour(juce::Colour(0x45000000));
    g.drawLine(cx + 1.2f, cy, nx + 1.2f, ny, 1.8f);
    g.setColour(juce::Colour(0xff141915));
    g.drawLine(cx, cy, nx, ny, 1.4f);

    juce::ColourGradient glass(juce::Colour(0x22ffffff), face.getX(), face.getY(),
                               juce::Colours::transparentWhite, face.getX(), face.getCentreY(), false);
    g.setGradientFill(glass);
    g.fillRoundedRectangle(face, 2.5f);
}

// ============================================================================
// LedBarMeterComponent (Stereo RMS + Peak + Peak-Hold + Clip LED)
// ============================================================================
void LedBarMeterComponent::setLevels(float peakL, float peakR, float rmsL, float rmsR, float clipAmount)
{
    peakL_ = juce::jlimit(0.0f, 1.5f, peakL);
    peakR_ = juce::jlimit(0.0f, 1.5f, peakR);
    rmsL_ = juce::jlimit(0.0f, 1.5f, rmsL);
    rmsR_ = juce::jlimit(0.0f, 1.5f, rmsR);
    clipAmt_ = juce::jlimit(0.0f, 1.0f, clipAmount);

    if (peakL_ >= holdL_)
    {
        holdL_ = peakL_;
        holdTimerL_ = 48; // ~1.6 s at 30 Hz
    }
    else if (holdTimerL_ > 0)
    {
        --holdTimerL_;
    }
    else
    {
        holdL_ *= 0.92f;
    }

    if (peakR_ >= holdR_)
    {
        holdR_ = peakR_;
        holdTimerR_ = 48;
    }
    else if (holdTimerR_ > 0)
    {
        --holdTimerR_;
    }
    else
    {
        holdR_ *= 0.92f;
    }

    if (peakL_ >= 0.985f || peakR_ >= 0.985f || clipAmt_ > 0.12f)
        clipLatched_ = true;

    repaint();
}

void LedBarMeterComponent::resetHold()
{
    holdL_ = peakL_;
    holdR_ = peakR_;
    holdTimerL_ = 0;
    holdTimerR_ = 0;
    clipLatched_ = false;
    repaint();
}

void LedBarMeterComponent::mouseDown(const juce::MouseEvent&)
{
    resetHold();
    if (onResetClicked)
        onResetClicked();
}

void LedBarMeterComponent::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(juce::Colour(0xff0a0e0b));
    g.fillRoundedRectangle(b, 3.0f);
    g.setColour(Palette::kPanelBevelLight.withAlpha(0.5f));
    g.drawRoundedRectangle(b, 3.0f, 0.8f);

    // Top CLIP LED cap
    const auto clipRect = juce::Rectangle<float>(b.getX() + 3.0f, b.getY() + 3.0f, b.getWidth() - 6.0f, 7.0f);
    const bool clipHot = clipLatched_ || (clipAmt_ > 0.06f);
    g.setColour(clipHot ? Palette::kWarnRed : Palette::kWarnRed.withAlpha(0.14f));
    g.fillRoundedRectangle(clipRect, 1.5f);
    if (clipHot)
    {
        g.setColour(Palette::kIvory);
        g.setFont(makeRetroFont(6.5f, true));
        g.drawText("CLIP", clipRect.toNearestInt(), juce::Justification::centred, false);
    }

    // Meter bar region (between CLIP cap and bottom L/R labels)
    const float barTop = clipRect.getBottom() + 3.0f;
    const float barBottom = b.getBottom() - 12.0f;
    const float barH = std::max(10.0f, barBottom - barTop);

    constexpr int numSegs = 14;
    const float colW = (b.getWidth() - 11.0f) * 0.5f;
    const float segGap = 1.4f;
    const float segH = (barH - segGap * (numSegs - 1)) / numSegs;

    auto toNorm = [](float lin) -> float {
        const float db = (lin > 1.0e-5f) ? (20.0f * std::log10(lin)) : -60.0f;
        return juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f); // -48..0 dBFS
    };

    auto drawCol = [&](float x, float peak, float rms, float hold) {
        const int rmsLit = static_cast<int>(std::lround(toNorm(rms) * numSegs));
        const int peakLit = static_cast<int>(std::lround(toNorm(peak) * numSegs));
        const int holdSeg = (hold > 1.0e-4f)
                          ? juce::jlimit(0, numSegs - 1, static_cast<int>(std::floor(toNorm(hold) * (numSegs - 0.01f))))
                          : -1;

        for (int i = 0; i < numSegs; ++i)
        {
            const float y = barBottom - segH - static_cast<float>(i) * (segH + segGap);
            const juce::Colour onCol = (i >= 12) ? Palette::kWarnRed
                                     : (i >= 9)  ? Palette::kLedAmber
                                                 : Palette::kPhosphor;

            if (i < rmsLit)
                g.setColour(onCol); // Solid bright = RMS loudness body
            else if (i < peakLit)
                g.setColour(onCol.withAlpha(0.45f)); // Translucent = instantaneous Peak above RMS
            else
                g.setColour(onCol.withAlpha(0.10f));

            g.fillRoundedRectangle(x, y, colW, segH, 1.0f);

            if (i == holdSeg)
            {
                g.setColour(i >= 12 ? Palette::kWarnRed : Palette::kIvory);
                g.fillRect(x, y, colW, 1.6f);
            }
        }
    };

    const float xL = b.getX() + 3.5f;
    const float xR = b.getRight() - 3.5f - colW;
    drawCol(xL, peakL_, rmsL_, holdL_);
    drawCol(xR, peakR_, rmsR_, holdR_);

    // Subtle L / R labels at bottom
    g.setColour(Palette::kIvoryMuted);
    g.setFont(makeRetroFont(7.2f, true));
    g.drawText("L", static_cast<int>(xL), static_cast<int>(barBottom + 1.0f), static_cast<int>(colW), 10,
               juce::Justification::centred, false);
    g.drawText("R", static_cast<int>(xR), static_cast<int>(barBottom + 1.0f), static_cast<int>(colW), 10,
               juce::Justification::centred, false);
}

// ============================================================================
// OutputTelemetryDisplay (CRT Digital PEAK / RMS / CREST / AUTO-GAIN Strip)
// ============================================================================
void OutputTelemetryDisplay::setTelemetry(float peakLinear,
                                          float rmsLinear,
                                          float autoGainDb,
                                          float clipAmount,
                                          bool autoGainOn,
                                          bool softClipOn)
{
    peakInstDb_ = (peakLinear > 1.0e-5f) ? (20.0f * std::log10(peakLinear)) : -60.0f;
    rmsDb_ = (rmsLinear > 1.0e-5f) ? (20.0f * std::log10(rmsLinear)) : -60.0f;
    autoGainDb_ = autoGainDb;
    clipAmt_ = clipAmount;
    autoGainOn_ = autoGainOn;
    softClipOn_ = softClipOn;

    if (peakInstDb_ >= peakHoldDb_)
    {
        peakHoldDb_ = peakInstDb_;
        peakHoldTimer_ = 60; // ~2.0 s hold at 30 Hz
    }
    else if (peakHoldTimer_ > 0)
    {
        --peakHoldTimer_;
    }
    else
    {
        peakHoldDb_ = std::max(peakInstDb_, peakHoldDb_ - 0.65f);
    }

    if (peakInstDb_ >= -0.25f || clipAmt_ > 0.12f)
        clipLatched_ = true;

    repaint();
}

void OutputTelemetryDisplay::resetHold()
{
    peakHoldDb_ = peakInstDb_;
    peakHoldTimer_ = 0;
    clipLatched_ = false;
    repaint();
}

void OutputTelemetryDisplay::mouseDown(const juce::MouseEvent&)
{
    resetHold();
    if (onResetClicked)
        onResetClicked();
}

void OutputTelemetryDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(Palette::kLcdBg);
    g.fillRoundedRectangle(b, 3.0f);
    drawCrtScanlines(g, b);
    g.setColour(clipLatched_ ? Palette::kWarnRed.withAlpha(0.85f) : Palette::kPhosphorDim.withAlpha(0.75f));
    g.drawRoundedRectangle(b, 3.0f, 0.9f);

    const auto formatDb = [](float db) -> juce::String {
        if (db <= -59.0f)
            return "-inf";
        return (db >= 0.0f ? "+" : "") + juce::String(db, 1);
    };

    const int x = static_cast<int>(b.getX()) + 7;
    const int halfW = (static_cast<int>(b.getWidth()) - 14) / 2;
    const int y0 = static_cast<int>(b.getY()) + 2;
    const int y1 = y0 + 13;

    g.setFont(makeRetroFont(8.4f, true));

    // Row 1 Left: PEAK (hold)
    const bool hotPeak = peakHoldDb_ >= -0.6f;
    g.setColour(hotPeak ? Palette::kWarnRed : Palette::kIvory);
    g.drawText("PK " + formatDb(peakHoldDb_) + " dB", x, y0, halfW, 13, juce::Justification::centredLeft, false);

    // Row 1 Right: RMS loudness
    g.setColour(Palette::kPhosphorBright);
    g.drawText("RMS " + formatDb(rmsDb_) + " dB", x + halfW, y0, halfW, 13, juce::Justification::centredRight, false);

    // Row 2 Left: CREST factor (Peak - RMS punch)
    const bool hasSig = (rmsDb_ > -52.0f && peakInstDb_ > -52.0f);
    const float crestDb = hasSig ? juce::jlimit(0.0f, 36.0f, peakInstDb_ - rmsDb_) : 0.0f;
    g.setColour(Palette::kIvoryMuted);
    g.drawText(hasSig ? ("CREST " + juce::String(crestDb, 1) + " dB") : "CREST --.- dB",
               x, y1, halfW + 4, 13, juce::Justification::centredLeft, false);

    // Row 2 Right: Soft-Clip activity or live Auto-Gain trim
    if (clipAmt_ > 0.06f && softClipOn_)
    {
        g.setColour(Palette::kLedAmber);
        g.drawText("SOFT CEIL", x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
    }
    else if (autoGainOn_)
    {
        const juce::String agTxt = "AUTO " + juce::String(autoGainDb_ >= 0.0f ? "+" : "") + juce::String(autoGainDb_, 1) + "dB";
        g.setColour(std::abs(autoGainDb_) > 0.3f ? Palette::kPhosphor : Palette::kIvoryMuted);
        g.drawText(agTxt, x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
    }
    else
    {
        g.setColour(Palette::kIvoryDim);
        g.drawText("AUTO OFF", x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
    }
}

// ============================================================================
// GrArcMeterComponent
// ============================================================================
void GrArcMeterComponent::setState(float grDb, bool enabled)
{
    grDb_ += (juce::jlimit(0.0f, 20.0f, enabled ? grDb : 0.0f) - grDb_) * 0.35f;
    enabled_ = enabled;
    repaint();
}

void GrArcMeterComponent::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff090c0a));
    g.fillRoundedRectangle(b, 4.0f);

    const auto face = b.reduced(2.0f);
    if (enabled_)
    {
        juce::ColourGradient bg(Palette::kVuFaceLight, face.getCentreX(), face.getY() + 6.0f,
                                Palette::kVuFaceEdge, face.getCentreX(), face.getBottom(), true);
        g.setGradientFill(bg);
    }
    else
    {
        g.setColour(juce::Colour(0xff18201b));
    }
    g.fillRoundedRectangle(face, 2.5f);

    const float cx = face.getCentreX();
    const float cy = face.getBottom() + face.getHeight() * 0.42f;
    const float r = face.getHeight() * 1.12f;
    constexpr float aStart = -0.78f;
    constexpr float aEnd = 0.78f;

    const auto ink = enabled_ ? juce::Colour(0xff1b251c) : Palette::kPhosphorDim.withAlpha(0.55f);
    juce::Path arc;
    arc.addCentredArc(cx, cy, r, r, 0.0f, aStart, aEnd, true);
    g.setColour(ink);
    g.strokePath(arc, juce::PathStrokeType(1.3f));

    const float labelsPos[] = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    const char* labelsTxt[] = { "0", "4", "8", "12", "20" };
    g.setFont(makeRetroFont(7.0f, true));
    for (int i = 0; i < 5; ++i)
    {
        const float a = aStart + labelsPos[i] * (aEnd - aStart);
        g.drawText(labelsTxt[i], static_cast<int>(cx + std::sin(a) * (r - 11.0f) - 9),
                   static_cast<int>(cy - std::cos(a) * (r - 11.0f) - 4), 18, 9,
                   juce::Justification::centred, false);
    }

    g.setFont(makeRetroFont(9.5f, true));
    g.drawText("GR dB", face.toNearestInt().withTrimmedBottom(6), juce::Justification::centredBottom, false);

    // 0 dB on left, 20 dB on right (clean intuitive reading matching mockup).
    const float pos = grDb_ / 20.0f;
    const float a = aStart + pos * (aEnd - aStart);
    g.setColour(enabled_ ? juce::Colour(0xff141915) : Palette::kPhosphorDim);
    g.drawLine(cx, cy, cx + std::sin(a) * (r + 2.0f), cy - std::cos(a) * (r + 2.0f), 1.5f);
}

// ============================================================================
// TapeReelDisplay
// ============================================================================
void TapeReelDisplay::advance(bool running, float speedFactor, bool enabled)
{
    const bool changed = (enabled_ != enabled);
    enabled_ = enabled;
    if (running && enabled)
    {
        angle_ += 0.016f * speedFactor;
        if (angle_ > juce::MathConstants<float>::twoPi)
            angle_ -= juce::MathConstants<float>::twoPi;
        repaint();
    }
    else if (changed)
    {
        repaint();
    }
}

void TapeReelDisplay::drawReel(juce::Graphics& g, float cx, float cy, float radius) const
{
    g.setColour(juce::Colour(0xff161a17));
    g.fillEllipse(cx - radius * 0.90f, cy - radius * 0.90f, radius * 1.8f, radius * 1.8f);

    const auto hiCol = enabled_ ? juce::Colour(0xff9aa59c) : juce::Colour(0xff424944);
    const auto loCol = enabled_ ? juce::Colour(0xff383f3a) : juce::Colour(0xff1c201d);
    juce::ColourGradient rim(hiCol, cx - radius * 0.6f, cy - radius * 0.6f,
                             loCol, cx + radius * 0.6f, cy + radius * 0.6f, true);
    g.setGradientFill(rim);
    g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    g.setColour(juce::Colour(0xff0f1310));
    for (int i = 0; i < 3; ++i)
    {
        const float a = angle_ + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 3.0f);
        juce::Path slot;
        slot.addCentredArc(cx, cy, radius * 0.62f, radius * 0.62f, 0.0f, a - 0.55f, a + 0.55f, true);
        g.strokePath(slot, juce::PathStrokeType(radius * 0.34f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour(juce::Colour(0xff1a1f1c));
    g.fillEllipse(cx - radius * 0.24f, cy - radius * 0.24f, radius * 0.48f, radius * 0.48f);
    g.setColour(enabled_ ? Palette::kPhosphor.withAlpha(0.75f) : Palette::kPhosphorDim.withAlpha(0.35f));
    g.drawEllipse(cx - radius * 0.16f, cy - radius * 0.16f, radius * 0.32f, radius * 0.32f, 1.0f);
}

void TapeReelDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff0c100d));
    g.fillRoundedRectangle(b, 4.0f);

    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(b.reduced(1.0f), 3.5f);
        g.reduceClipRegion(clip);

        const float r = b.getHeight() * 0.66f;
        const float cy = b.getCentreY() + 8.0f;
        drawReel(g, b.getX() + b.getWidth() * 0.28f, cy, r);
        drawReel(g, b.getX() + b.getWidth() * 0.72f, cy, r);
    }

    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// SamplerLcdDisplay
// ============================================================================
void SamplerLcdDisplay::setState(const juce::String& modelName, float bits, float rateKhz, bool enabled)
{
    if (modelName_ == modelName && std::abs(bits_ - bits) < 0.05f &&
        std::abs(rateKhz_ - rateKhz) < 0.05f && enabled_ == enabled)
        return;
    modelName_ = modelName;
    bits_ = bits;
    rateKhz_ = rateKhz;
    enabled_ = enabled;
    repaint();
}

void SamplerLcdDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(enabled_ ? Palette::kLcdBg : juce::Colour(0xff0e110f));
    g.fillRoundedRectangle(b, 4.0f);

    const auto col = enabled_ ? Palette::kPhosphor : Palette::kPhosphorDim.withAlpha(0.35f);
    g.setColour(col);
    g.setFont(makeRetroFont(12.5f, true));
    g.drawText(modelName_, b.toNearestInt().withTrimmedTop(4).withHeight(18),
               juce::Justification::centred, false);

    const float wy = b.getY() + 26.0f;
    const float wh = b.getHeight() - 32.0f;
    const float midY = wy + wh * 0.5f;
    constexpr int bars = 26;
    const float barW = (b.getWidth() - 16.0f) / bars;
    for (int i = 0; i < bars; ++i)
    {
        const float phaseOff = (modelName_ == "MPC60" ? 1.1f : (modelName_ == "S950" ? 2.2f : 0.0f));
        const float env = 0.20f + 0.80f * std::abs(std::sin(static_cast<float>(i) * 0.43f + phaseOff));
        const float bh = std::max(2.0f, wh * env * (i % 3 == 0 ? 0.92f : 0.65f));
        g.setColour(col.withAlpha(enabled_ ? (0.35f + 0.65f * env) : 0.25f));
        g.fillRect(b.getX() + 8.0f + static_cast<float>(i) * barW, midY - bh * 0.5f, barW - 1.2f, bh);
    }

    drawCrtScanlines(g, b);
    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// TubeGlowDisplay
// ============================================================================
void TubeGlowDisplay::setState(float drive01, int modelIdx, bool enabled)
{
    if (std::abs(drive_ - drive01) < 0.01f && modelIdx_ == modelIdx && enabled_ == enabled)
        return;
    drive_ = drive01;
    modelIdx_ = modelIdx;
    enabled_ = enabled;
    repaint();
}

void TubeGlowDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff0b0f0c));
    g.fillRoundedRectangle(b, 4.0f);

    const float intensity = enabled_ ? (0.32f + 0.68f * drive_) : 0.0f;
    for (int i = 0; i < 3; ++i)
    {
        const float cx = b.getX() + b.getWidth() * (0.24f + 0.26f * static_cast<float>(i));
        const float cy = b.getCentreY() + 2.0f;
        const float tw = 16.0f;
        const float th = b.getHeight() - 10.0f;

        if (enabled_)
        {
            juce::ColourGradient halo(Palette::kPhosphor.withAlpha(0.45f * intensity), cx, cy,
                                      juce::Colours::transparentBlack, cx + tw * 1.4f, cy + tw * 1.4f, true);
            g.setGradientFill(halo);
            g.fillEllipse(cx - tw * 1.5f, cy - th * 0.7f, tw * 3.0f, th * 1.4f);
        }

        g.setColour(juce::Colour(0xff1e2420).withAlpha(0.85f));
        g.fillRoundedRectangle(cx - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.45f);
        g.setColour(juce::Colour(enabled_ ? 0x50d5f0dc : 0x2068756c));
        g.drawRoundedRectangle(cx - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.45f, 0.8f);

        g.setColour(enabled_ ? Palette::kPhosphorBright.withAlpha(intensity) : juce::Colour(0xff2c332e));
        g.fillRoundedRectangle(cx - 2.0f, cy - th * 0.28f, 4.0f, th * 0.56f, 2.0f);
    }

    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// EqCurveDisplay (Interactive Draggable Nodes!)
// ============================================================================
void EqCurveDisplay::setState(float lowDb, float midDb, float highDb, float hpfHz, float lpfHz, bool enabled)
{
    lowDb_ = lowDb;
    midDb_ = midDb;
    highDb_ = highDb;
    hpfHz_ = hpfHz;
    lpfHz_ = lpfHz;
    enabled_ = enabled;
    repaint();
}

juce::Point<float> EqCurveDisplay::getNodePos(int bandIdx) const noexcept
{
    const auto b = getLocalBounds().toFloat();
    const float t = (bandIdx == 0) ? 0.22f : (bandIdx == 1 ? 0.54f : 0.84f);
    const float db = (bandIdx == 0) ? lowDb_ : (bandIdx == 1 ? midDb_ : highDb_);
    const float x = b.getX() + 6.0f + t * (b.getWidth() - 12.0f);
    const float y = b.getCentreY() - (db / 14.0f) * (b.getHeight() * 0.40f);
    return { x, y };
}

void EqCurveDisplay::mouseDown(const juce::MouseEvent& e)
{
    if (!enabled_ || !onBandDragged)
        return;

    int closest = -1;
    float bestDist = 14.0f;
    for (int i = 0; i < 3; ++i)
    {
        const float d = e.position.getDistanceFrom(getNodePos(i));
        if (d < bestDist)
        {
            bestDist = d;
            closest = i;
        }
    }
    activeNode_ = closest;
}

void EqCurveDisplay::mouseDrag(const juce::MouseEvent& e)
{
    if (activeNode_ < 0 || !onBandDragged)
        return;

    const auto b = getLocalBounds().toFloat();
    const float normY = (b.getCentreY() - e.position.y) / (b.getHeight() * 0.40f);
    const float db = juce::jlimit(-12.0f, 12.0f, normY * 14.0f);
    onBandDragged(activeNode_, db);
}

void EqCurveDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(enabled_ ? Palette::kLcdBg : juce::Colour(0xff0e110f));
    g.fillRoundedRectangle(b, 4.0f);

    // Subtle CRT grid
    g.setColour(Palette::kPhosphorDim.withAlpha(enabled_ ? 0.28f : 0.12f));
    for (int i = 1; i < 5; ++i)
    {
        const float gx = b.getX() + b.getWidth() * (static_cast<float>(i) / 5.0f);
        g.drawVerticalLine(static_cast<int>(gx), b.getY() + 2.0f, b.getBottom() - 2.0f);
    }
    g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 3.0f, b.getRight() - 3.0f);

    juce::Path curve;
    constexpr int pts = 48;
    for (int i = 0; i < pts; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(pts - 1);
        const float freq = 20.0f * std::pow(1000.0f, t);
        const float lowResp = lowDb_ / (1.0f + std::pow(freq / 120.0f, 2.0f));
        const float midDist = std::log2(freq / 950.0f);
        const float midResp = midDb_ * std::exp(-midDist * midDist * 0.9f);
        const float highResp = highDb_ / (1.0f + std::pow(5800.0f / freq, 2.0f));
        const float hpDrop = (hpfHz_ > 24.0f) ? (-12.0f * std::log2(std::max(1.0f, hpfHz_ / freq))) : 0.0f;
        const float lpDrop = (lpfHz_ < 19500.0f) ? (-12.0f * std::log2(std::max(1.0f, freq / lpfHz_))) : 0.0f;
        const float db = juce::jlimit(-14.0f, 14.0f, lowResp + midResp + highResp + hpDrop + lpDrop);

        const float x = b.getX() + 6.0f + t * (b.getWidth() - 12.0f);
        const float y = b.getCentreY() - (db / 14.0f) * (b.getHeight() * 0.40f);
        if (i == 0) curve.startNewSubPath(x, y);
        else curve.lineTo(x, y);
    }

    const auto col = enabled_ ? Palette::kPhosphor : Palette::kPhosphorDim.withAlpha(0.35f);
    if (enabled_)
    {
        g.setColour(col.withAlpha(0.24f));
        g.strokePath(curve, juce::PathStrokeType(4.2f));
    }
    g.setColour(col);
    g.strokePath(curve, juce::PathStrokeType(1.6f));

    // Draggable nodes for Low / Mid / High
    for (int i = 0; i < 3; ++i)
    {
        const auto p = getNodePos(i);
        const float nr = (activeNode_ == i) ? 4.8f : 3.4f;
        g.setColour(enabled_ ? Palette::kPhosphorBright : Palette::kPhosphorDim.withAlpha(0.4f));
        g.fillEllipse(p.x - nr, p.y - nr, nr * 2.0f, nr * 2.0f);
    }

    drawCrtScanlines(g, b);
    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// MovementWaveDisplay
// ============================================================================
void MovementWaveDisplay::advance(float wow, float flutter, float drift, bool enabled)
{
    wow_ = wow;
    flutter_ = flutter;
    drift_ = drift;
    enabled_ = enabled;
    if (enabled)
    {
        phase_ += 0.08f + flutter * 0.14f;
        if (phase_ > juce::MathConstants<float>::twoPi * 8.0f)
            phase_ -= juce::MathConstants<float>::twoPi * 8.0f;
    }
    repaint();
}

void MovementWaveDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(enabled_ ? Palette::kLcdBg : juce::Colour(0xff0e110f));
    g.fillRoundedRectangle(b, 4.0f);

    g.setColour(Palette::kPhosphorDim.withAlpha(enabled_ ? 0.25f : 0.12f));
    g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 3.0f, b.getRight() - 3.0f);
    g.drawVerticalLine(static_cast<int>(b.getCentreX()), b.getY() + 3.0f, b.getBottom() - 3.0f);

    juce::Path wave;
    constexpr int pts = 48;
    const float amp = enabled_ ? (0.14f + (wow_ * 0.36f + flutter_ * 0.25f + drift_ * 0.20f) * 0.78f) : 0.06f;
    for (int i = 0; i < pts; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(pts - 1);
        const float w = std::sin(t * 14.0f + phase_ * 0.45f) * (0.55f + wow_ * 0.5f)
                      + std::sin(t * 32.0f + phase_ * 1.4f) * flutter_ * 0.55f;
        const float x = b.getX() + 5.0f + t * (b.getWidth() - 10.0f);
        const float y = b.getCentreY() - w * amp * (b.getHeight() * 0.38f);
        if (i == 0) wave.startNewSubPath(x, y);
        else wave.lineTo(x, y);
    }

    const auto col = enabled_ ? Palette::kPhosphor : Palette::kPhosphorDim.withAlpha(0.35f);
    if (enabled_)
    {
        g.setColour(col.withAlpha(0.24f));
        g.strokePath(wave, juce::PathStrokeType(4.0f));
    }
    g.setColour(col);
    g.strokePath(wave, juce::PathStrokeType(1.6f));

    drawCrtScanlines(g, b);
    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// RoutingFlowDisplay (Interactive Click-to-Toggle!)
// ============================================================================
void RoutingFlowDisplay::setState(int routingIdx, const std::array<bool, 6>& moduleEnabled)
{
    static constexpr std::array<std::array<int, 6>, 6> kOrders{ {
        { 0, 1, 2, 3, 4, 5 },
        { 1, 0, 2, 3, 4, 5 },
        { 3, 4, 0, 2, 1, 5 },
        { 2, 4, 3, 0, 1, 5 },
        { 1, 5, 0, 3, 4, 2 },
        { 3, 0, 2, 4, 5, 1 }
    } };
    const int safeIdx = juce::jlimit(0, 5, routingIdx);
    if (routingIdx_ == safeIdx && moduleEnabled_ == moduleEnabled)
        return;
    routingIdx_ = safeIdx;
    moduleEnabled_ = moduleEnabled;
    chipOrder_ = kOrders[static_cast<size_t>(safeIdx)];
    repaint();
}

void RoutingFlowDisplay::mouseDown(const juce::MouseEvent& e)
{
    if (!onModuleClicked)
        return;
    for (size_t i = 0; i < 6; ++i)
    {
        if (chipBounds_[i].contains(e.position))
        {
            onModuleClicked(chipOrder_[i]);
            return;
        }
    }
}

void RoutingFlowDisplay::paint(juce::Graphics& g)
{
    static const char* kShortNames[6] = { "TAPE", "SMPL", "SAT", "TONE", "DYN", "MOV" };

    const auto b = getLocalBounds().toFloat();
    constexpr float chipW = 54.0f;
    constexpr float gap = 20.0f;
    const float totalW = 6.0f * chipW + 5.0f * gap;
    float x = b.getCentreX() - totalW * 0.5f;
    const float y = b.getCentreY() - 10.5f;

    g.setFont(makeRetroFont(9.5f, true));
    for (size_t i = 0; i < 6; ++i)
    {
        const int modId = chipOrder_[i];
        const bool isOn = moduleEnabled_[static_cast<size_t>(modId)];
        const auto chip = juce::Rectangle<float>(x, y, chipW, 21.0f);
        chipBounds_[i] = chip;

        g.setColour(isOn ? Palette::kLcdBg : juce::Colour(0xff131715));
        g.fillRoundedRectangle(chip, 3.0f);
        g.setColour(isOn ? Palette::kPhosphor : juce::Colour(0xff2c332f));
        g.drawRoundedRectangle(chip, 3.0f, isOn ? 1.2f : 0.9f);
        g.setColour(isOn ? Palette::kPhosphorBright : Palette::kIvoryDim);
        g.drawText(kShortNames[modId], chip.toNearestInt(), juce::Justification::centred, false);

        if (i < 5)
        {
            g.setColour(Palette::kPhosphorDim.withAlpha(0.8f));
            g.drawArrow(juce::Line<float>(chip.getRight() + 2.5f, b.getCentreY(),
                                          chip.getRight() + gap - 2.5f, b.getCentreY()),
                        1.2f, 5.0f, 4.5f);
        }
        x += chipW + gap;
    }
}
} // namespace cratewarmer::ui
