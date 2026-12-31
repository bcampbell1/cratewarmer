#include "ui/HardwareDisplays.h"
#include "ui/CratewarmerLookAndFeel.h"

#include <algorithm>
#include <cmath>
#include <numbers>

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

void drawCrtVignette(juce::Graphics& g, juce::Rectangle<float> b, float cornerRadius)
{
    juce::ColourGradient vig(juce::Colours::transparentBlack, b.getCentreX(), b.getCentreY(),
                             juce::Colour(0x55000000), b.getX(), b.getY(), true);
    g.setGradientFill(vig);
    g.fillRoundedRectangle(b, cornerRadius);

    juce::ColourGradient glass(juce::Colour(0x14d8f2de), b.getX(), b.getY(),
                               juce::Colours::transparentWhite, b.getX(), b.getY() + b.getHeight() * 0.42f, false);
    g.setGradientFill(glass);
    g.fillRoundedRectangle(b, cornerRadius);
}

// Piecewise-linear mapping matching the exact painted analog VU tick positions:
// -20 VU (0.08), -10 VU (0.28), -7 VU (0.42), -5 VU (0.54), -3 VU (0.66), 0 VU (0.78), +3 VU (0.94)
float vuDbToDialPos(float vuDb) noexcept
{
    static constexpr float kDbPts[]  = { -26.0f, -20.0f, -10.0f, -7.0f, -5.0f, -3.0f,  0.0f,  3.0f,  5.0f };
    static constexpr float kPosPts[] = {   0.0f,  0.08f,  0.28f, 0.42f, 0.54f, 0.66f, 0.78f, 0.94f, 1.00f };
    constexpr int kCount = 9;

    if (vuDb <= kDbPts[0]) return 0.0f;
    if (vuDb >= kDbPts[kCount - 1]) return 1.0f;
    for (int i = 0; i < kCount - 1; ++i)
    {
        if (vuDb <= kDbPts[i + 1])
        {
            const float t = (vuDb - kDbPts[i]) / (kDbPts[i + 1] - kDbPts[i]);
            return kPosPts[i] + t * (kPosPts[i + 1] - kPosPts[i]);
        }
    }
    return 1.0f;
}
} // namespace

// ============================================================================
// VuMeterComponent (Studio-Calibrated 0 VU = -18 / -14 / -12 dBFS)
// ============================================================================
VuMeterComponent::VuMeterComponent(juce::String channelLabel)
    : channelLabel_(std::move(channelLabel)) {}

void VuMeterComponent::setReferenceDb(float refDb)
{
    refDb_ = refDb;
    repaint();
}

void VuMeterComponent::mouseDown(const juce::MouseEvent&)
{
    if (onCalibrationClicked)
        onCalibrationClicked();
}

void VuMeterComponent::setLevel(float rmsLinearLevel)
{
    const float dbfs = (rmsLinearLevel > 1.0e-5f) ? (20.0f * std::log10(rmsLinearLevel)) : -72.0f;
    const float vuDb = dbfs - refDb_; // e.g., -18 dBFS => 0 VU!
    const float target = vuDbToDialPos(vuDb);
    const float coeff = (target > needlePos_) ? 0.36f : 0.22f;
    needlePos_ += (target - needlePos_) * coeff;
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
    g.setFont(makeRetroFont(9.5f, true));
    g.drawText("vu", face.toNearestInt().withTrimmedBottom(6), juce::Justification::centredBottom, false);

    // Subtle calibration reference tag in bottom-right corner (click VU to cycle -18 / -14 / -12)
    g.setColour(juce::Colour(0x9a1c261e));
    g.setFont(makeRetroFont(6.8f, true));
    g.drawText(juce::String(static_cast<int>(std::lround(refDb_))),
               face.toNearestInt().reduced(4, 3), juce::Justification::bottomRight, false);

    const float needleAngle = aStart + needlePos_ * (aEnd - aStart);
    const float nx = cx + std::sin(needleAngle) * (r + 3.0f);
    const float ny = cy - std::cos(needleAngle) * (r + 3.0f);
    g.setColour(juce::Colour(0x45000000));
    g.drawLine(cx + 1.2f, cy, nx + 1.2f, ny, 1.8f);
    g.setColour(needlePos_ >= 0.78f ? juce::Colour(0xff3a1410) : juce::Colour(0xff141915));
    g.drawLine(cx, cy, nx, ny, 1.45f);

    juce::ColourGradient glass(juce::Colour(0x24ffffff), face.getX(), face.getY(),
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
        holdTimerL_ = 48;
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

    const auto clipRect = juce::Rectangle<float>(b.getX() + 3.0f, b.getY() + 3.0f, b.getWidth() - 6.0f, 7.0f);
    const bool clipHot = clipLatched_ || (clipAmt_ > 0.06f);
    g.setColour(clipHot ? Palette::kWarnRed : Palette::kWarnRed.withAlpha(0.14f));
    g.fillRoundedRectangle(clipRect, 1.5f);
    if (clipHot)
    {
        g.setColour(Palette::kIvory);
        g.setFont(makeRetroFont(6.5f, true));
        g.drawText("clip", clipRect.toNearestInt(), juce::Justification::centred, false);
    }

    const float barTop = clipRect.getBottom() + 3.0f;
    const float barBottom = b.getBottom() - 12.0f;
    const float barH = std::max(10.0f, barBottom - barTop);

    constexpr int numSegs = 14;
    const float colW = (b.getWidth() - 11.0f) * 0.5f;
    const float segGap = 1.4f;
    const float segH = (barH - segGap * (numSegs - 1)) / numSegs;

    auto toNorm = [](float lin) -> float {
        const float db = (lin > 1.0e-5f) ? (20.0f * std::log10(lin)) : -60.0f;
        return juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f);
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
                g.setColour(onCol);
            else if (i < peakLit)
                g.setColour(onCol.withAlpha(0.45f));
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

    g.setColour(Palette::kIvoryMuted);
    g.setFont(makeRetroFont(7.2f, true));
    g.drawText("l", static_cast<int>(xL), static_cast<int>(barBottom + 1.0f), static_cast<int>(colW), 10,
               juce::Justification::centred, false);
    g.drawText("r", static_cast<int>(xR), static_cast<int>(barBottom + 1.0f), static_cast<int>(colW), 10,
               juce::Justification::centred, false);
}

// ============================================================================
// OutputTelemetryDisplay (CRT Digital pk / rms / crest / auto Strip)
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
        peakHoldTimer_ = 60;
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
    drawCrtVignette(g, b, 3.0f);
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

    const bool hotPeak = peakHoldDb_ >= -0.6f;
    g.setColour(hotPeak ? Palette::kWarnRed : Palette::kIvory);
    g.drawText("pk " + formatDb(peakHoldDb_) + " db", x, y0, halfW, 13, juce::Justification::centredLeft, false);

    g.setColour(Palette::kPhosphorBright);
    g.drawText("rms " + formatDb(rmsDb_) + " db", x + halfW, y0, halfW, 13, juce::Justification::centredRight, false);

    const bool hasSig = (rmsDb_ > -52.0f && peakInstDb_ > -52.0f);
    const float crestDb = hasSig ? juce::jlimit(0.0f, 36.0f, peakInstDb_ - rmsDb_) : 0.0f;
    g.setColour(Palette::kIvoryMuted);
    g.drawText(hasSig ? ("crest " + juce::String(crestDb, 1) + " db") : "crest --.- db",
               x, y1, halfW + 4, 13, juce::Justification::centredLeft, false);

    if (clipAmt_ > 0.06f && softClipOn_)
    {
        g.setColour(Palette::kLedAmber);
        g.drawText("soft ceil", x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
    }
    else if (autoGainOn_)
    {
        const juce::String agTxt = "auto " + juce::String(autoGainDb_ >= 0.0f ? "+" : "") + juce::String(autoGainDb_, 1) + "db";
        g.setColour(std::abs(autoGainDb_) > 0.3f ? Palette::kPhosphor : Palette::kIvoryMuted);
        g.drawText(agTxt, x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
    }
    else
    {
        g.setColour(Palette::kIvoryDim);
        g.drawText("auto off", x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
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
    g.drawText("gr db", face.toNearestInt().withTrimmedBottom(6), juce::Justification::centredBottom, false);

    const float pos = grDb_ / 20.0f;
    const float a = aStart + pos * (aEnd - aStart);
    g.setColour(enabled_ ? juce::Colour(0xff141915) : Palette::kPhosphorDim);
    g.drawLine(cx, cy, cx + std::sin(a) * (r + 2.0f), cy - std::cos(a) * (r + 2.0f), 1.5f);
}

// ============================================================================
// TapeReelDisplay (Spinning Reels + Magnetic Tape Ribbon + Reactive Head Glow)
// ============================================================================
void TapeReelDisplay::advance(bool running, float speedFactor, float signalLevel, float drive01, bool enabled)
{
    const bool changed = (enabled_ != enabled);
    enabled_ = enabled;

    const float targetGlow = enabled ? juce::jlimit(0.0f, 1.0f, signalLevel * (0.65f + 1.4f * drive01)) : 0.0f;
    headGlow_ += (targetGlow - headGlow_) * 0.28f;

    if (running && enabled)
    {
        angle_ += 0.016f * speedFactor;
        if (angle_ > juce::MathConstants<float>::twoPi)
            angle_ -= juce::MathConstants<float>::twoPi;
        flutterPhase_ += 0.24f * speedFactor;
        if (flutterPhase_ > juce::MathConstants<float>::twoPi)
            flutterPhase_ -= juce::MathConstants<float>::twoPi;
        repaint();
    }
    else if (changed || headGlow_ > 0.01f)
    {
        repaint();
    }
}

void TapeReelDisplay::drawReel(juce::Graphics& g, float cx, float cy, float radius) const
{
    // Wound magnetic oxide tape pack behind metal flange
    g.setColour(juce::Colour(0xff1c1714));
    g.fillEllipse(cx - radius * 0.92f, cy - radius * 0.92f, radius * 1.84f, radius * 1.84f);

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

        const float r = b.getHeight() * 0.56f;
        const float cy = b.getY() + b.getHeight() * 0.46f;
        const float leftX = b.getX() + b.getWidth() * 0.27f;
        const float rightX = b.getX() + b.getWidth() * 0.73f;

        // Magnetic tape ribbon path running from reels -> bottom rollers -> center head
        const float rollerY = b.getBottom() - 7.5f;
        const float rollerLx = b.getX() + 14.0f;
        const float rollerRx = b.getRight() - 14.0f;
        const float shimmer = enabled_ ? (std::sin(flutterPhase_) * headGlow_ * 0.9f) : 0.0f;

        juce::Path ribbon;
        ribbon.startNewSubPath(leftX - r * 0.75f, cy + r * 0.2f);
        ribbon.lineTo(rollerLx, rollerY);
        ribbon.lineTo(b.getCentreX(), rollerY - 2.0f + shimmer);
        ribbon.lineTo(rollerRx, rollerY);
        ribbon.lineTo(rightX + r * 0.75f, cy + r * 0.2f);
        g.setColour(juce::Colour(enabled_ ? 0xff4c392d : 0xff27211d));
        g.strokePath(ribbon, juce::PathStrokeType(1.6f));

        // Draw spinning reels above the ribbon
        drawReel(g, leftX, cy, r);
        drawReel(g, rightX, cy, r);

        // Metal tension rollers + center record/repro head block
        for (float rx : { rollerLx, rollerRx })
        {
            g.setColour(juce::Colour(0xff707873));
            g.fillEllipse(rx - 3.0f, rollerY - 3.0f, 6.0f, 6.0f);
            g.setColour(juce::Colour(0xff141815));
            g.fillEllipse(rx - 1.2f, rollerY - 1.2f, 2.4f, 2.4f);
        }

        const juce::Rectangle<float> headRect(b.getCentreX() - 9.0f, b.getBottom() - 11.0f, 18.0f, 9.0f);
        g.setColour(juce::Colour(0xff2d3430));
        g.fillRoundedRectangle(headRect, 2.0f);
        if (enabled_ && headGlow_ > 0.03f)
        {
            g.setColour(Palette::kPhosphor.withAlpha(0.22f + 0.58f * headGlow_));
            g.fillRect(b.getCentreX() - 4.0f, headRect.getY() + 1.0f, 8.0f, 2.0f);
        }
    }

    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// SamplerLcdDisplay (Real Live Post-Sampler Audio Waveform!)
// ============================================================================
void SamplerLcdDisplay::setState(const juce::String& modelName,
                                 float bits,
                                 float rateKhz,
                                 float resample01,
                                 bool enabled,
                                 const std::array<float, 256>& waveform)
{
    modelName_ = modelName;
    bits_ = bits;
    rateKhz_ = rateKhz;
    resample_ = resample01;
    enabled_ = enabled;
    wave_ = waveform;
    repaint();
}

void SamplerLcdDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(enabled_ ? Palette::kLcdBg : juce::Colour(0xff0e110f));
    g.fillRoundedRectangle(b, 4.0f);

    const auto col = enabled_ ? Palette::kPhosphor : Palette::kPhosphorDim.withAlpha(0.35f);
    g.setColour(col);
    g.setFont(makeRetroFont(11.0f, true));
    g.drawText(modelName_.toLowerCase(),
               static_cast<int>(b.getX()) + 7, static_cast<int>(b.getY()) + 3,
               static_cast<int>(b.getWidth() * 0.55f), 15,
               juce::Justification::centredLeft, false);

    // Compact live spec badge on top-right: shows authentic 45->33 rpm semitone cue when resampling!
    g.setColour(col.withAlpha(enabled_ ? 0.82f : 0.30f));
    g.setFont(makeRetroFont(7.6f, true));
    const float resSt = -resample_ * 12.0f;
    const juce::String badge = (resample_ > 0.05f)
                             ? (juce::String(static_cast<int>(std::lround(bits_))) + "b " + juce::String(resSt, 1) + "st")
                             : (juce::String(static_cast<int>(std::lround(bits_))) + "b " + juce::String(rateKhz_, 0) + "k");
    g.drawText(badge,
               static_cast<int>(b.getCentreX()), static_cast<int>(b.getY()) + 4,
               static_cast<int>(b.getWidth() * 0.5f) - 7, 13,
               juce::Justification::centredRight, false);

    // Subtle center baseline
    const float wy = b.getY() + 21.0f;
    const float wh = b.getHeight() - 25.0f;
    const float midY = wy + wh * 0.5f;
    g.setColour(Palette::kPhosphorDim.withAlpha(enabled_ ? 0.25f : 0.10f));
    g.drawHorizontalLine(static_cast<int>(midY), b.getX() + 5.0f, b.getRight() - 5.0f);

    // Auto-ranged live oscilloscope trace so even -24 dBFS tracks look alive & crisp
    float maxAbs = 0.0f;
    for (float s : wave_)
        maxAbs = std::max(maxAbs, std::abs(s));
    const float visualGain = (maxAbs > 0.002f) ? std::clamp(0.75f / std::max(0.14f, maxAbs), 1.0f, 5.5f) : 1.0f;

    juce::Path trace;
    constexpr int numPts = 72;
    const float x0 = b.getX() + 6.0f;
    const float spanW = b.getWidth() - 12.0f;
    for (int i = 0; i < numPts; ++i)
    {
        const size_t idx = static_cast<size_t>((i * static_cast<int>(wave_.size() - 1)) / (numPts - 1));
        const float sample = enabled_ ? juce::jlimit(-1.0f, 1.0f, wave_[idx] * visualGain) : 0.0f;
        const float px = x0 + (static_cast<float>(i) / static_cast<float>(numPts - 1)) * spanW;
        const float py = midY - sample * (wh * 0.45f);
        if (i == 0) trace.startNewSubPath(px, py);
        else trace.lineTo(px, py);
    }

    if (enabled_)
    {
        g.setColour(col.withAlpha(0.24f));
        g.strokePath(trace, juce::PathStrokeType(3.6f));
    }
    g.setColour(enabled_ ? Palette::kPhosphorBright : col);
    g.strokePath(trace, juce::PathStrokeType(1.35f));

    drawCrtScanlines(g, b);
    drawCrtVignette(g, b, 4.0f);
    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// TubeGlowDisplay (Audio-Reactive Vacuum Tube Filament Breathing!)
// ============================================================================
void TubeGlowDisplay::setState(float drive01, int modelIdx, float signalLevel, bool enabled)
{
    drive_ = drive01;
    modelIdx_ = modelIdx;
    enabled_ = enabled;
    const float targetLive = enabled ? juce::jlimit(0.0f, 1.0f, signalLevel * (1.2f + drive01 * 1.8f)) : 0.0f;
    liveGlow_ += (targetLive - liveGlow_) * 0.30f;
    repaint();
}

void TubeGlowDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff0b0f0c));
    g.fillRoundedRectangle(b, 4.0f);

    const float intensity = enabled_ ? juce::jlimit(0.25f, 1.0f, 0.28f + 0.44f * drive_ + 0.38f * liveGlow_) : 0.0f;
    for (int i = 0; i < 3; ++i)
    {
        const float cx = b.getX() + b.getWidth() * (0.24f + 0.26f * static_cast<float>(i));
        const float cy = b.getCentreY() + 2.0f;
        const float tw = 16.0f;
        const float th = b.getHeight() - 10.0f;

        if (enabled_)
        {
            const float haloScale = 1.0f + 0.25f * liveGlow_;
            juce::ColourGradient halo(Palette::kPhosphor.withAlpha(0.52f * intensity), cx, cy,
                                      juce::Colours::transparentBlack, cx + tw * 1.4f * haloScale, cy + tw * 1.4f * haloScale, true);
            g.setGradientFill(halo);
            g.fillEllipse(cx - tw * 1.5f * haloScale, cy - th * 0.72f, tw * 3.0f * haloScale, th * 1.44f);
        }

        g.setColour(juce::Colour(0xff1e2420).withAlpha(0.85f));
        g.fillRoundedRectangle(cx - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.45f);
        g.setColour(juce::Colour(enabled_ ? 0x55d5f0dc : 0x2068756c));
        g.drawRoundedRectangle(cx - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.45f, 0.8f);

        g.setColour(enabled_ ? Palette::kPhosphorBright.withAlpha(intensity) : juce::Colour(0xff2c332e));
        g.fillRoundedRectangle(cx - 2.0f, cy - th * 0.28f, 4.0f, th * 0.56f, 2.0f);
    }

    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// EqCurveDisplay (Interactive Draggable Nodes + Live 24-Band Phosphor Spectrum!)
// ============================================================================
void EqCurveDisplay::setState(float lowDb, float midDb, float midHz, float highDb,
                              float hpfHz, float lpfHz, float lpfRes, bool enabled)
{
    lowDb_ = lowDb;
    midDb_ = midDb;
    midHz_ = juce::jlimit(200.0f, 4500.0f, midHz);
    highDb_ = highDb;
    hpfHz_ = hpfHz;
    lpfHz_ = lpfHz;
    lpfRes_ = juce::jlimit(0.0f, 1.0f, lpfRes);
    enabled_ = enabled;
    repaint();
}

void EqCurveDisplay::updateSpectrum(const std::array<float, 512>& audioSamples, double sampleRate)
{
    const double sr = std::max(8000.0, sampleRate);
    // Compute 24 log-spaced Goertzel bins (35 Hz .. 15 kHz) over the latest 256 Hann-windowed samples (UI thread only).
    constexpr int N = 256;
    const int offset = static_cast<int>(audioSamples.size()) - N;

    for (size_t bin = 0; bin < kNumSpecBins; ++bin)
    {
        const double t = static_cast<double>(bin) / static_cast<double>(kNumSpecBins - 1);
        const double freq = 35.0 * std::pow(15000.0 / 35.0, t);
        const double w = 2.0 * std::numbers::pi * freq / sr;
        const double coeff = 2.0 * std::cos(w);

        double s1 = 0.0;
        double s2 = 0.0;
        for (int n = 0; n < N; ++n)
        {
            const double win = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(n) / static_cast<double>(N - 1)));
            const double x = static_cast<double>(audioSamples[static_cast<size_t>(offset + n)]) * win;
            const double s0 = x + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        const double power = std::max(0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2);
        const double mag = std::sqrt(power) / (static_cast<double>(N) * 0.25);
        const float db = (mag > 1.0e-5) ? static_cast<float>(20.0 * std::log10(mag)) : -72.0f;
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 54.0f) / 50.0f);

        const float smooth = (norm > specBins_[bin]) ? 0.45f : 0.18f;
        specBins_[bin] += (norm - specBins_[bin]) * smooth;
    }
    repaint();
}

juce::Point<float> EqCurveDisplay::getNodePos(int bandIdx) const noexcept
{
    const auto b = getLocalBounds().toFloat();
    float t = 0.22f;
    if (bandIdx == 1)
        t = juce::jlimit(0.28f, 0.78f, std::log10(std::max(20.0f, midHz_) / 20.0f) / 3.0f);
    else if (bandIdx == 2)
        t = 0.84f;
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

    if (activeNode_ == 1 && onMidFreqDragged)
    {
        const float t = juce::jlimit(0.0f, 1.0f, (e.position.x - (b.getX() + 6.0f)) / std::max(1.0f, b.getWidth() - 12.0f));
        const float hz = juce::jlimit(200.0f, 4500.0f, 20.0f * std::pow(1000.0f, t));
        onMidFreqDragged(hz);
    }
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

    // Live 24-band dusty phosphor spectrum analyzer softly glowing behind the EQ curve!
    {
        const float sx0 = b.getX() + 5.0f;
        const float sw = b.getWidth() - 10.0f;
        const float bottomY = b.getBottom() - 3.0f;
        const float maxH = b.getHeight() - 8.0f;
        const float barW = sw / static_cast<float>(kNumSpecBins);

        juce::Path specFill;
        specFill.startNewSubPath(sx0, bottomY);
        for (size_t i = 0; i < kNumSpecBins; ++i)
        {
            const float x = sx0 + (static_cast<float>(i) + 0.5f) * barW;
            const float h = specBins_[i] * maxH;
            specFill.lineTo(x, bottomY - h);
        }
        specFill.lineTo(sx0 + sw, bottomY);
        specFill.closeSubPath();

        g.setColour(Palette::kPhosphor.withAlpha(enabled_ ? 0.17f : 0.08f));
        g.fillPath(specFill);
        g.setColour(Palette::kPhosphor.withAlpha(enabled_ ? 0.34f : 0.14f));
        g.strokePath(specFill, juce::PathStrokeType(0.9f));
    }

    juce::Path curve;
    constexpr int pts = 48;
    for (int i = 0; i < pts; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(pts - 1);
        const float freq = 20.0f * std::pow(1000.0f, t);
        const float lowResp = lowDb_ / (1.0f + std::pow(freq / 120.0f, 2.0f));
        const float midDist = std::log2(freq / std::max(200.0f, midHz_));
        const float midResp = midDb_ * std::exp(-midDist * midDist * 0.95f);
        const float highResp = highDb_ / (1.0f + std::pow(5800.0f / freq, 2.0f));
        const float hpDrop = (hpfHz_ > 24.0f) ? (-12.0f * std::log2(std::max(1.0f, hpfHz_ / freq))) : 0.0f;
        float lpDrop = 0.0f;
        if (lpfHz_ < 19500.0f)
        {
            const float ratio = freq / std::max(200.0f, lpfHz_);
            const float q = 0.7071f + lpfRes_ * lpfRes_ * 5.5f;
            const float r2 = ratio * ratio;
            const float denom = std::sqrt((1.0f - r2) * (1.0f - r2) + (ratio / q) * (ratio / q));
            lpDrop = 20.0f * std::log10(1.0f / std::max(0.05f, denom));
        }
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

    for (int i = 0; i < 3; ++i)
    {
        const auto p = getNodePos(i);
        const float nr = (activeNode_ == i) ? 4.8f : 3.4f;
        g.setColour(enabled_ ? Palette::kPhosphorBright : Palette::kPhosphorDim.withAlpha(0.4f));
        g.fillEllipse(p.x - nr, p.y - nr, nr * 2.0f, nr * 2.0f);
    }

    drawCrtScanlines(g, b);
    drawCrtVignette(g, b, 4.0f);
    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// MovementWaveDisplay (Modulation Trace + Vinyl/Dust Micro-Sparkles!)
// ============================================================================
void MovementWaveDisplay::advance(float wow, float flutter, float drift, float width, float dustSparkle, bool enabled)
{
    wow_ = wow;
    flutter_ = flutter;
    drift_ = drift;
    width_ = width;
    sparkle_ = dustSparkle;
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

    // Tasteful dust / vinyl crackle micro-glints when pops fire
    if (enabled_ && sparkle_ > 0.08f)
    {
        const float sx = b.getX() + 10.0f + std::fmod(phase_ * 37.3f, b.getWidth() - 20.0f);
        const float sy = b.getY() + 10.0f + std::fmod(phase_ * 19.7f, b.getHeight() - 20.0f);
        const float sr = 1.6f + 2.2f * sparkle_;
        g.setColour(Palette::kPhosphorBright.withAlpha(juce::jlimit(0.0f, 0.9f, sparkle_)));
        g.fillEllipse(sx - sr * 0.5f, sy - sr * 0.5f, sr, sr);
        g.drawLine(sx - sr * 1.4f, sy, sx + sr * 1.4f, sy, 0.7f);
    }

    drawCrtScanlines(g, b);
    drawCrtVignette(g, b, 4.0f);
    g.setColour(enabled_ ? Palette::kPhosphorDim : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// PitchTunerDisplay (Live CRT Key Detector + Auto-Tune Cents Needle)
// ============================================================================
void PitchTunerDisplay::setState(bool enabled,
                                 int modeIdx,
                                 float semi,
                                 float cents,
                                 float formant,
                                 int detectedKey,
                                 bool detectedMinor,
                                 int tuneInMidi,
                                 int tuneOutMidi,
                                 float tuneCentsErr)
{
    enabled_ = enabled;
    modeIdx_ = modeIdx;
    semi_ = semi;
    cents_ = cents;
    formant_ = formant;
    detectedKey_ = detectedKey;
    detectedMinor_ = detectedMinor;
    tuneInMidi_ = tuneInMidi;
    tuneOutMidi_ = tuneOutMidi;
    tuneCentsErr_ += (tuneCentsErr - tuneCentsErr_) * 0.35f;
    repaint();
}

void PitchTunerDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(enabled_ ? Palette::kLcdBg : juce::Colour(0xff0e110f));
    g.fillRoundedRectangle(b, 3.5f);

    static constexpr const char* kKeys[12] = { "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" };
    auto formatMidi = [](int midi) -> juce::String {
        if (midi < 12 || midi > 108)
            return "--";
        const int pc = ((midi % 12) + 12) % 12;
        const int oct = (midi / 12) - 1;
        return juce::String(kKeys[pc]) + juce::String(oct);
    };

    const auto col = enabled_ ? Palette::kPhosphorBright : Palette::kPhosphorDim.withAlpha(0.45f);
    const auto dimCol = enabled_ ? Palette::kIvoryMuted : Palette::kIvoryDim.withAlpha(0.45f);
    const int x = static_cast<int>(b.getX()) + 7;
    const int w = static_cast<int>(b.getWidth()) - 14;
    const int y0 = static_cast<int>(b.getY()) + 3;

    g.setFont(makeRetroFont(8.4f, true));

    // Top line: Live key estimate on left, mode/pitch summary on right
    juce::String keyTxt = "est: --";
    if (enabled_ && detectedKey_ >= 0 && detectedKey_ < 12)
        keyTxt = "est: " + juce::String(kKeys[detectedKey_]) + (detectedMinor_ ? " min" : " maj");

    g.setColour(col);
    g.drawText(keyTxt, x, y0, w / 2 + 8, 13, juce::Justification::centredLeft, false);

    if (modeIdx_ == 2)
    {
        const juce::String snapTxt = (enabled_ && tuneInMidi_ >= 0)
            ? (formatMidi(tuneInMidi_) + " -> " + formatMidi(tuneOutMidi_))
            : "snap: --";
        g.setColour(enabled_ && tuneInMidi_ >= 0 ? Palette::kPhosphor : dimCol);
        g.drawText(snapTxt, x + w / 2 - 4, y0, w / 2 + 4, 13, juce::Justification::centredRight, false);

        // Bottom horizontal phosphor tuning needle (-50c .. 0 .. +50c)
        const float meterY = b.getBottom() - 9.0f;
        const float meterX0 = b.getX() + 10.0f;
        const float meterX1 = b.getRight() - 10.0f;
        const float midX = 0.5f * (meterX0 + meterX1);
        g.setColour(Palette::kPhosphorDim.withAlpha(enabled_ ? 0.55f : 0.2f));
        g.drawHorizontalLine(static_cast<int>(meterY), meterX0, meterX1);
        g.drawVerticalLine(static_cast<int>(midX), meterY - 4.0f, meterY + 4.0f);

        if (enabled_ && tuneInMidi_ >= 0)
        {
            const float normErr = juce::jlimit(-1.0f, 1.0f, tuneCentsErr_ / 50.0f);
            const float nx = midX + normErr * (0.5f * (meterX1 - meterX0));
            const bool locked = std::abs(tuneCentsErr_) < 8.0f;
            g.setColour(locked ? Palette::kPhosphorBright : Palette::kLedAmber);
            g.fillEllipse(nx - 3.0f, meterY - 3.0f, 6.0f, 6.0f);
        }
    }
    else
    {
        const int st = static_cast<int>(std::lround(semi_));
        const int ct = static_cast<int>(std::lround(cents_));
        const juce::String shiftTxt = (st > 0 ? "+" : "") + juce::String(st) + "st "
                                    + (ct >= 0 ? "+" : "") + juce::String(ct) + "c";
        g.setColour(dimCol);
        g.drawText(shiftTxt, x + w / 2 - 8, y0, w / 2 + 8, 13, juce::Justification::centredRight, false);

        const juce::String fmtTxt = "formant " + juce::String(formant_ > 0.05f ? "+" : "") + juce::String(formant_, 1) + " st";
        const juce::String modeTxt = (modeIdx_ == 0) ? "vintage grain" : "spectral clean";
        g.setFont(makeRetroFont(7.8f, true));
        g.setColour(dimCol);
        g.drawText(modeTxt, x, y0 + 16, w / 2 + 8, 12, juce::Justification::centredLeft, false);
        g.drawText(fmtTxt, x + w / 2 - 4, y0 + 16, w / 2 + 4, 12, juce::Justification::centredRight, false);
    }

    drawCrtScanlines(g, b);
    drawCrtVignette(g, b, 3.5f);
    g.setColour(enabled_ ? Palette::kPhosphorDim.withAlpha(0.85f) : juce::Colour(0xff262c28));
    g.drawRoundedRectangle(b, 3.5f, 0.9f);
}
} // namespace cratewarmer::ui
