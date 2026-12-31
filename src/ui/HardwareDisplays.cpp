#include "ui/HardwareDisplays.h"
#include "ui/CratewarmerLookAndFeel.h"

#include <cmath>
#include <numbers>

namespace chonkbox::ui
{
// ============================================================================
// VuMeterComponent
// ============================================================================
VuMeterComponent::VuMeterComponent(juce::String channelLabel)
    : channelLabel_(std::move(channelLabel)) {}

void VuMeterComponent::setLevel(float linearLevel)
{
    const float db = (linearLevel > 1.0e-5f) ? (20.0f * std::log10(linearLevel)) : -60.0f;
    // Map -20 dB .. +3 dB onto 0 .. 1 with smooth needle ballistics.
    const float target = juce::jlimit(0.0f, 1.0f, (db + 23.0f) / 26.0f);
    needlePos_ += (target - needlePos_) * 0.32f;
    repaint();
}

void VuMeterComponent::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(1.0f);

    // Recessed bezel
    g.setColour(juce::Colour(0xff0a0909));
    g.fillRoundedRectangle(b, 4.0f);

    const auto face = b.reduced(2.5f);
    juce::ColourGradient bg(Palette::kVuFaceLight, face.getCentreX(), face.getY() + 6.0f,
                            Palette::kVuFaceEdge, face.getCentreX(), face.getBottom(), true);
    g.setGradientFill(bg);
    g.fillRoundedRectangle(face, 2.5f);

    // Curved scale arc
    const float cx = face.getCentreX();
    const float cy = face.getBottom() + face.getHeight() * 0.42f;
    const float r = face.getHeight() * 1.12f;
    constexpr float aStart = -0.78f;
    constexpr float aEnd = 0.78f;

    juce::Path arcNorm, arcRed;
    const float aZero = aStart + 0.80f * (aEnd - aStart);
    arcNorm.addCentredArc(cx, cy, r, r, 0.0f, aStart, aZero, true);
    arcRed.addCentredArc(cx, cy, r, r, 0.0f, aZero, aEnd, true);

    g.setColour(juce::Colour(0xff2a1e10));
    g.strokePath(arcNorm, juce::PathStrokeType(1.3f));
    g.setColour(juce::Colour(0xffb52318));
    g.strokePath(arcRed, juce::PathStrokeType(2.2f));

    // Scale labels
    struct Tick { float pos; const char* txt; bool red; };
    const Tick ticks[] = {
        { 0.08f, "-20", false }, { 0.28f, "-10", false }, { 0.42f, "-7", false },
        { 0.54f, "-5", false },  { 0.66f, "-3", false },  { 0.80f, "0", false },
        { 0.94f, "+3", true }
    };
    g.setFont(juce::Font(juce::FontOptions(7.5f, juce::Font::bold)));
    for (const auto& t : ticks)
    {
        const float a = aStart + t.pos * (aEnd - aStart);
        const float tx = cx + std::sin(a) * (r + 1.0f);
        const float ty = cy - std::cos(a) * (r + 1.0f);
        g.setColour(t.red ? juce::Colour(0xffb52318) : juce::Colour(0xff2a1e10));
        g.drawLine(tx, ty, cx + std::sin(a) * (r - 4.5f), cy - std::cos(a) * (r - 4.5f), 1.0f);
        g.drawText(t.txt, static_cast<int>(cx + std::sin(a) * (r - 12.0f) - 10),
                   static_cast<int>(cy - std::cos(a) * (r - 12.0f) - 4), 20, 9,
                   juce::Justification::centred, false);
    }

    // Channel + VU label
    g.setColour(juce::Colour(0xff382510));
    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    g.drawText(channelLabel_, face.toNearestInt().withTrimmedTop(4), juce::Justification::centredTop, false);
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText("VU", face.toNearestInt().withTrimmedBottom(6), juce::Justification::centredBottom, false);

    // Needle
    const float needleAngle = aStart + needlePos_ * (aEnd - aStart);
    const float nx = cx + std::sin(needleAngle) * (r + 3.0f);
    const float ny = cy - std::cos(needleAngle) * (r + 3.0f);
    g.setColour(juce::Colour(0x55000000));
    g.drawLine(cx + 1.2f, cy, nx + 1.2f, ny, 1.8f);
    g.setColour(juce::Colour(0xff1c140a));
    g.drawLine(cx, cy, nx, ny, 1.5f);

    // Subtle glass top highlight
    juce::ColourGradient glass(juce::Colour(0x28ffffff), face.getX(), face.getY(),
                               juce::Colours::transparentWhite, face.getX(), face.getCentreY(), false);
    g.setGradientFill(glass);
    g.fillRoundedRectangle(face, 2.5f);
}

// ============================================================================
// LedBarMeterComponent
// ============================================================================
void LedBarMeterComponent::setLevels(float peakL, float peakR)
{
    levelL_ = juce::jlimit(0.0f, 1.0f, peakL);
    levelR_ = juce::jlimit(0.0f, 1.0f, peakR);
    repaint();
}

void LedBarMeterComponent::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(juce::Colour(0xff0d0c0e));
    g.fillRoundedRectangle(b, 3.0f);

    constexpr int numSegs = 10;
    const float colW = (b.getWidth() - 9.0f) * 0.5f;
    const float segGap = 1.6f;
    const float segH = (b.getHeight() - 6.0f - segGap * (numSegs - 1)) / numSegs;

    auto drawCol = [&](float x, float lvl) {
        const float db = (lvl > 1.0e-5f) ? (20.0f * std::log10(lvl)) : -60.0f;
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 42.0f) / 45.0f);
        const int lit = static_cast<int>(std::lround(norm * numSegs));

        for (int i = 0; i < numSegs; ++i)
        {
            const float y = b.getBottom() - 3.0f - segH - static_cast<float>(i) * (segH + segGap);
            const juce::Colour onCol = (i >= 8) ? Palette::kLedRed
                                     : (i >= 6) ? Palette::kAmber
                                                : Palette::kLedGreen;
            g.setColour(i < lit ? onCol : onCol.withAlpha(0.14f));
            g.fillRoundedRectangle(x, y, colW, segH, 1.0f);
        }
    };

    drawCol(b.getX() + 3.0f, levelL_);
    drawCol(b.getX() + 6.0f + colW, levelR_);
}

// ============================================================================
// GrArcMeterComponent
// ============================================================================
void GrArcMeterComponent::setGainReductionDb(float grDb)
{
    grDb_ += (juce::jlimit(0.0f, 20.0f, grDb) - grDb_) * 0.35f;
    repaint();
}

void GrArcMeterComponent::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(Palette::kLcdBg);
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(Palette::kAmberDim.withAlpha(0.85f));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);

    const float cx = b.getCentreX();
    const float cy = b.getBottom() + b.getHeight() * 0.35f;
    const float r = b.getHeight() * 0.98f;
    constexpr float aStart = -0.78f;
    constexpr float aEnd = 0.78f;

    juce::Path arc;
    arc.addCentredArc(cx, cy, r, r, 0.0f, aStart, aEnd, true);
    g.setColour(Palette::kAmber.withAlpha(0.75f));
    g.strokePath(arc, juce::PathStrokeType(1.3f));

    const float labelsPos[] = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    const char* labelsTxt[] = { "20", "10", "5", "2", "0" };
    g.setFont(juce::Font(juce::FontOptions(7.5f, juce::Font::bold)));
    for (int i = 0; i < 5; ++i)
    {
        const float a = aStart + labelsPos[i] * (aEnd - aStart);
        g.setColour(Palette::kAmber);
        g.drawText(labelsTxt[i], static_cast<int>(cx + std::sin(a) * (r - 10.0f) - 9),
                   static_cast<int>(cy - std::cos(a) * (r - 10.0f) - 4), 18, 9,
                   juce::Justification::centred, false);
    }

    g.setColour(Palette::kAmberBright.withAlpha(0.85f));
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText("GR", b.toNearestInt().withTrimmedBottom(6), juce::Justification::centredBottom, false);

    // 0 dB sits on the right, 20 dB on the left.
    const float pos = 1.0f - (grDb_ / 20.0f);
    const float a = aStart + pos * (aEnd - aStart);
    g.setColour(Palette::kAmberBright);
    g.drawLine(cx, cy, cx + std::sin(a) * (r + 2.0f), cy - std::cos(a) * (r + 2.0f), 1.6f);
}

// ============================================================================
// TapeReelDisplay
// ============================================================================
void TapeReelDisplay::advance(bool running, float speedFactor)
{
    if (!running) return;
    angle_ += 0.015f * speedFactor;
    if (angle_ > juce::MathConstants<float>::twoPi)
        angle_ -= juce::MathConstants<float>::twoPi;
    repaint();
}

void TapeReelDisplay::drawReel(juce::Graphics& g, float cx, float cy, float radius) const
{
    // Tape pack underneath
    g.setColour(juce::Colour(0xff231b15));
    g.fillEllipse(cx - radius * 0.90f, cy - radius * 0.90f, radius * 1.8f, radius * 1.8f);

    // Brushed metal flange
    juce::ColourGradient rim(juce::Colour(0xff9c8f7d), cx - radius * 0.6f, cy - radius * 0.6f,
                             juce::Colour(0xff3e372f), cx + radius * 0.6f, cy + radius * 0.6f, true);
    g.setGradientFill(rim);
    g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    // 3 classic cutout windows rotating
    g.setColour(juce::Colour(0xff181310));
    for (int i = 0; i < 3; ++i)
    {
        const float a = angle_ + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 3.0f);
        juce::Path slot;
        slot.addCentredArc(cx, cy, radius * 0.63f, radius * 0.63f, 0.0f, a - 0.55f, a + 0.55f, true);
        g.strokePath(slot, juce::PathStrokeType(radius * 0.34f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Center hub + amber spindle cap
    g.setColour(juce::Colour(0xff22201f));
    g.fillEllipse(cx - radius * 0.24f, cy - radius * 0.24f, radius * 0.48f, radius * 0.48f);
    g.setColour(Palette::kAmber.withAlpha(0.75f));
    g.drawEllipse(cx - radius * 0.16f, cy - radius * 0.16f, radius * 0.32f, radius * 0.32f, 1.0f);
}

void TapeReelDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff120e0b));
    g.fillRoundedRectangle(b, 4.0f);

    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(b.reduced(1.0f), 3.5f);
        g.reduceClipRegion(clip);

        const float r = b.getHeight() * 0.68f;
        const float cy = b.getCentreY() + 10.0f;
        drawReel(g, b.getX() + b.getWidth() * 0.27f, cy, r);
        drawReel(g, b.getX() + b.getWidth() * 0.73f, cy, r);
    }

    g.setColour(Palette::kPanelBevelLight.withAlpha(0.55f));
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
    g.setColour(Palette::kLcdBg);
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(enabled_ ? Palette::kAmberDim : juce::Colour(0xff2a2520));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);

    const auto col = enabled_ ? Palette::kAmber : Palette::kAmberDim;
    g.setColour(col);
    g.setFont(juce::Font(juce::FontOptions(13.5f, juce::Font::bold)));
    g.drawText(modelName_, b.toNearestInt().withTrimmedTop(4).withHeight(18),
               juce::Justification::centred, false);

    // Stylized stepped amber waveform
    const float wy = b.getY() + 26.0f;
    const float wh = b.getHeight() - 32.0f;
    const float midY = wy + wh * 0.5f;
    constexpr int bars = 26;
    const float barW = (b.getWidth() - 16.0f) / bars;
    for (int i = 0; i < bars; ++i)
    {
        const float env = 0.2f + 0.8f * std::abs(std::sin(static_cast<float>(i) * 0.43f + (modelName_ == "MPC60" ? 1.1f : (modelName_ == "S950" ? 2.2f : 0.0f))));
        const float bh = std::max(2.0f, wh * env * (i % 3 == 0 ? 0.92f : 0.65f));
        g.setColour(col.withAlpha(0.35f + 0.65f * env));
        g.fillRect(b.getX() + 8.0f + static_cast<float>(i) * barW, midY - bh * 0.5f, barW - 1.2f, bh);
    }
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
    g.setColour(juce::Colour(0xff120c08));
    g.fillRoundedRectangle(b, 4.0f);

    const float intensity = enabled_ ? (0.35f + 0.65f * drive_) : 0.05f;
    for (int i = 0; i < 3; ++i)
    {
        const float cx = b.getX() + b.getWidth() * (0.24f + 0.26f * static_cast<float>(i));
        const float cy = b.getCentreY() + 2.0f;
        const float tw = 16.0f;
        const float th = b.getHeight() - 10.0f;

        // Warm filament halo
        juce::ColourGradient halo(Palette::kAmber.withAlpha(0.55f * intensity), cx, cy,
                                  juce::Colours::transparentBlack, cx + tw * 1.4f, cy + tw * 1.4f, true);
        g.setGradientFill(halo);
        g.fillEllipse(cx - tw * 1.5f, cy - th * 0.7f, tw * 3.0f, th * 1.4f);

        // Glass bulb
        g.setColour(juce::Colour(0xff2c221b).withAlpha(0.75f));
        g.fillRoundedRectangle(cx - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.45f);
        g.setColour(juce::Colour(0x40ffe7c2));
        g.drawRoundedRectangle(cx - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.45f, 0.8f);

        // Glowing core filament
        g.setColour(Palette::kAmberBright.withAlpha(intensity));
        g.fillRoundedRectangle(cx - 2.0f, cy - th * 0.28f, 4.0f, th * 0.56f, 2.0f);
    }

    g.setColour(Palette::kPanelBevelLight.withAlpha(0.55f));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);
}

// ============================================================================
// EqCurveDisplay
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

void EqCurveDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(Palette::kLcdBg);
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(Palette::kAmberDim.withAlpha(0.8f));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);

    // Subtle grid line at 0 dB
    g.setColour(Palette::kAmberDim.withAlpha(0.32f));
    g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 4.0f, b.getRight() - 4.0f);

    juce::Path curve;
    constexpr int pts = 48;
    for (int i = 0; i < pts; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(pts - 1);
        const float freq = 20.0f * std::pow(1000.0f, t); // 20 Hz .. 20 kHz log
        const float lowResp = lowDb_ / (1.0f + std::pow(freq / 120.0f, 2.0f));
        const float midDist = std::log2(freq / 950.0f);
        const float midResp = midDb_ * std::exp(-midDist * midDist * 0.9f);
        const float highResp = highDb_ / (1.0f + std::pow(5800.0f / freq, 2.0f));
        const float hpDrop = (hpfHz_ > 24.0f) ? (-12.0f * std::log2(std::max(1.0f, hpfHz_ / freq))) : 0.0f;
        const float lpDrop = (lpfHz_ < 19500.0f) ? (-12.0f * std::log2(std::max(1.0f, freq / lpfHz_))) : 0.0f;
        const float db = juce::jlimit(-14.0f, 14.0f, lowResp + midResp + highResp + hpDrop + lpDrop);

        const float x = b.getX() + 5.0f + t * (b.getWidth() - 10.0f);
        const float y = b.getCentreY() - (db / 15.0f) * (b.getHeight() * 0.42f);
        if (i == 0) curve.startNewSubPath(x, y);
        else curve.lineTo(x, y);
    }

    const auto col = enabled_ ? Palette::kAmber : Palette::kAmberDim;
    g.setColour(col.withAlpha(0.28f));
    g.strokePath(curve, juce::PathStrokeType(4.5f));
    g.setColour(col);
    g.strokePath(curve, juce::PathStrokeType(1.7f));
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
    phase_ += 0.08f + flutter * 0.14f;
    if (phase_ > juce::MathConstants<float>::twoPi * 8.0f)
        phase_ -= juce::MathConstants<float>::twoPi * 8.0f;
    repaint();
}

void MovementWaveDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour(Palette::kLcdBg);
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(Palette::kAmberDim.withAlpha(0.8f));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.0f);

    g.setColour(Palette::kAmberDim.withAlpha(0.30f));
    g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 4.0f, b.getRight() - 4.0f);

    juce::Path wave;
    constexpr int pts = 48;
    const float amp = 0.18f + (wow_ * 0.35f + flutter_ * 0.25f + drift_ * 0.20f) * 0.72f;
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

    const auto col = enabled_ ? Palette::kAmber : Palette::kAmberDim;
    g.setColour(col.withAlpha(0.28f));
    g.strokePath(wave, juce::PathStrokeType(4.0f));
    g.setColour(col);
    g.strokePath(wave, juce::PathStrokeType(1.6f));
}

// ============================================================================
// RoutingFlowDisplay
// ============================================================================
void RoutingFlowDisplay::setRoutingIndex(int routingIdx)
{
    if (routingIdx_ == routingIdx) return;
    routingIdx_ = routingIdx;
    repaint();
}

void RoutingFlowDisplay::paint(juce::Graphics& g)
{
    static const char* kShortNames[6] = { "TAPE", "SMPL", "SAT", "TONE", "DYN", "MOV" };
    static constexpr std::array<std::array<int, 6>, 6> kOrders{ {
        { 0, 1, 2, 3, 4, 5 },
        { 1, 0, 2, 3, 4, 5 },
        { 3, 4, 0, 2, 1, 5 },
        { 2, 4, 3, 0, 1, 5 },
        { 1, 5, 0, 3, 4, 2 },
        { 3, 0, 2, 4, 5, 1 }
    } };

    const auto b = getLocalBounds().toFloat();
    const auto& ord = kOrders[static_cast<size_t>(juce::jlimit(0, 5, routingIdx_))];
    const float chipW = 36.0f;
    const float gap = 11.0f;
    float x = b.getX() + 2.0f;
    const float y = b.getCentreY() - 9.0f;

    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    for (int i = 0; i < 6; ++i)
    {
        const auto chip = juce::Rectangle<float>(x, y, chipW, 18.0f);
        g.setColour(Palette::kLcdBg);
        g.fillRoundedRectangle(chip, 3.0f);
        g.setColour(Palette::kAmberDim);
        g.drawRoundedRectangle(chip, 3.0f, 0.9f);
        g.setColour(Palette::kAmber);
        g.drawText(kShortNames[ord[static_cast<size_t>(i)]], chip.toNearestInt(), juce::Justification::centred, false);

        if (i < 5)
        {
            g.setColour(Palette::kAmber.withAlpha(0.75f));
            g.drawArrow(juce::Line<float>(chip.getRight() + 1.5f, b.getCentreY(),
                                          chip.getRight() + gap - 1.5f, b.getCentreY()),
                        1.2f, 4.5f, 4.0f);
        }
        x += chipW + gap;
    }
}
} // namespace chonkbox::ui
