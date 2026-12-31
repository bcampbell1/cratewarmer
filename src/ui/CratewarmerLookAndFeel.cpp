#include "ui/CratewarmerLookAndFeel.h"

#include <cmath>
#include <cstdint>

namespace chonkbox::ui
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

void drawHardwareScrew(juce::Graphics& g, float cx, float cy, float radius)
{
    g.setColour(juce::Colour(0xff080809));
    g.fillEllipse(cx - radius - 0.5f, cy - radius - 0.5f, (radius + 0.5f) * 2.0f, (radius + 0.5f) * 2.0f);

    juce::ColourGradient grad(juce::Colour(0xff4e4b48), cx - radius * 0.6f, cy - radius * 0.6f,
                              juce::Colour(0xff1a191b), cx + radius * 0.6f, cy + radius * 0.6f, true);
    g.setGradientFill(grad);
    g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    g.setColour(juce::Colour(0xaa0a0a0c));
    g.drawLine(cx - radius * 0.58f, cy - radius * 0.25f, cx + radius * 0.58f, cy + radius * 0.25f, 1.1f);
}

juce::Image makeBrushedMetalTexture(int width, int height)
{
    juce::Image img(juce::Image::ARGB, width, height, true);
    juce::Image::BitmapData data(img, juce::Image::BitmapData::writeOnly);

    for (int y = 0; y < height; ++y)
    {
        const uint32_t rowSeed = fastHash(static_cast<uint32_t>(y) * 9187U + 13U);
        const int rowBias = static_cast<int>(rowSeed % 9) - 4;
        for (int x = 0; x < width; ++x)
        {
            const uint32_t grain = fastHash(static_cast<uint32_t>(x) * 31U + rowSeed);
            const int speckle = static_cast<int>(grain % 5) - 2;
            const int v = juce::jlimit(0, 255, 27 + rowBias + speckle);
            data.setPixelColour(x, y, juce::Colour(static_cast<juce::uint8>(v + 1),
                                                   static_cast<juce::uint8>(v),
                                                   static_cast<juce::uint8>(v)));
        }
    }
    return img;
}

void drawHardwarePanel(juce::Graphics& g,
                       juce::Rectangle<float> bounds,
                       float cornerRadius,
                       bool withScrews,
                       bool withTexture,
                       const juce::Image* brushedTexture)
{
    // Drop shadow
    g.setColour(juce::Colour(0x99000000));
    g.fillRoundedRectangle(bounds.translated(0.0f, 1.5f), cornerRadius);

    // Base fill
    if (withTexture && brushedTexture != nullptr && brushedTexture->isValid())
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(bounds, cornerRadius);
        g.reduceClipRegion(clip);
        g.drawImage(*brushedTexture, bounds, juce::RectanglePlacement::fillDestination);
        juce::ColourGradient sheen(juce::Colour(0x18ffffff), bounds.getX(), bounds.getY(),
                                   juce::Colour(0x38000000), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(sheen);
        g.fillRect(bounds);
    }
    else
    {
        juce::ColourGradient grad(juce::Colour(0xff232224), bounds.getX(), bounds.getY(),
                                  juce::Colour(0xff141416), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, cornerRadius);
    }

    // Metallic bevel border
    g.setColour(Palette::kPanelBevelDark);
    g.drawRoundedRectangle(bounds.expanded(0.5f), cornerRadius, 1.2f);
    g.setColour(Palette::kPanelBevelLight.withAlpha(0.75f));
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
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff1a191c));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::kAmberDim);
    setColour(juce::PopupMenu::textColourId, Palette::kIvory);
    setColour(juce::PopupMenu::highlightedTextColourId, Palette::kAmberBright);
    setColour(juce::ComboBox::backgroundColourId, Palette::kPanelRecessed);
    setColour(juce::ComboBox::textColourId, Palette::kIvory);
    setColour(juce::ComboBox::outlineColourId, Palette::kPanelBevelLight);
    setColour(juce::ComboBox::arrowColourId, Palette::kAmber);
    setColour(juce::Slider::textBoxTextColourId, Palette::kIvoryMuted);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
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
    const float arcRadius = radius - (isHero ? 4.5f : 3.2f);
    const float arcThickness = isHero ? 3.8f : 2.3f;

    // Inactive outer track
    juce::Path trackArc;
    trackArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff2d2b2e));
    g.strokePath(trackArc, juce::PathStrokeType(arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active illuminated amber arc (glow + core)
    if (sliderPos > 0.002f)
    {
        juce::Path activeArc;
        activeArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(Palette::kAmber.withAlpha(isHero ? 0.30f : 0.24f));
        g.strokePath(activeArc, juce::PathStrokeType(arcThickness + (isHero ? 5.0f : 3.0f),
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        g.setColour(slider.isEnabled() ? Palette::kAmber : Palette::kAmberDim);
        g.strokePath(activeArc, juce::PathStrokeType(arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Subtle tick marks for tactile vintage feel
    const int numTicks = isHero ? 15 : 9;
    for (int i = 0; i < numTicks; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(numTicks - 1);
        const float ta = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
        const float r1 = arcRadius - (isHero ? 5.0f : 3.6f);
        const float r2 = r1 - (isHero ? 3.0f : 1.6f);
        g.setColour(t <= sliderPos + 0.01f ? Palette::kAmber.withAlpha(0.75f) : juce::Colour(0xff4c4844));
        g.drawLine(cx + std::sin(ta) * r1, cy - std::cos(ta) * r1,
                   cx + std::sin(ta) * r2, cy - std::cos(ta) * r2, 1.0f);
    }

    // Knob body shadow + outer skirt
    const float knobR = arcRadius - (isHero ? 9.5f : 5.5f);
    g.setColour(juce::Colour(0xaa000000));
    g.fillEllipse(cx - knobR, cy - knobR + (isHero ? 3.0f : 2.0f), knobR * 2.0f, knobR * 2.0f);

    juce::ColourGradient skirtGrad(juce::Colour(0xff4a4540), cx - knobR * 0.45f, cy - knobR * 0.65f,
                                   juce::Colour(0xff111012), cx + knobR * 0.55f, cy + knobR * 0.7f, true);
    g.setGradientFill(skirtGrad);
    g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

    // Metallic brushed inner cap
    const float capR = knobR * 0.80f;
    juce::ColourGradient capGrad(juce::Colour(0xff2c2927), cx - capR * 0.4f, cy - capR * 0.6f,
                                 juce::Colour(0xff101012), cx + capR * 0.5f, cy + capR * 0.6f, true);
    g.setGradientFill(capGrad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    g.setColour(juce::Colour(0x45fff0d4));
    g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.9f);

    // Crisp ivory indicator pointer
    const float ptrLen = capR * 0.78f;
    const float ptrStart = capR * 0.18f;
    const float sinA = std::sin(angle);
    const float cosA = -std::cos(angle);
    g.setColour(slider.isEnabled() ? Palette::kIvory : Palette::kIvoryMuted);
    g.drawLine(cx + sinA * ptrStart, cy + cosA * ptrStart,
               cx + sinA * ptrLen, cy + cosA * ptrLen,
               isHero ? 2.6f : 1.9f);
}

void CratewarmerLookAndFeel::drawToggleButton(juce::Graphics& g,
                                              juce::ToggleButton& button,
                                              bool shouldDrawButtonAsHighlighted,
                                              bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool isOn = button.getToggleState();

    // Glowing hardware power LED circle (used on all 6 module headers & bypass!)
    const bool isPowerLed = (button.getComponentID() == "powerLed");
    if (isPowerLed)
    {
        const float r = std::min(bounds.getWidth(), bounds.getHeight()) * 0.42f;
        const float cx = bounds.getX() + r + 2.0f;
        const float cy = bounds.getCentreY();

        if (isOn)
        {
            g.setColour(Palette::kAmberGlow);
            g.fillEllipse(cx - r * 1.45f, cy - r * 1.45f, r * 2.9f, r * 2.9f);
        }

        g.setColour(isOn ? Palette::kAmber : juce::Colour(0xff2c2a2c));
        g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour(shouldDrawButtonAsHighlighted ? Palette::kAmberBright : juce::Colour(0xff524d48));
        g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 1.0f);

        // Power glyph inside button
        const float pr = r * 0.50f;
        juce::Path p;
        p.addCentredArc(cx, cy + 0.5f, pr, pr, 0.0f, 0.55f, juce::MathConstants<float>::twoPi - 0.55f, true);
        g.setColour(isOn ? juce::Colour(0xff1e1306) : Palette::kIvoryMuted);
        g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine(cx, cy - pr * 1.05f, cx, cy - pr * 0.1f, 1.4f);
        return;
    }

    // Standard hardware LED pill toggle (e.g. BYPASS)
    const auto pill = bounds.reduced(1.0f);
    g.setColour(isOn ? juce::Colour(0xff38240c) : Palette::kPanelRecessed);
    g.fillRoundedRectangle(pill, 4.0f);
    g.setColour(isOn ? Palette::kAmber : (shouldDrawButtonAsHighlighted ? Palette::kIvoryMuted : Palette::kPanelBevelLight));
    g.drawRoundedRectangle(pill, 4.0f, 1.0f);

    const float ledR = 3.2f;
    const float ledX = pill.getX() + 10.0f;
    const float ledY = pill.getCentreY();
    if (isOn)
    {
        g.setColour(Palette::kAmberGlow);
        g.fillEllipse(ledX - 6.0f, ledY - 6.0f, 12.0f, 12.0f);
    }
    g.setColour(isOn ? Palette::kAmberBright : juce::Colour(0xff3c3a3a));
    g.fillEllipse(ledX - ledR, ledY - ledR, ledR * 2.0f, ledR * 2.0f);

    g.setColour(isOn ? Palette::kAmberBright : Palette::kIvory);
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText(button.getButtonText(),
               pill.withLeft(ledX + 7.0f).toNearestInt(),
               juce::Justification::centredLeft, false);
}

void CratewarmerLookAndFeel::drawComboBox(juce::Graphics& g,
                                          int width, int height,
                                          bool,
                                          int buttonX, int buttonY, int buttonW, int buttonH,
                                          juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(box.isEnabled() ? Palette::kLcdBg : juce::Colour(0xff141314));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(box.isEnabled() ? Palette::kPanelBevelLight : juce::Colour(0xff252427));
    g.drawRoundedRectangle(bounds, 3.0f, 0.9f);

    juce::Path arrow;
    const float cx = static_cast<float>(buttonX) + static_cast<float>(buttonW) * 0.52f;
    const float cy = static_cast<float>(buttonY) + static_cast<float>(buttonH) * 0.5f;
    arrow.addTriangle(cx - 3.5f, cy - 1.8f, cx + 3.5f, cy - 1.8f, cx, cy + 2.8f);
    g.setColour(box.isEnabled() ? Palette::kAmber : Palette::kAmberDim);
    g.fillPath(arrow);
}

void CratewarmerLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                                  juce::Button& button,
                                                  const juce::Colour& backgroundColour,
                                                  bool shouldDrawButtonAsHighlighted,
                                                  bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool isPill = (button.getComponentID() == "pill");
    const float radius = isPill ? (bounds.getHeight() * 0.5f) : 3.5f;
    const bool isOn = button.getToggleState();

    auto fill = backgroundColour;
    if (isOn)
        fill = Palette::kAmber;
    else if (shouldDrawButtonAsDown)
        fill = fill.brighter(0.18f);
    else if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter(0.10f);

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, radius);
    g.setColour(isOn ? Palette::kAmberBright : Palette::kPanelBevelLight);
    g.drawRoundedRectangle(bounds, radius, 0.9f);
}

void CratewarmerLookAndFeel::drawButtonText(juce::Graphics& g,
                                            juce::TextButton& button,
                                            bool, bool)
{
    const bool isOn = button.getToggleState();
    g.setColour(isOn ? juce::Colour(0xff191106) : button.findColour(juce::TextButton::textColourOffId));
    g.setFont(juce::Font(juce::FontOptions(button.getComponentID() == "pill" ? 10.5f : 11.0f, juce::Font::bold)));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(4, 1),
                     juce::Justification::centred, 1);
}

void CratewarmerLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(juce::Colour(0xff181719));
    g.setColour(Palette::kAmberDim);
    g.drawRect(0, 0, width, height, 1);
}
} // namespace chonkbox::ui
