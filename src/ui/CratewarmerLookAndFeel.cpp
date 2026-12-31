#include "ui/CratewarmerLookAndFeel.h"

#include <cmath>
#include <cstdint>

namespace cratewarmer::ui
{
namespace
{
uint32_t fastHash(uint32_t x) noexcept
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
} // namespace

juce::Font makeRetroFont(float height, bool bold)
{
#if JUCE_MAC
    static const juce::String kMonoName("Menlo");
#elif JUCE_WINDOWS
    static const juce::String kMonoName("Consolas");
#else
    static const juce::String kMonoName = juce::Font::getDefaultMonospacedFontName();
#endif
    return juce::Font(juce::FontOptions(kMonoName, height, bold ? juce::Font::bold : juce::Font::plain));
}

void drawHardwareScrew(juce::Graphics& g, float cx, float cy, float radius)
{
    g.setColour(juce::Colour(0xaa070808));
    g.fillEllipse(cx - radius - 0.6f, cy - radius - 0.4f, (radius + 0.6f) * 2.0f, (radius + 0.6f) * 2.0f);

    juce::ColourGradient grad(juce::Colour(0xff4f5651), cx - radius * 0.55f, cy - radius * 0.55f,
                              juce::Colour(0xff191c1a), cx + radius * 0.55f, cy + radius * 0.55f, true);
    g.setGradientFill(grad);
    g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    // Subtle hex socket / slot
    g.setColour(juce::Colour(0xb0080a09));
    g.drawLine(cx - radius * 0.55f, cy - radius * 0.25f, cx + radius * 0.55f, cy + radius * 0.25f, 1.0f);
}

void drawMilkCrateLogo(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY() + 1.0f;
    const float sx = bounds.getWidth() * 0.42f;
    const float sy = bounds.getHeight() * 0.21f;
    const float h = bounds.getHeight() * 0.42f;

    // Ground contact shadow
    g.setColour(juce::Colour(0x70000000));
    g.fillEllipse(cx - sx * 0.95f, cy + h * 0.68f, sx * 1.9f, sy * 0.85f);

    // Key isometric 3D vertices
    const juce::Point<float> topN{ cx, cy - sy - h * 0.45f };
    const juce::Point<float> topE{ cx + sx, cy - h * 0.45f };
    const juce::Point<float> topS{ cx, cy + sy - h * 0.45f };
    const juce::Point<float> topW{ cx - sx, cy - h * 0.45f };

    const juce::Point<float> botE{ cx + sx, cy + h * 0.55f };
    const juce::Point<float> botS{ cx, cy + sy + h * 0.55f };
    const juce::Point<float> botW{ cx - sx, cy + h * 0.55f };

    // Dark recessed interior cavity
    juce::Path cavity;
    cavity.startNewSubPath(topN);
    cavity.lineTo(topE);
    cavity.lineTo(topS);
    cavity.lineTo(topW);
    cavity.closeSubPath();
    g.setColour(juce::Colour(0xff0b0f0c));
    g.fillPath(cavity);

    // Left front face (medium gunmetal)
    juce::Path leftFace;
    leftFace.startNewSubPath(topW);
    leftFace.lineTo(topS);
    leftFace.lineTo(botS);
    leftFace.lineTo(botW);
    leftFace.closeSubPath();
    g.setColour(juce::Colour(0xff2a322e));
    g.fillPath(leftFace);

    // Right front face (darker shaded side)
    juce::Path rightFace;
    rightFace.startNewSubPath(topS);
    rightFace.lineTo(topE);
    rightFace.lineTo(botE);
    rightFace.lineTo(botS);
    rightFace.closeSubPath();
    g.setColour(juce::Colour(0xff1c221f));
    g.fillPath(rightFace);

    // Cutout slats on left face (3 vertical bars + 1 horizontal cross)
    g.setColour(juce::Colour(0xff0f1411));
    for (int r = 0; r < 2; ++r)
    {
        for (int c = 0; c < 3; ++c)
        {
            const float u0 = 0.14f + static_cast<float>(c) * 0.27f;
            const float u1 = u0 + 0.17f;
            const float v0 = (r == 0) ? 0.30f : 0.62f;
            const float v1 = v0 + 0.22f;
            auto pt = [&](float u, float v) {
                const auto t = topW + (topS - topW) * u;
                const auto bt = botW + (botS - botW) * u;
                return t + (bt - t) * v;
            };
            juce::Path hole;
            hole.startNewSubPath(pt(u0, v0));
            hole.lineTo(pt(u1, v0));
            hole.lineTo(pt(u1, v1));
            hole.lineTo(pt(u0, v1));
            hole.closeSubPath();
            g.fillPath(hole);
        }
    }

    // Cutout slats on right face
    for (int r = 0; r < 2; ++r)
    {
        for (int c = 0; c < 3; ++c)
        {
            const float u0 = 0.14f + static_cast<float>(c) * 0.27f;
            const float u1 = u0 + 0.17f;
            const float v0 = (r == 0) ? 0.30f : 0.62f;
            const float v1 = v0 + 0.22f;
            auto pt = [&](float u, float v) {
                const auto t = topS + (topE - topS) * u;
                const auto bt = botS + (botE - botS) * u;
                return t + (bt - t) * v;
            };
            juce::Path hole;
            hole.startNewSubPath(pt(u0, v0));
            hole.lineTo(pt(u1, v0));
            hole.lineTo(pt(u1, v1));
            hole.lineTo(pt(u0, v1));
            hole.closeSubPath();
            g.fillPath(hole);
        }
    }

    // Subtle top molded rim & dusty phosphor green edge highlight
    g.setColour(Palette::kPhosphor.withAlpha(0.75f));
    g.strokePath(cavity, juce::PathStrokeType(1.3f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    g.setColour(Palette::kPhosphorDim.withAlpha(0.85f));
    g.drawLine(topW.x, topW.y, botW.x, botW.y, 1.0f);
    g.drawLine(topS.x, topS.y, botS.x, botS.y, 1.1f);
    g.drawLine(topE.x, topE.y, botE.x, botE.y, 1.0f);
    g.drawLine(botW.x, botW.y, botS.x, botS.y, 1.0f);
    g.drawLine(botS.x, botS.y, botE.x, botE.y, 1.0f);
}

juce::Image makeGrittySteelTexture(int width, int height)
{
    juce::Image img(juce::Image::ARGB, width, height, true);
    juce::Image::BitmapData data(img, juce::Image::BitmapData::writeOnly);

    for (int y = 0; y < height; ++y)
    {
        const uint32_t rowSeed = fastHash(static_cast<uint32_t>(y) * 9187U + 19U);
        const int rowBias = static_cast<int>(rowSeed % 5) - 2;
        for (int x = 0; x < width; ++x)
        {
            const uint32_t h = fastHash(static_cast<uint32_t>(x) * 374761393U + rowSeed * 668265263U);
            // Fine powder-coat speckle + occasional tiny brushed micro-scratch
            const int speckle = static_cast<int>(h % 13) - 6;
            const int scratch = ((h & 0x3ffU) == 0U) ? 8 : 0;
            const int base = 29 + rowBias + speckle + scratch;
            const auto r = static_cast<juce::uint8>(juce::jlimit(0, 255, base));
            const auto gr = static_cast<juce::uint8>(juce::jlimit(0, 255, base + 3));
            const auto b = static_cast<juce::uint8>(juce::jlimit(0, 255, base + 1));
            data.setPixelColour(x, y, juce::Colour(r, gr, b));
        }
    }
    return img;
}

void drawHardwarePanel(juce::Graphics& g,
                       juce::Rectangle<float> bounds,
                       float cornerRadius,
                       bool withScrews,
                       const juce::Image* steelTexture,
                       bool dimmed,
                       bool slightlyLighter)
{
    g.setColour(juce::Colour(0xaa000000));
    g.fillRoundedRectangle(bounds.translated(0.0f, 1.5f), cornerRadius);

    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(bounds, cornerRadius);
        g.reduceClipRegion(clip);

        if (steelTexture != nullptr && steelTexture->isValid())
            g.drawImage(*steelTexture, bounds, juce::RectanglePlacement::fillDestination);
        else
            g.fillAll(Palette::kPanelBase);

        if (slightlyLighter)
            g.fillAll(juce::Colour(0x14d4e0d8));
        if (dimmed)
            g.fillAll(juce::Colour(0x520a0d0b));

        juce::ColourGradient sheen(juce::Colour(0x16ffffff), bounds.getX(), bounds.getY(),
                                   juce::Colour(0x3a000000), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(sheen);
        g.fillRect(bounds);
    }

    g.setColour(Palette::kPanelBevelDark);
    g.drawRoundedRectangle(bounds.expanded(0.4f), cornerRadius, 1.2f);
    g.setColour(dimmed ? Palette::kPanelBevelLight.withAlpha(0.32f)
                       : Palette::kPanelBevelLight.withAlpha(0.75f));
    g.drawRoundedRectangle(bounds.reduced(0.6f), cornerRadius, 0.9f);

    if (withScrews)
    {
        const float inset = 7.5f;
        const float sr = 2.6f;
        drawHardwareScrew(g, bounds.getX() + inset, bounds.getY() + inset, sr);
        drawHardwareScrew(g, bounds.getRight() - inset, bounds.getY() + inset, sr);
        drawHardwareScrew(g, bounds.getX() + inset, bounds.getBottom() - inset, sr);
        drawHardwareScrew(g, bounds.getRight() - inset, bounds.getBottom() - inset, sr);
    }
}

CratewarmerLookAndFeel::CratewarmerLookAndFeel()
{
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff111714));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::kPhosphorDim);
    setColour(juce::PopupMenu::textColourId, Palette::kIvory);
    setColour(juce::PopupMenu::highlightedTextColourId, Palette::kPhosphorBright);
    setColour(juce::ComboBox::backgroundColourId, Palette::kLcdBg);
    setColour(juce::ComboBox::textColourId, Palette::kPhosphorBright);
    setColour(juce::ComboBox::outlineColourId, Palette::kPanelBevelLight);
    setColour(juce::ComboBox::arrowColourId, Palette::kPhosphor);
    setColour(juce::Slider::textBoxTextColourId, Palette::kPhosphor);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::TextEditor::backgroundColourId, Palette::kLcdBg);
    setColour(juce::TextEditor::textColourId, Palette::kPhosphorBright);
    setColour(juce::TextEditor::outlineColourId, Palette::kPhosphorDim);
    setColour(juce::TextEditor::focusedOutlineColourId, Palette::kPhosphor);
}

void CratewarmerLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                              int x, int y, int width, int height,
                                              float sliderPos,
                                              float rotaryStartAngle,
                                              float rotaryEndAngle,
                                              juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(2.0f);
    const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const bool isHero = (radius >= 34.0f);
    const bool enabled = slider.isEnabled();
    const float arcRadius = radius - (isHero ? 4.5f : 3.2f);
    const float arcThickness = isHero ? 4.0f : 2.2f;

    juce::Path trackArc;
    trackArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff272e2a));
    g.strokePath(trackArc, juce::PathStrokeType(arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (sliderPos > 0.002f)
    {
        juce::Path activeArc;
        activeArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        if (enabled)
        {
            g.setColour(Palette::kPhosphor.withAlpha(isHero ? 0.28f : 0.22f));
            g.strokePath(activeArc, juce::PathStrokeType(arcThickness + (isHero ? 5.0f : 3.0f),
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
        }
        g.setColour(enabled ? Palette::kPhosphor : Palette::kPhosphorDim.withAlpha(0.55f));
        g.strokePath(activeArc, juce::PathStrokeType(arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const int numTicks = isHero ? 15 : 9;
    for (int i = 0; i < numTicks; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(numTicks - 1);
        const float ta = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
        const float r1 = arcRadius - (isHero ? 5.0f : 3.6f);
        const float r2 = r1 - (isHero ? 3.2f : 1.7f);
        g.setColour((enabled && t <= sliderPos + 0.01f) ? Palette::kPhosphor.withAlpha(0.8f) : juce::Colour(0xff3d4540));
        g.drawLine(cx + std::sin(ta) * r1, cy - std::cos(ta) * r1,
                   cx + std::sin(ta) * r2, cy - std::cos(ta) * r2, 1.0f);
    }

    const float knobR = arcRadius - (isHero ? 9.5f : 5.5f);
    g.setColour(juce::Colour(0xb0000000));
    g.fillEllipse(cx - knobR, cy - knobR + (isHero ? 3.0f : 2.0f), knobR * 2.0f, knobR * 2.0f);

    juce::ColourGradient skirtGrad(juce::Colour(0xff49504c), cx - knobR * 0.45f, cy - knobR * 0.65f,
                                   juce::Colour(0xff101311), cx + knobR * 0.55f, cy + knobR * 0.7f, true);
    g.setGradientFill(skirtGrad);
    g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

    const float capR = knobR * 0.78f;
    const bool hovered = enabled && slider.isMouseOverOrDragging();
    if (hovered)
    {
        g.setColour(Palette::kPhosphor.withAlpha(isHero ? 0.24f : 0.20f));
        g.drawEllipse(cx - knobR - 1.5f, cy - knobR - 1.5f, (knobR + 1.5f) * 2.0f, (knobR + 1.5f) * 2.0f, 1.4f);
    }

    juce::ColourGradient capGrad(juce::Colour(isHero ? 0xff707873 : (hovered ? 0xff343c38 : 0xff2b312e)),
                                 cx - capR * 0.45f, cy - capR * 0.55f,
                                 juce::Colour(0xff121513), cx + capR * 0.55f, cy + capR * 0.6f, true);
    g.setGradientFill(capGrad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    g.setColour(hovered ? Palette::kPhosphor.withAlpha(0.55f) : juce::Colour(0x3ce5f2e8));
    g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.9f);

    const float ptrLen = capR * 0.80f;
    const float ptrStart = capR * 0.16f;
    const float sinA = std::sin(angle);
    const float cosA = -std::cos(angle);
    g.setColour(enabled ? Palette::kIvory : Palette::kIvoryDim);
    g.drawLine(cx + sinA * ptrStart, cy + cosA * ptrStart,
               cx + sinA * ptrLen, cy + cosA * ptrLen,
               isHero ? 2.5f : 1.8f);
}

void CratewarmerLookAndFeel::drawToggleButton(juce::Graphics& g,
                                              juce::ToggleButton& button,
                                              bool highlighted,
                                              bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool isOn = button.getToggleState();

    if (button.getComponentID() == "powerLed")
    {
        const float r = std::min(bounds.getWidth(), bounds.getHeight()) * 0.36f;
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();

        if (isOn)
        {
            g.setColour(Palette::kPhosphorGlow);
            g.fillEllipse(cx - r * 1.65f, cy - r * 1.65f, r * 3.3f, r * 3.3f);
        }

        // Recessed bezel + glowing dome LED
        g.setColour(juce::Colour(0xff0b0e0c));
        g.fillEllipse(cx - r - 1.5f, cy - r - 1.5f, (r + 1.5f) * 2.0f, (r + 1.5f) * 2.0f);

        juce::ColourGradient dome(isOn ? Palette::kPhosphorBright : juce::Colour(0xff3a423d),
                                  cx - r * 0.3f, cy - r * 0.35f,
                                  isOn ? Palette::kPhosphorDim : juce::Colour(0xff1d2220),
                                  cx + r * 0.5f, cy + r * 0.5f, true);
        g.setGradientFill(dome);
        g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);

        g.setColour(highlighted ? Palette::kPhosphorBright : juce::Colour(0xff4a534d));
        g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 0.9f);
        return;
    }

    // Standard hardware LED pill (BYPASS = red, greenPill = dusty phosphor green)
    const bool isGreenPill = (button.getComponentID() == "greenPill");
    const auto activeLed = isGreenPill ? Palette::kPhosphor : Palette::kWarnRed;
    const auto activeBg = isGreenPill ? juce::Colour(0xff14241a) : juce::Colour(0xff2b1a16);

    const auto pill = bounds.reduced(1.0f);
    g.setColour(isOn ? activeBg : Palette::kPanelRecessed);
    g.fillRoundedRectangle(pill, 4.0f);
    g.setColour(isOn ? activeLed : (highlighted ? Palette::kIvoryMuted : Palette::kPanelBevelLight));
    g.drawRoundedRectangle(pill, 4.0f, 1.0f);

    const float ledR = isGreenPill ? 2.8f : 3.2f;
    const float ledX = pill.getX() + (isGreenPill ? 9.0f : 10.0f);
    const float ledY = pill.getCentreY();
    if (isOn)
    {
        g.setColour(activeLed.withAlpha(0.35f));
        g.fillEllipse(ledX - 5.5f, ledY - 5.5f, 11.0f, 11.0f);
    }
    g.setColour(isOn ? activeLed : juce::Colour(0xff383f3b));
    g.fillEllipse(ledX - ledR, ledY - ledR, ledR * 2.0f, ledR * 2.0f);

    g.setColour(isOn ? Palette::kIvory : Palette::kIvoryMuted);
    g.setFont(makeRetroFont(isGreenPill ? 8.8f : 10.0f, true));
    g.drawText(button.getButtonText(),
               pill.withLeft(ledX + 6.5f).toNearestInt(),
               juce::Justification::centredLeft, false);
}

void CratewarmerLookAndFeel::drawComboBox(juce::Graphics& g,
                                          int width, int height,
                                          bool,
                                          int buttonX, int buttonY, int buttonW, int buttonH,
                                          juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(box.isEnabled() ? Palette::kLcdBg : juce::Colour(0xff101311));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(box.isEnabled() ? Palette::kPanelBevelLight : juce::Colour(0xff252a27));
    g.drawRoundedRectangle(bounds, 3.0f, 0.9f);

    juce::Path arrow;
    const float cx = static_cast<float>(buttonX) + static_cast<float>(buttonW) * 0.52f;
    const float cy = static_cast<float>(buttonY) + static_cast<float>(buttonH) * 0.5f;
    arrow.addTriangle(cx - 3.3f, cy - 1.6f, cx + 3.3f, cy - 1.6f, cx, cy + 2.6f);
    g.setColour(box.isEnabled() ? Palette::kPhosphor : Palette::kIvoryDim);
    g.fillPath(arrow);
}

juce::Font CratewarmerLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return makeRetroFont(9.5f, true);
}

juce::Font CratewarmerLookAndFeel::getPopupMenuFont()
{
    return makeRetroFont(11.0f, false);
}

void CratewarmerLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                                  juce::Button& button,
                                                  const juce::Colour& backgroundColour,
                                                  bool highlighted,
                                                  bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool isPill = (button.getComponentID() == "pill");
    const float radius = isPill ? (bounds.getHeight() * 0.5f) : 3.0f;
    const bool isOn = button.getToggleState();

    auto fill = backgroundColour;
    if (isOn)
        fill = Palette::kPhosphor;
    else if (down)
        fill = fill.brighter(0.18f);
    else if (highlighted)
        fill = fill.brighter(0.10f);

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, radius);
    g.setColour(isOn ? Palette::kPhosphorBright : (highlighted ? Palette::kPhosphorDim : Palette::kPanelBevelLight));
    g.drawRoundedRectangle(bounds, radius, 0.9f);
}

void CratewarmerLookAndFeel::drawButtonText(juce::Graphics& g,
                                            juce::TextButton& button,
                                            bool, bool)
{
    const bool isOn = button.getToggleState();
    g.setColour(isOn ? juce::Colour(0xff0b130d) : button.findColour(juce::TextButton::textColourOffId));
    g.setFont(makeRetroFont(9.8f, true));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(3, 1),
                     juce::Justification::centred, 1);
}

void CratewarmerLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(juce::Colour(0xff0d130f));
    g.setColour(Palette::kPhosphorDim);
    g.drawRect(0, 0, width, height, 1);
}

void CratewarmerLookAndFeel::drawBubble(juce::Graphics& g,
                                        juce::BubbleComponent&,
                                        const juce::Point<float>&,
                                        const juce::Rectangle<float>& body)
{
    g.setColour(Palette::kLcdBg);
    g.fillRoundedRectangle(body, 3.0f);
    g.setColour(Palette::kPhosphor);
    g.drawRoundedRectangle(body.reduced(0.5f), 3.0f, 1.0f);
}

juce::Font CratewarmerLookAndFeel::getSliderPopupFont(juce::Slider&)
{
    return makeRetroFont(10.0f, true);
}

juce::Rectangle<int> CratewarmerLookAndFeel::getTooltipBounds(const juce::String& tipText,
                                                              juce::Point<int> screenPos,
                                                              juce::Rectangle<int> parentArea)
{
    const auto font = makeRetroFont(10.5f, false);
    const int maxW = 280;
    juce::AttributedString s;
    s.setJustification(juce::Justification::centredLeft);
    s.append(tipText, font, Palette::kIvory);

    juce::TextLayout tl;
    tl.createLayout(s, static_cast<float>(maxW));

    const int w = std::min(maxW, static_cast<int>(std::ceil(tl.getWidth()))) + 18;
    const int h = static_cast<int>(std::ceil(tl.getHeight())) + 12;

    return juce::Rectangle<int>(screenPos.x + 12, screenPos.y + 18, w, h)
        .constrainedWithin(parentArea.reduced(4));
}

void CratewarmerLookAndFeel::drawTooltip(juce::Graphics& g,
                                         const juce::String& text,
                                         int width,
                                         int height)
{
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(juce::Colour(0xf20a130d));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(Palette::kPhosphor.withAlpha(0.9f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);

    juce::AttributedString s;
    s.setJustification(juce::Justification::centredLeft);
    s.append(text, makeRetroFont(10.5f, false), Palette::kIvory);

    juce::TextLayout tl;
    tl.createLayout(s, static_cast<float>(width - 16));
    tl.draw(g, bounds.reduced(8.0f, 5.0f));
}
} // namespace cratewarmer::ui
