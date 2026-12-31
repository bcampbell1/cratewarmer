#include "ui/HardwareDisplays.h"
#include "ui/CratewarmerLookAndFeel.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace cratewarmer::ui
{
namespace
{
// Piecewise-linear mapping matching the painted analog VU tick positions:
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

uint32_t nextDeterministicSeed(uint32_t cur) noexcept
{
    // Xorshift32 into [1, 9999]
    uint32_t x = cur ^ 0x9e3779b9U;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    int next = static_cast<int>(x % 9999U) + 1;
    if (next == static_cast<int>(cur))
        next = (next % 9999) + 1;
    return static_cast<uint32_t>(next);
}
} // namespace

// ============================================================================
// SegmentedSwitch (2- or 3-Way Tactile Radio Switch with Optional Vector Icons)
// ============================================================================
SegmentedSwitch::SegmentedSwitch(juce::StringArray labels, Style style, std::vector<int> valueMap)
    : labels_(std::move(labels)), valueMap_(std::move(valueMap)), style_(style)
{
    if (valueMap_.size() != static_cast<size_t>(labels_.size()))
    {
        valueMap_.clear();
        for (int i = 0; i < labels_.size(); ++i)
            valueMap_.push_back(i);
    }
    if (!valueMap_.empty())
        selectedValue_ = valueMap_.front();
}

void SegmentedSwitch::setSelectedValue(int value, bool notify)
{
    if (selectedValue_ == value)
        return;
    selectedValue_ = value;
    repaint();
    if (notify && onValueChanged)
        onValueChanged(selectedValue_);
}

int SegmentedSwitch::segmentAtX(float x) const noexcept
{
    const int n = labels_.size();
    if (n <= 0)
        return -1;
    const float segW = static_cast<float>(getWidth()) / static_cast<float>(n);
    return juce::jlimit(0, n - 1, static_cast<int>(std::floor(x / std::max(1.0f, segW))));
}

int SegmentedSwitch::valueToSegment(int value) const noexcept
{
    for (size_t i = 0; i < valueMap_.size(); ++i)
    {
        if (valueMap_[i] == value)
            return static_cast<int>(i);
    }
    return 0;
}

void SegmentedSwitch::mouseDown(const juce::MouseEvent& e)
{
    if (!isEnabled())
        return;
    const int seg = segmentAtX(e.position.x);
    if (seg >= 0 && seg < static_cast<int>(valueMap_.size()))
    {
        const int newVal = valueMap_[static_cast<size_t>(seg)];
        if (newVal != selectedValue_)
        {
            selectedValue_ = newVal;
            repaint();
            if (onValueChanged)
                onValueChanged(selectedValue_);
        }
    }
}

void SegmentedSwitch::mouseMove(const juce::MouseEvent& e)
{
    const int seg = segmentAtX(e.position.x);
    if (seg != hoverSeg_)
    {
        hoverSeg_ = seg;
        repaint();
    }
}

void SegmentedSwitch::mouseExit(const juce::MouseEvent&)
{
    if (hoverSeg_ != -1)
    {
        hoverSeg_ = -1;
        repaint();
    }
}

void SegmentedSwitch::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    const bool dark = (style_ != Style::LightTeal);
    const int n = labels_.size();
    if (n <= 0)
        return;

    // Outer recessed well
    g.setColour(dark ? juce::Colour(0xff1d2023) : juce::Colour(0xffc3bfb5));
    g.fillRoundedRectangle(b, 3.0f);

    const int activeSeg = valueToSegment(selectedValue_);
    const float segW = b.getWidth() / static_cast<float>(n);

    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(b, 3.0f);
        g.reduceClipRegion(clip);

        for (int i = 0; i < n; ++i)
        {
            const juce::Rectangle<float> segRect(b.getX() + static_cast<float>(i) * segW, b.getY(), segW, b.getHeight());
            const bool isActive = (i == activeSeg);
            const bool isHover = (i == hoverSeg_ && !isActive && isEnabled());

            if (isActive)
            {
                if (style_ == Style::DarkCrimson)
                {
                    juce::ColourGradient grad(juce::Colour(0xffce4138), segRect.getX(), segRect.getY(),
                                              juce::Colour(0xffbd372e), segRect.getX(), segRect.getBottom(), false);
                    g.setGradientFill(grad);
                }
                else if (dark)
                {
                    juce::ColourGradient grad(juce::Colour(0xff43484d), segRect.getX(), segRect.getY(),
                                              juce::Colour(0xff363b3f), segRect.getX(), segRect.getBottom(), false);
                    g.setGradientFill(grad);
                }
                else
                {
                    juce::ColourGradient grad(Palette::kComboTop, segRect.getX(), segRect.getY(),
                                              Palette::kDarkBandBot, segRect.getX(), segRect.getBottom(), false);
                    g.setGradientFill(grad);
                }
                g.fillRect(segRect);
            }
            else if (isHover)
            {
                g.setColour(dark ? juce::Colour(0x18ffffff) : juce::Colour(0x18000000));
                g.fillRect(segRect);
            }

            if (i > 0)
            {
                g.setColour(dark ? juce::Colour(0xff35393d) : juce::Colour(0xffa4a096));
                g.drawVerticalLine(static_cast<int>(std::round(segRect.getX())), b.getY() + 1.0f, b.getBottom() - 1.0f);
            }

            const juce::Colour txtCol = isActive
                                      ? (style_ == Style::DarkCrimson ? juce::Colour(0xfffaf7f0) : Palette::kTeal)
                                      : (dark ? juce::Colour(0xff8e9398) : juce::Colour(0xff4e5154));

            g.setColour(txtCol);
            const auto font = makeRetroFont(segW < 32.0f ? 7.7f : 8.4f, true);
            g.setFont(font);

            if (iconPainter)
            {
                const float iconW = (i == 0) ? 12.0f : (i == 1 ? 10.0f : 8.5f);
                const float txtW = juce::GlyphArrangement::getStringWidth(font, labels_[i]);
                const float gap = (segW < 32.0f) ? 1.8f : 2.5f;
                const float totalW = iconW + gap + txtW;
                const float startX = segRect.getCentreX() - totalW * 0.5f;
                const juce::Rectangle<float> iconRect(startX, segRect.getCentreY() - 5.0f, iconW, 10.0f);
                iconPainter(g, i, iconRect, txtCol);
                g.setColour(txtCol);
                g.drawText(labels_[i],
                           static_cast<int>(std::round(startX + iconW + gap)),
                           static_cast<int>(segRect.getY()),
                           static_cast<int>(std::ceil(txtW + 3.0f)),
                           static_cast<int>(segRect.getHeight()),
                           juce::Justification::centredLeft, false);
            }
            else
            {
                g.drawFittedText(labels_[i], segRect.reduced(2.0f, 1.0f).toNearestInt(),
                                 juce::Justification::centred, 1);
            }
        }
    }

    g.setColour(dark ? juce::Colour(0xff464b50) : Palette::kLightKeyBorder);
    g.drawRoundedRectangle(b, 3.0f, 1.0f);
}

// ============================================================================
// SemitoneStepper (`-  +0 st  +`)
// ============================================================================
SemitoneStepper::SemitoneStepper() = default;

void SemitoneStepper::setSemitones(int st)
{
    st = juce::jlimit(-12, 12, st);
    if (st != semitones_)
    {
        semitones_ = st;
        repaint();
    }
}

void SemitoneStepper::mouseMove(const juce::MouseEvent& e)
{
    const float w = static_cast<float>(getWidth());
    const int z = (e.position.x < 22.0f) ? 1 : (e.position.x > w - 22.0f ? 3 : 2);
    if (z != hoverZone_)
    {
        hoverZone_ = z;
        repaint();
    }
}

void SemitoneStepper::mouseExit(const juce::MouseEvent&)
{
    if (hoverZone_ != 0)
    {
        hoverZone_ = 0;
        repaint();
    }
}

void SemitoneStepper::mouseDown(const juce::MouseEvent& e)
{
    if (!isEnabled())
        return;

    const float w = static_cast<float>(getWidth());
    if (e.position.x < 22.0f)
    {
        draggingCenter_ = false;
        const int next = juce::jlimit(-12, 12, semitones_ - 1);
        if (next != semitones_)
        {
            semitones_ = next;
            repaint();
            if (onChanged) onChanged(semitones_);
        }
    }
    else if (e.position.x > w - 22.0f)
    {
        draggingCenter_ = false;
        const int next = juce::jlimit(-12, 12, semitones_ + 1);
        if (next != semitones_)
        {
            semitones_ = next;
            repaint();
            if (onChanged) onChanged(semitones_);
        }
    }
    else
    {
        draggingCenter_ = true;
        dragStartSt_ = semitones_;
        dragStartY_ = e.position.y;
    }
}

void SemitoneStepper::mouseDrag(const juce::MouseEvent& e)
{
    if (!draggingCenter_ || !isEnabled())
        return;
    const int delta = static_cast<int>(std::lround((dragStartY_ - e.position.y) / 9.0f));
    const int next = juce::jlimit(-12, 12, dragStartSt_ + delta);
    if (next != semitones_)
    {
        semitones_ = next;
        repaint();
        if (onChanged) onChanged(semitones_);
    }
}

void SemitoneStepper::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!isEnabled())
        return;
    const float w = static_cast<float>(getWidth());
    if (e.position.x >= 22.0f && e.position.x <= w - 22.0f)
    {
        semitones_ = 0;
        repaint();
        if (onChanged) onChanged(0);
    }
}

void SemitoneStepper::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    const float btnW = 22.0f;

    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(b, 3.0f);
    g.reduceClipRegion(clip);

    // Minus button
    const juce::Rectangle<float> leftR(b.getX(), b.getY(), btnW, b.getHeight());
    const juce::Rectangle<float> rightR(b.getRight() - btnW, b.getY(), btnW, b.getHeight());
    const juce::Rectangle<float> midR(b.getX() + btnW, b.getY(), b.getWidth() - btnW * 2.0f, b.getHeight());

    auto paintBtn = [&](juce::Rectangle<float> r, const char* sym, bool hov) {
        juce::ColourGradient grad(hov ? Palette::kLightKeyTop.brighter(0.05f) : Palette::kLightKeyTop,
                                  r.getX(), r.getY(),
                                  Palette::kLightKeyBot, r.getX(), r.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRect(r);
        g.setColour(Palette::kInkDark);
        g.setFont(makeRetroFont(12.0f, true));
        g.drawText(sym, r.toNearestInt(), juce::Justification::centred, false);
    };

    paintBtn(leftR, "-", hoverZone_ == 1);
    paintBtn(rightR, "+", hoverZone_ == 3);

    // Center teal-slate LCD readout
    g.setColour(Palette::kLcdBoxBg);
    g.fillRect(midR);
    g.setColour(juce::Colour(0xff2a3d42));
    g.drawVerticalLine(static_cast<int>(midR.getX()), b.getY(), b.getBottom());
    g.drawVerticalLine(static_cast<int>(midR.getRight()), b.getY(), b.getBottom());

    const juce::String valTxt = (semitones_ >= 0 ? "+" : "") + juce::String(semitones_) + " st";
    g.setColour(semitones_ == 0 ? Palette::kTeal : Palette::kAmber);
    g.setFont(makeRetroFont(9.0f, true));
    g.drawText(valTxt, midR.toNearestInt(), juce::Justification::centred, false);

    g.setColour(juce::Colour(0xff7c7970));
    g.drawRoundedRectangle(b, 3.0f, 1.0f);
}

// ============================================================================
// SeedRerollControl (`[ 1987 ] [ ↻ ]`)
// ============================================================================
SeedRerollControl::SeedRerollControl() = default;

void SeedRerollControl::setSeed(int seed)
{
    seed = juce::jlimit(1, 9999, seed);
    if (seed != seed_)
    {
        seed_ = seed;
        repaint();
    }
}

juce::Rectangle<float> SeedRerollControl::getLcdRect() const noexcept
{
    const auto b = getLocalBounds().toFloat();
    return { b.getX(), b.getY(), std::max(28.0f, b.getWidth() - 28.0f), b.getHeight() };
}

juce::Rectangle<float> SeedRerollControl::getRerollRect() const noexcept
{
    const auto b = getLocalBounds().toFloat();
    return { b.getRight() - 24.0f, b.getY(), 24.0f, b.getHeight() };
}

void SeedRerollControl::mouseMove(const juce::MouseEvent& e)
{
    const bool hov = getRerollRect().contains(e.position);
    if (hov != hoverReroll_)
    {
        hoverReroll_ = hov;
        repaint();
    }
}

void SeedRerollControl::mouseExit(const juce::MouseEvent&)
{
    if (hoverReroll_)
    {
        hoverReroll_ = false;
        repaint();
    }
}

void SeedRerollControl::mouseDown(const juce::MouseEvent& e)
{
    if (!isEnabled())
        return;

    if (getRerollRect().contains(e.position))
    {
        draggingLcd_ = false;
        seed_ = static_cast<int>(nextDeterministicSeed(static_cast<uint32_t>(seed_)));
        repaint();
        if (onChanged) onChanged(seed_);
    }
    else if (getLcdRect().contains(e.position))
    {
        draggingLcd_ = true;
        dragStartSeed_ = seed_;
        dragStartY_ = e.position.y;
    }
}

void SeedRerollControl::mouseDrag(const juce::MouseEvent& e)
{
    if (!draggingLcd_ || !isEnabled())
        return;
    const int delta = static_cast<int>(std::lround((dragStartY_ - e.position.y) * 4.0f));
    const int next = juce::jlimit(1, 9999, dragStartSeed_ + delta);
    if (next != seed_)
    {
        seed_ = next;
        repaint();
        if (onChanged) onChanged(seed_);
    }
}

void SeedRerollControl::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!isEnabled())
        return;
    if (getLcdRect().contains(e.position))
    {
        seed_ = 1987;
        repaint();
        if (onChanged) onChanged(1987);
    }
}

void SeedRerollControl::paint(juce::Graphics& g)
{
    const auto lcdR = getLcdRect().reduced(0.5f);
    const auto btnR = getRerollRect().reduced(0.5f);

    // LCD number badge
    g.setColour(Palette::kLcdBoxBg);
    g.fillRoundedRectangle(lcdR, 2.5f);
    g.setColour(juce::Colour(0xff2a3d42));
    g.drawRoundedRectangle(lcdR, 2.5f, 1.0f);
    g.setColour(Palette::kTeal);
    g.setFont(makeRetroFont(9.0f, true));
    g.drawText(juce::String(seed_), lcdR.toNearestInt(), juce::Justification::centred, false);

    // Tactile re-roll key with crisp vector circular refresh arrow
    juce::ColourGradient grad(hoverReroll_ ? Palette::kLightKeyTop.brighter(0.05f) : Palette::kLightKeyTop,
                              btnR.getX(), btnR.getY(),
                              Palette::kLightKeyBot, btnR.getX(), btnR.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(btnR, 3.0f);
    g.setColour(hoverReroll_ ? juce::Colour(0xff6b6860) : Palette::kLightKeyBorder);
    g.drawRoundedRectangle(btnR, 3.0f, 1.0f);

    const float cx = btnR.getCentreX();
    const float cy = btnR.getCentreY();
    const float r = 4.6f;
    juce::Path arc;
    arc.addCentredArc(cx, cy, r, r, 0.0f, 0.45f, juce::MathConstants<float>::twoPi - 0.55f, true);
    g.setColour(Palette::kInkDark);
    g.strokePath(arc, juce::PathStrokeType(1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Arrowhead at top-right of arc
    const float ax = cx + std::sin(0.45f) * r;
    const float ay = cy - std::cos(0.45f) * r;
    juce::Path head;
    head.addTriangle(ax - 2.2f, ay - 2.2f, ax + 2.4f, ay + 0.4f, ax - 1.2f, ay + 2.4f);
    g.fillPath(head);
}

// ============================================================================
// SpecBadgeDisplay
// ============================================================================
void SpecBadgeDisplay::setText(const juce::String& text)
{
    if (text_ != text)
    {
        text_ = text;
        repaint();
    }
}

void SpecBadgeDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(juce::Colour(0xffc6c2b8));
    g.fillRoundedRectangle(b, 3.0f);
    g.setColour(juce::Colour(0xffaaa69c));
    g.drawRoundedRectangle(b, 3.0f, 1.0f);

    g.setColour(juce::Colour(0xff545658));
    g.setFont(makeRetroFont(8.2f, true));
    g.drawFittedText(text_, b.reduced(4.0f, 1.0f).toNearestInt(), juce::Justification::centred, 1);
}

// ============================================================================
// VuMeterComponent (Vintage Cream Analog VU + Clickable `-18▾` Micro-Badge)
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
    const float vuDb = dbfs - refDb_;
    const float target = vuDbToDialPos(vuDb);
    const float coeff = (target > needlePos_) ? 0.36f : 0.22f;
    needlePos_ += (target - needlePos_) * coeff;
    repaint();
}

void VuMeterComponent::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);

    // Vintage cream backlit analog face
    juce::ColourGradient bg(Palette::kVuFaceLight, b.getCentreX(), b.getY(),
                            Palette::kVuFaceEdge, b.getCentreX(), b.getBottom(), false);
    g.setGradientFill(bg);
    g.fillRoundedRectangle(b, 3.5f);

    // Subtle top shadow inside bezel
    juce::ColourGradient topShad(juce::Colour(0x1f000000), b.getX(), b.getY(),
                                 juce::Colours::transparentBlack, b.getX(), b.getY() + 6.0f, false);
    g.setGradientFill(topShad);
    g.fillRoundedRectangle(b, 3.5f);

    const float cx = b.getCentreX();
    const float cy = b.getBottom() + b.getHeight() * 0.44f;
    const float r = b.getHeight() * 1.08f;
    constexpr float aStart = -0.78f;
    constexpr float aEnd = 0.78f;

    juce::Path arcNorm, arcRed;
    const float aZero = aStart + 0.78f * (aEnd - aStart);
    arcNorm.addCentredArc(cx, cy, r, r, 0.0f, aStart, aZero, true);
    arcRed.addCentredArc(cx, cy, r, r, 0.0f, aZero, aEnd, true);

    g.setColour(juce::Colour(0xff232629));
    g.strokePath(arcNorm, juce::PathStrokeType(1.3f));
    g.setColour(Palette::kCrimson);
    g.strokePath(arcRed, juce::PathStrokeType(2.2f));

    struct Tick { float pos; const char* txt; bool red; };
    const Tick ticks[] = {
        { 0.08f, "-20", false }, { 0.28f, "-10", false }, { 0.42f, "-7", false },
        { 0.54f, "-5", false },  { 0.66f, "-3", false },  { 0.78f, "0", false },
        { 0.94f, "+3", true }
    };
    g.setFont(makeRetroFont(6.5f, true));
    for (const auto& t : ticks)
    {
        const float a = aStart + t.pos * (aEnd - aStart);
        g.setColour(t.red ? Palette::kCrimson : juce::Colour(0xff3e4143));
        g.drawLine(cx + std::sin(a) * (r + 1.0f), cy - std::cos(a) * (r + 1.0f),
                   cx + std::sin(a) * (r - 3.6f), cy - std::cos(a) * (r - 3.6f), 0.95f);
        g.drawText(t.txt, static_cast<int>(cx + std::sin(a) * (r - 10.5f) - 10),
                   static_cast<int>(cy - std::cos(a) * (r - 10.5f) - 4), 20, 8,
                   juce::Justification::centred, false);
    }

    g.setColour(Palette::kInkDark);
    g.setFont(makeRetroFont(8.4f, true));
    g.drawText(channelLabel_, b.toNearestInt().withTrimmedTop(3), juce::Justification::centredTop, false);
    g.setFont(makeRetroFont(8.8f, true));
    g.drawText("vu", b.toNearestInt().withTrimmedBottom(5), juce::Justification::centredBottom, false);

    // Discoverable clickable `-18▾` micro-badge in bottom-right corner
    const juce::Rectangle<float> badge(b.getRight() - 30.0f, b.getBottom() - 15.0f, 26.0f, 11.5f);
    g.setColour(juce::Colour(0xffd7d2c3));
    g.fillRoundedRectangle(badge, 2.0f);
    g.setColour(juce::Colour(0xff9f9b8e));
    g.drawRoundedRectangle(badge, 2.0f, 0.75f);
    g.setColour(juce::Colour(0xff3b3d3f));
    g.setFont(makeRetroFont(6.3f, true));
    g.drawText(juce::String(static_cast<int>(std::lround(refDb_))) + "v",
               badge.toNearestInt(), juce::Justification::centred, false);

    // Crisp dark needle
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(b.reduced(1.0f), 2.5f);
        g.reduceClipRegion(clip);

        const float needleAngle = aStart + needlePos_ * (aEnd - aStart);
        const float nx = cx + std::sin(needleAngle) * (r + 3.0f);
        const float ny = cy - std::cos(needleAngle) * (r + 3.0f);
        g.setColour(juce::Colour(0x28000000));
        g.drawLine(cx + 1.0f, cy, nx + 1.0f, ny, 1.8f);
        g.setColour(needlePos_ >= 0.78f ? Palette::kCrimsonDark : juce::Colour(0xff1a1d1f));
        g.drawLine(cx, cy, nx, ny, 1.55f);
    }

    g.setColour(Palette::kVuBorder);
    g.drawRoundedRectangle(b, 3.5f, 1.0f);
}

// ============================================================================
// LedBarMeterComponent (Dark Bezel + Teal / Amber / Crimson LEDs + Peak Hold)
// ============================================================================
void LedBarMeterComponent::setLevels(float peakL, float peakR, float rmsL, float rmsR, float clipAmount)
{
    peakL_ = juce::jlimit(0.0f, 1.5f, peakL);
    peakR_ = juce::jlimit(0.0f, 1.5f, peakR);
    rmsL_ = juce::jlimit(0.0f, 1.5f, rmsL);
    rmsR_ = juce::jlimit(0.0f, 1.5f, rmsR);
    clipAmt_ = juce::jlimit(0.0f, 1.0f, clipAmount);

    if (peakL_ >= holdL_) { holdL_ = peakL_; holdTimerL_ = 48; }
    else if (holdTimerL_ > 0) { --holdTimerL_; }
    else { holdL_ *= 0.92f; }

    if (peakR_ >= holdR_) { holdR_ = peakR_; holdTimerR_ = 48; }
    else if (holdTimerR_ > 0) { --holdTimerR_; }
    else { holdR_ *= 0.92f; }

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
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(juce::Colour(0xff1b1f22));
    g.fillRoundedRectangle(b, 3.0f);
    g.setColour(juce::Colour(0xff2c3135));
    g.drawRoundedRectangle(b, 3.0f, 1.0f);

    const float barTop = b.getY() + 6.0f;
    const float barBottom = b.getBottom() - 14.0f;
    const float barH = std::max(14.0f, barBottom - barTop);

    constexpr int numSegs = 16;
    const float colW = (b.getWidth() - 14.0f) * 0.5f;
    const float segGap = 2.0f;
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
            const bool isTopRed = (i >= 14);
            const bool isAmber = (i >= 11 && i < 14);
            const juce::Colour onCol = isTopRed ? Palette::kCrimsonBright
                                     : (isAmber ? Palette::kAmber : juce::Colour(0xff77e5d3));

            if (i == holdSeg)
                g.setColour(isTopRed ? Palette::kCrimsonBright : Palette::kWordmarkLight);
            else if (i < rmsLit)
                g.setColour(onCol);
            else if (i < peakLit)
                g.setColour(onCol.withAlpha(0.36f));
            else if (isTopRed)
                g.setColour(clipLatched_ ? Palette::kCrimsonBright.withAlpha(0.65f) : juce::Colour(0xff442523));
            else
                g.setColour(juce::Colour(0xff2b3034));

            g.fillRoundedRectangle(x, y, colW, segH, 1.2f);
        }
    };

    const float xL = b.getX() + 5.0f;
    const float xR = b.getRight() - 5.0f - colW;
    drawCol(xL, peakL_, rmsL_, holdL_);
    drawCol(xR, peakR_, rmsR_, holdR_);

    g.setColour(juce::Colour(0xff92989d));
    g.setFont(makeRetroFont(7.4f, true));
    g.drawText("l", static_cast<int>(xL), static_cast<int>(barBottom + 2.0f), static_cast<int>(colW), 10,
               juce::Justification::centred, false);
    g.drawText("r", static_cast<int>(xR), static_cast<int>(barBottom + 2.0f), static_cast<int>(colW), 10,
               juce::Justification::centred, false);
}

// ============================================================================
// OutputTelemetryDisplay (Clean Backlit Teal-Slate Digital Readout)
// ============================================================================
void OutputTelemetryDisplay::setTelemetry(float peakLinear,
                                          float rmsLinear,
                                          float autoGainDb,
                                          float clipAmount,
                                          int autoGainMode,
                                          bool softClipOn)
{
    peakInstDb_ = (peakLinear > 1.0e-5f) ? (20.0f * std::log10(peakLinear)) : -60.0f;
    rmsDb_ = (rmsLinear > 1.0e-5f) ? (20.0f * std::log10(rmsLinear)) : -60.0f;
    autoGainDb_ = autoGainDb;
    clipAmt_ = clipAmount;
    autoGainMode_ = autoGainMode;
    softClipOn_ = softClipOn;

    if (peakInstDb_ >= peakHoldDb_) { peakHoldDb_ = peakInstDb_; peakHoldTimer_ = 60; }
    else if (peakHoldTimer_ > 0) { --peakHoldTimer_; }
    else { peakHoldDb_ = std::max(peakInstDb_, peakHoldDb_ - 0.65f); }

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
    drawLcdWell(g, b, 3.0f, true);
    if (clipLatched_)
    {
        g.setColour(Palette::kCrimsonBright.withAlpha(0.85f));
        g.drawRoundedRectangle(b, 3.0f, 1.0f);
    }

    const auto formatDb = [](float db) -> juce::String {
        if (db <= -59.0f) return "-inf";
        return (db >= 0.0f ? "+" : "") + juce::String(db, 1);
    };

    const int x = static_cast<int>(b.getX()) + 7;
    const int halfW = (static_cast<int>(b.getWidth()) - 14) / 2;
    const int y0 = static_cast<int>(b.getY()) + 3;
    const int y1 = y0 + 13;

    g.setFont(makeRetroFont(8.1f, true));

    const bool hotPeak = peakHoldDb_ >= -0.6f;
    g.setColour(hotPeak ? Palette::kCrimsonBright : Palette::kTealBright);
    g.drawText("pk " + formatDb(peakHoldDb_) + " db", x, y0, halfW, 13, juce::Justification::centredLeft, false);

    g.setColour(Palette::kTeal);
    g.drawText("rms " + formatDb(rmsDb_) + " db", x + halfW, y0, halfW, 13, juce::Justification::centredRight, false);

    const bool hasSig = (rmsDb_ > -52.0f && peakInstDb_ > -52.0f);
    const float crestDb = hasSig ? juce::jlimit(0.0f, 36.0f, peakInstDb_ - rmsDb_) : 0.0f;
    g.setColour(Palette::kTealMuted);
    g.drawText(hasSig ? ("crest " + juce::String(crestDb, 1) + " db") : "crest --.- db",
               x, y1, halfW + 4, 13, juce::Justification::centredLeft, false);

    if (clipAmt_ > 0.06f && softClipOn_)
    {
        g.setColour(Palette::kAmber);
        g.drawText("soft ceil", x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
    }
    else if (autoGainMode_ > 0)
    {
        const juce::String modePrefix = (autoGainMode_ == 1) ? "pnch " : "0db ";
        const juce::String agTxt = modePrefix + juce::String(autoGainDb_ >= 0.0f ? "+" : "") + juce::String(autoGainDb_, 1) + "db";
        g.setColour(autoGainMode_ == 1 ? Palette::kAmber : Palette::kTeal);
        g.drawText(agTxt, x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
    }
    else
    {
        g.setColour(Palette::kTealDim);
        g.drawText("auto off", x + halfW, y1, halfW, 13, juce::Justification::centredRight, false);
    }
}

// ============================================================================
// GrArcMeterComponent (Sleek Horizontal Recessed Teal/Crimson GR Bar: 20..0 dB)
// ============================================================================
void GrArcMeterComponent::setState(float grDb, bool enabled)
{
    const float target = juce::jlimit(0.0f, 20.0f, enabled ? grDb : 0.0f);
    grDb_ += (target - grDb_) * 0.35f;
    enabled_ = enabled;

    if (grDb_ >= grPeak_) { grPeak_ = grDb_; peakHoldFrames_ = 28; }
    else if (peakHoldFrames_ > 0) { --peakHoldFrames_; }
    else { grPeak_ = std::max(grDb_, grPeak_ - 0.35f); }

    repaint();
}

void GrArcMeterComponent::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawLcdWell(g, b, 3.0f, enabled_);

    const auto lblCol = enabled_ ? Palette::kTealMuted : Palette::kTealDim;
    g.setFont(makeRetroFont(7.6f, true));
    g.setColour(lblCol);
    g.drawText("gr db", static_cast<int>(b.getX()) + 8, static_cast<int>(b.getY()) + 4,
               static_cast<int>(b.getWidth()) - 16, 12, juce::Justification::centredRight, false);

    if (enabled_ && grDb_ > 0.1f)
    {
        g.setColour(Palette::kTeal);
        g.drawText("-" + juce::String(grDb_, 1) + " db",
                   static_cast<int>(b.getX()) + 8, static_cast<int>(b.getY()) + 4,
                   70, 12, juce::Justification::centredLeft, false);
    }

    // Horizontal recessed GR track (fills right-to-left from 0 dB toward 20 dB!)
    const juce::Rectangle<float> track(b.getX() + 10.0f, b.getY() + 25.0f, b.getWidth() - 20.0f, 9.5f);
    g.setColour(juce::Colour(0xff1e3b40));
    g.fillRoundedRectangle(track, 2.0f);

    const float frac = juce::jlimit(0.0f, 1.0f, grDb_ / 20.0f);
    const float fillW = track.getWidth() * frac;
    if (enabled_ && fillW > 1.0f)
    {
        const float fillX = track.getRight() - fillW;
        g.setColour(Palette::kTeal);
        g.fillRoundedRectangle(fillX, track.getY(), fillW, track.getHeight(), 2.0f);

        // Crimson leading edge peak marker
        const float pkFrac = juce::jlimit(0.0f, 1.0f, grPeak_ / 20.0f);
        const float pkX = std::max(track.getX(), track.getRight() - track.getWidth() * pkFrac - 4.0f);
        g.setColour(Palette::kCrimsonBright);
        g.fillRect(pkX, track.getY(), 4.5f, track.getHeight());
    }

    // Crisp scale labels: 20   12   8   4   0
    const float scaleY = track.getBottom() + 6.0f;
    g.setFont(makeRetroFont(7.0f, true));
    struct Mark { float fracFromLeft; const char* txt; bool bright; };
    const Mark marks[] = {
        { 0.00f, "20", false }, { 0.25f, "12", false }, { 0.50f, "8", false },
        { 0.75f, "4", false },  { 1.00f, "0", true }
    };
    for (const auto& m : marks)
    {
        g.setColour(m.bright && enabled_ ? Palette::kTealBright : lblCol);
        const int mx = static_cast<int>(track.getX() + m.fracFromLeft * track.getWidth());
        const auto just = (m.fracFromLeft <= 0.01f) ? juce::Justification::centredLeft
                        : (m.fracFromLeft >= 0.99f) ? juce::Justification::centredRight
                                                    : juce::Justification::centred;
        const int rx = (m.fracFromLeft <= 0.01f) ? mx : (m.fracFromLeft >= 0.99f ? mx - 20 : mx - 10);
        g.drawText(m.txt, rx, static_cast<int>(scaleY), 20, 10, just, false);
    }
}

// ============================================================================
// TapeReelDisplay (MPC60 II Teal-Slate LCD Reels + Ribbon + Crimson Head Glow)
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
    const auto flangeCol = enabled_ ? juce::Colour(0xff183238) : juce::Colour(0xff152428);
    const auto rimCol = enabled_ ? juce::Colour(0xff53918a) : Palette::kTealDim;

    g.setColour(flangeCol);
    g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    g.setColour(rimCol);
    g.drawEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.2f);

    // 3 rotating spokes
    g.setColour(enabled_ ? Palette::kTealMuted.withAlpha(0.75f) : Palette::kTealDim.withAlpha(0.45f));
    for (int i = 0; i < 3; ++i)
    {
        const float a = angle_ + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 3.0f);
        g.drawLine(cx + std::cos(a) * (radius * 0.34f), cy + std::sin(a) * (radius * 0.34f),
                   cx + std::cos(a) * (radius * 0.85f), cy + std::sin(a) * (radius * 0.85f), 1.35f);
    }

    // Center hub
    g.setColour(juce::Colour(0xff112428));
    g.fillEllipse(cx - radius * 0.29f, cy - radius * 0.29f, radius * 0.58f, radius * 0.58f);
    g.setColour(enabled_ ? Palette::kTeal : Palette::kTealDim);
    g.drawEllipse(cx - radius * 0.29f, cy - radius * 0.29f, radius * 0.58f, radius * 0.58f, 1.2f);
}

void TapeReelDisplay::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawLcdWell(g, b, 3.0f, enabled_);

    const float r = std::min(16.5f, b.getHeight() * 0.28f);
    const float cy = b.getY() + b.getHeight() * 0.45f;
    const float leftX = b.getX() + b.getWidth() * 0.30f;
    const float rightX = b.getX() + b.getWidth() * 0.70f;
    const float rollerY = b.getBottom() - 10.5f;
    const float shimmer = enabled_ ? (std::sin(flutterPhase_) * headGlow_ * 0.9f) : 0.0f;

    juce::Path ribbon;
    ribbon.startNewSubPath(leftX - r * 0.8f, cy + r * 0.55f);
    ribbon.lineTo(b.getX() + b.getWidth() * 0.35f, rollerY);
    ribbon.lineTo(b.getCentreX(), rollerY - 2.0f + shimmer);
    ribbon.lineTo(b.getX() + b.getWidth() * 0.65f, rollerY);
    ribbon.lineTo(rightX + r * 0.8f, cy + r * 0.55f);
    g.setColour(enabled_ ? juce::Colour(0xff7ad6c6) : Palette::kTealDim);
    g.strokePath(ribbon, juce::PathStrokeType(1.4f));

    drawReel(g, leftX, cy, r);
    drawReel(g, rightX, cy, r);

    // Center record/repro head block with crimson active LED
    const juce::Rectangle<float> headRect(b.getCentreX() - 7.5f, b.getBottom() - 11.5f, 15.0f, 7.0f);
    g.setColour(juce::Colour(0xff213539));
    g.fillRoundedRectangle(headRect, 1.5f);
    if (enabled_)
    {
        g.setColour(Palette::kCrimsonBright.withAlpha(0.55f + 0.45f * headGlow_));
        g.fillRect(b.getCentreX() - 3.5f, headRect.getY() + 2.0f, 7.0f, 2.2f);
    }
}

// ============================================================================
// SamplerLcdDisplay (Clean MPC60 II Teal-Slate Live Waveform)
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
    drawLcdWell(g, b, 3.0f, enabled_);

    const auto col = enabled_ ? Palette::kTeal : Palette::kTealDim;
    g.setColour(col);
    g.setFont(makeRetroFont(9.4f, true));
    g.drawText(modelName_.toLowerCase(),
               static_cast<int>(b.getX()) + 7, static_cast<int>(b.getY()) + 3,
               static_cast<int>(b.getWidth() * 0.55f), 14,
               juce::Justification::centredLeft, false);

    g.setColour(enabled_ ? Palette::kAmber : Palette::kTealDim);
    g.setFont(makeRetroFont(7.6f, true));
    const float resSt = -resample_ * 12.0f;
    const juce::String badge = (resample_ > 0.05f)
                             ? (juce::String(static_cast<int>(std::lround(bits_))) + "b " + juce::String(resSt, 1) + "st")
                             : (juce::String(static_cast<int>(std::lround(bits_))) + "b " + juce::String(rateKhz_, 0) + "k");
    g.drawText(badge,
               static_cast<int>(b.getCentreX()), static_cast<int>(b.getY()) + 4,
               static_cast<int>(b.getWidth() * 0.5f) - 7, 13,
               juce::Justification::centredRight, false);

    const float wy = b.getY() + 20.0f;
    const float wh = b.getHeight() - 24.0f;
    const float midY = wy + wh * 0.5f;
    g.setColour(Palette::kLcdGrid);
    g.drawHorizontalLine(static_cast<int>(midY), b.getX() + 6.0f, b.getRight() - 6.0f);

    float maxAbs = 0.0f;
    for (float s : wave_)
        maxAbs = std::max(maxAbs, std::abs(s));
    const float visualGain = (maxAbs > 0.002f) ? std::clamp(0.76f / std::max(0.14f, maxAbs), 1.0f, 5.5f) : 1.0f;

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

    g.setColour(enabled_ ? Palette::kTeal : Palette::kTealDim);
    g.strokePath(trace, juce::PathStrokeType(1.5f));
}

// ============================================================================
// TubeGlowDisplay (Teal-Slate Tube Envelopes + Crimson/Amber Filaments)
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
    drawLcdWell(g, b, 3.0f, enabled_);

    const float intensity = enabled_ ? juce::jlimit(0.32f, 1.0f, 0.38f + 0.38f * drive_ + 0.34f * liveGlow_) : 0.0f;
    for (int i = 0; i < 3; ++i)
    {
        const float cx = b.getX() + b.getWidth() * (0.24f + 0.26f * static_cast<float>(i));
        const float cy = b.getCentreY();
        const float tw = 18.0f;
        const float th = b.getHeight() - 20.0f;

        g.setColour(juce::Colour(0xff193338));
        g.fillRoundedRectangle(cx - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.5f);
        g.setColour(enabled_ ? juce::Colour(0xff3f6d72) : Palette::kTealDim);
        g.drawRoundedRectangle(cx - tw * 0.5f, cy - th * 0.5f, tw, th, tw * 0.5f, 1.1f);

        const auto filCol = (i == 1) ? Palette::kAmber : Palette::kCrimsonBright;
        const float fh = th * ((i == 1) ? 0.72f : 0.58f);
        if (enabled_)
        {
            g.setColour(filCol.withAlpha(0.24f * intensity));
            g.fillRoundedRectangle(cx - 5.0f, cy - fh * 0.5f - 1.5f, 10.0f, fh + 3.0f, 4.0f);
        }
        g.setColour(enabled_ ? filCol.withAlpha(intensity) : juce::Colour(0xff2b3e42));
        g.fillRoundedRectangle(cx - 3.0f, cy - fh * 0.5f, 6.0f, fh, 3.0f);
    }
}

// ============================================================================
// EqCurveDisplay (Interactive Draggable Nodes + Live 24-Band Teal Spectrum)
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
    drawLcdWell(g, b, 3.0f, enabled_);

    // Clean recessed grid
    g.setColour(Palette::kLcdGrid.withAlpha(enabled_ ? 0.85f : 0.4f));
    for (int i = 1; i < 4; ++i)
    {
        const float gx = b.getX() + b.getWidth() * (static_cast<float>(i) / 4.0f);
        g.drawVerticalLine(static_cast<int>(gx), b.getY() + 3.0f, b.getBottom() - 3.0f);
    }
    g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 4.0f, b.getRight() - 4.0f);

    // Live 24-band aqua-mint spectrum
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

        g.setColour(Palette::kTeal.withAlpha(enabled_ ? 0.16f : 0.06f));
        g.fillPath(specFill);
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

    g.setColour(enabled_ ? Palette::kTeal : Palette::kTealDim);
    g.strokePath(curve, juce::PathStrokeType(1.65f));

    for (int i = 0; i < 3; ++i)
    {
        const auto p = getNodePos(i);
        const float nr = (activeNode_ == i) ? 4.4f : 3.2f;
        const auto nodeCol = !enabled_ ? Palette::kTealDim
                           : (i == 1 ? Palette::kCrimsonBright : Palette::kTealBright);
        g.setColour(nodeCol);
        g.fillEllipse(p.x - nr, p.y - nr, nr * 2.0f, nr * 2.0f);
    }
}

// ============================================================================
// MovementWaveDisplay (Clean Teal-Slate Oscilloscope + Dust Sparkle Glints)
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
    drawLcdWell(g, b, 3.0f, enabled_);

    g.setColour(Palette::kLcdGrid);
    g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 5.0f, b.getRight() - 5.0f);

    juce::Path wave;
    constexpr int pts = 48;
    const float amp = enabled_ ? (0.14f + (wow_ * 0.36f + flutter_ * 0.25f + drift_ * 0.20f) * 0.78f) : 0.08f;
    for (int i = 0; i < pts; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(pts - 1);
        const float w = std::sin(t * 14.0f + phase_ * 0.45f) * (0.55f + wow_ * 0.5f)
                      + std::sin(t * 32.0f + phase_ * 1.4f) * flutter_ * 0.55f;
        const float x = b.getX() + 6.0f + t * (b.getWidth() - 12.0f);
        const float y = b.getCentreY() - w * amp * (b.getHeight() * 0.38f);
        if (i == 0) wave.startNewSubPath(x, y);
        else wave.lineTo(x, y);
    }

    g.setColour(enabled_ ? Palette::kTeal : juce::Colour(0xff4d7e7a));
    g.strokePath(wave, juce::PathStrokeType(1.45f));

    if (enabled_ && sparkle_ > 0.08f)
    {
        const float sx = b.getX() + 10.0f + std::fmod(phase_ * 37.3f, b.getWidth() - 20.0f);
        const float sy = b.getY() + 10.0f + std::fmod(phase_ * 19.7f, b.getHeight() - 20.0f);
        const float sr = 1.6f + 2.0f * sparkle_;
        g.setColour(Palette::kAmber.withAlpha(juce::jlimit(0.0f, 0.9f, sparkle_)));
        g.fillEllipse(sx - sr * 0.5f, sy - sr * 0.5f, sr, sr);
    }
}

// ============================================================================
// PitchTunerDisplay (Clean MPC60 II Teal-Slate Key & Pitch Readout)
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
    drawLcdWell(g, b, 3.0f, enabled_);

    static constexpr const char* kKeys[12] = { "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" };
    auto formatMidi = [](int midi) -> juce::String {
        if (midi < 12 || midi > 108) return "--";
        const int pc = ((midi % 12) + 12) % 12;
        const int oct = (midi / 12) - 1;
        return juce::String(kKeys[pc]) + juce::String(oct);
    };

    const auto mainCol = enabled_ ? Palette::kTeal : Palette::kTealDim;
    const auto hiCol = enabled_ ? Palette::kTealBright : Palette::kTealDim;
    const auto subCol = enabled_ ? Palette::kTealMuted : Palette::kTealDim.withAlpha(0.75f);

    const int x = static_cast<int>(b.getX()) + 8;
    const int w = static_cast<int>(b.getWidth()) - 16;
    const int y0 = static_cast<int>(b.getY()) + 5;

    g.setFont(makeRetroFont(8.6f, true));
    juce::String keyTxt = "est: --";
    if (enabled_ && detectedKey_ >= 0 && detectedKey_ < 12)
        keyTxt = "est: " + juce::String(kKeys[detectedKey_]) + (detectedMinor_ ? " min" : " maj");

    g.setColour(mainCol);
    g.drawText(keyTxt, x, y0, w / 2 + 8, 13, juce::Justification::centredLeft, false);

    if (modeIdx_ == 2)
    {
        const juce::String snapTxt = (enabled_ && tuneInMidi_ >= 0)
            ? (formatMidi(tuneInMidi_) + " -> " + formatMidi(tuneOutMidi_))
            : "snap: --";
        g.setColour(enabled_ && tuneInMidi_ >= 0 ? hiCol : subCol);
        g.drawText(snapTxt, x + w / 2 - 4, y0, w / 2 + 4, 13, juce::Justification::centredRight, false);

        const float meterY = b.getBottom() - 9.0f;
        const float meterX0 = b.getX() + 10.0f;
        const float meterX1 = b.getRight() - 10.0f;
        const float midX = 0.5f * (meterX0 + meterX1);
        g.setColour(Palette::kLcdGrid);
        g.drawHorizontalLine(static_cast<int>(meterY), meterX0, meterX1);
        g.drawVerticalLine(static_cast<int>(midX), meterY - 4.0f, meterY + 4.0f);

        if (enabled_ && tuneInMidi_ >= 0)
        {
            const float normErr = juce::jlimit(-1.0f, 1.0f, tuneCentsErr_ / 50.0f);
            const float nx = midX + normErr * (0.5f * (meterX1 - meterX0));
            const bool locked = std::abs(tuneCentsErr_) < 8.0f;
            g.setColour(locked ? Palette::kTeal : Palette::kAmber);
            g.fillEllipse(nx - 3.0f, meterY - 3.0f, 6.0f, 6.0f);
        }
    }
    else
    {
        const int st = static_cast<int>(std::lround(semi_));
        const int ct = static_cast<int>(std::lround(cents_));
        const juce::String shiftTxt = (st >= 0 ? "+" : "") + juce::String(st) + "st "
                                    + (ct >= 0 ? "+" : "") + juce::String(ct) + "c";
        g.setColour(hiCol);
        g.drawText(shiftTxt, x + w / 2 - 8, y0, w / 2 + 8, 13, juce::Justification::centredRight, false);

        const juce::String fmtTxt = "fmt " + juce::String(formant_ > 0.05f ? "+" : "") + juce::String(formant_, 1) + " st";
        const juce::String modeTxt = (modeIdx_ == 0) ? "vintage grain" : "spectral clean";
        g.setFont(makeRetroFont(7.6f, true));
        g.setColour(subCol);
        g.drawText(modeTxt, x, y0 + 17, w / 2 + 8, 12, juce::Justification::centredLeft, false);
        g.setColour(enabled_ ? Palette::kAmber : Palette::kTealDim);
        g.drawText(fmtTxt, x + w / 2 - 4, y0 + 17, w / 2 + 4, 12, juce::Justification::centredRight, false);
    }
}
} // namespace cratewarmer::ui
