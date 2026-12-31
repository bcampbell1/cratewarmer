#include "ui/CratewarmerLookAndFeel.h"

#include <algorithm>
#include <cmath>

namespace cratewarmer::ui
{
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

juce::Font makeWordmarkFont(float height)
{
#if JUCE_MAC
    static const juce::String kSansName("Helvetica Neue");
#elif JUCE_WINDOWS
    static const juce::String kSansName("Arial");
#else
    static const juce::String kSansName = juce::Font::getDefaultSansSerifFontName();
#endif
    return juce::Font(juce::FontOptions(kSansName, height, juce::Font::bold)).withExtraKerningFactor(0.11f);
}

void drawMpcPanel(juce::Graphics& g,
                  juce::Rectangle<float> bounds,
                  float cornerRadius,
                  bool dimmed)
{
    if (!dimmed)
    {
        g.setColour(juce::Colour(0x14141618));
        g.fillRoundedRectangle(bounds.translated(0.0f, 1.2f), cornerRadius);
    }

    if (dimmed)
    {
        g.setColour(Palette::kPanelDimmed);
        g.fillRoundedRectangle(bounds, cornerRadius);
    }
    else
    {
        juce::ColourGradient fill(Palette::kPanelTop, bounds.getX(), bounds.getY(),
                                  Palette::kPanelBot, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(fill);
        g.fillRoundedRectangle(bounds, cornerRadius);
    }

    // Crisp subtle top inset highlight
    g.setColour(dimmed ? juce::Colour(0x47fffffc) : Palette::kPanelHighlight);
    g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f),
                         bounds.getX() + cornerRadius,
                         bounds.getRight() - cornerRadius);

    g.setColour(dimmed ? Palette::kPanelBorderDim : Palette::kPanelBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), cornerRadius, 1.0f);
}

void drawDarkBand(juce::Graphics& g,
                  juce::Rectangle<float> bounds,
                  float cornerRadius,
                  bool withBottomCrimsonStripe)
{
    g.setColour(juce::Colour(0x28000000));
    g.fillRoundedRectangle(bounds.translated(0.0f, 1.5f), cornerRadius);

    juce::ColourGradient fill(Palette::kDarkBandTop, bounds.getX(), bounds.getY(),
                              Palette::kDarkBandBot, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(fill);
    g.fillRoundedRectangle(bounds, cornerRadius);

    g.setColour(juce::Colour(0x14ffffff));
    g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f),
                         bounds.getX() + cornerRadius,
                         bounds.getRight() - cornerRadius);

    if (withBottomCrimsonStripe)
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(bounds, cornerRadius);
        g.reduceClipRegion(clip);
        g.setColour(Palette::kCrimson);
        g.fillRect(bounds.getX(), bounds.getBottom() - 2.2f, bounds.getWidth(), 2.2f);
    }

    g.setColour(Palette::kDarkBandBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), cornerRadius, 1.0f);
}

void drawLcdWell(juce::Graphics& g,
                 juce::Rectangle<float> bounds,
                 float cornerRadius,
                 bool active)
{
    // Subtle lower edge reflection on stone chassis
    g.setColour(juce::Colour(0x60ffffff));
    g.drawHorizontalLine(static_cast<int>(bounds.getBottom() + 0.5f),
                         bounds.getX() + cornerRadius,
                         bounds.getRight() - cornerRadius);

    if (active)
    {
        juce::ColourGradient bg(Palette::kLcdCenter, bounds.getCentreX(), bounds.getY() + bounds.getHeight() * 0.42f,
                                Palette::kLcdEdge, bounds.getX(), bounds.getY(), true);
        g.setGradientFill(bg);
    }
    else
    {
        g.setColour(juce::Colour(0xff142529));
    }
    g.fillRoundedRectangle(bounds, cornerRadius);

    // Subtle inset shadow along top
    juce::ColourGradient inset(juce::Colour(0x58000000), bounds.getX(), bounds.getY(),
                               juce::Colours::transparentBlack, bounds.getX(), bounds.getY() + 5.0f, false);
    g.setGradientFill(inset);
    g.fillRoundedRectangle(bounds, cornerRadius);

    g.setColour(active ? Palette::kLcdBorder : juce::Colour(0xff2a383c));
    g.drawRoundedRectangle(bounds.reduced(0.5f), cornerRadius, 1.0f);
}

CratewarmerLookAndFeel::CratewarmerLookAndFeel()
{
    setColour(juce::PopupMenu::backgroundColourId, Palette::kLcdBoxBg);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::kTealDim);
    setColour(juce::PopupMenu::textColourId, Palette::kDarkKeyText);
    setColour(juce::PopupMenu::highlightedTextColourId, Palette::kTealBright);

    setColour(juce::ComboBox::backgroundColourId, Palette::kComboTop);
    setColour(juce::ComboBox::textColourId, Palette::kDarkKeyText);
    setColour(juce::ComboBox::outlineColourId, Palette::kComboBorder);
    setColour(juce::ComboBox::arrowColourId, Palette::kTeal);

    setColour(juce::Slider::textBoxTextColourId, Palette::kTeal);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff2a3d42));
    setColour(juce::Slider::textBoxBackgroundColourId, Palette::kLcdBoxBg);

    setColour(juce::TextEditor::backgroundColourId, Palette::kLcdBoxBg);
    setColour(juce::TextEditor::textColourId, Palette::kTeal);
    setColour(juce::TextEditor::outlineColourId, Palette::kLcdBorder);
    setColour(juce::TextEditor::focusedOutlineColourId, Palette::kTeal);
}

void CratewarmerLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                              int x, int y, int width, int height,
                                              float sliderPos,
                                              float rotaryStartAngle,
                                              float rotaryEndAngle,
                                              juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(1.0f);
    const float size = std::min(bounds.getWidth(), bounds.getHeight());
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float midAngle = 0.5f * (rotaryStartAngle + rotaryEndAngle);
    const bool enabled = slider.isEnabled();
    const bool hovered = enabled && slider.isMouseOverOrDragging();
    const bool isHero = (size >= 62.0f);

    const auto styleName = slider.getProperties().getWithDefault("knobStyle", juce::String("pad")).toString();
    const bool bipolar = static_cast<bool>(slider.getProperties().getWithDefault("bipolar", false));
    const bool onDark = static_cast<bool>(slider.getProperties().getWithDefault("onDark", false));

    struct KnobColors
    {
        juce::Colour rim, top, hi, ptr, activeTick;
    };

    KnobColors pal;
    if (styleName == "charcoal")
        pal = { juce::Colour(0xff1d2022), juce::Colour(0xff2e3235), juce::Colour(0xff42474b), juce::Colour(0xfff2efe8),
                onDark ? Palette::kTeal : juce::Colour(0xff26292c) };
    else if (styleName == "cream")
        pal = { juce::Colour(0xff9e9a90), juce::Colour(0xffe5e2d9), juce::Colour(0xfff4f2ec), juce::Colour(0xff1e2123),
                juce::Colour(0xff2a2e31) };
    else if (styleName == "red")
        pal = { Palette::kCrimsonDark, juce::Colour(0xffc83e35), juce::Colour(0xffdf5d55), juce::Colour(0xfffaf7f0),
                Palette::kCrimson };
    else // "pad"
        pal = { juce::Colour(0xff827e75), juce::Colour(0xffb4b0a6), juce::Colour(0xffcfcbc2), juce::Colour(0xff1e2123),
                onDark ? Palette::kTeal : juce::Colour(0xff2a2e31) };

    const float rTickOut = size * 0.48f;
    const float rTickIn = size * 0.415f;
    const float rRim = size * 0.355f;
    const float rTop = size * 0.305f;

    // 13-tick precision ring with true bipolar (center-origin) vs unipolar (7 o'clock) arc logic
    constexpr int kNumTicks = 13;
    const float angleDegFromCenter = (angle - midAngle) * (180.0f / juce::MathConstants<float>::pi);
    const bool nearCenter = std::abs(angleDegFromCenter) < 4.5f;

    for (int i = 0; i < kNumTicks; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(kNumTicks - 1);
        const float ta = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
        const float sinA = std::sin(ta);
        const float cosA = -std::cos(ta);

        bool isActive = false;
        if (bipolar)
        {
            if (nearCenter)
                isActive = (i == 6);
            else if (angle > midAngle)
                isActive = (ta >= midAngle - 0.01f && ta <= angle + 0.03f);
            else
                isActive = (ta <= midAngle + 0.01f && ta >= angle - 0.03f);
        }
        else
        {
            isActive = (ta <= angle + 0.03f);
        }

        const juce::Colour activeCol = (bipolar && !nearCenter) ? Palette::kCrimson : pal.activeTick;
        const juce::Colour inactiveCol = onDark ? juce::Colour(0xff464c50) : juce::Colour(0xff9e9a90);
        g.setColour((enabled && isActive) ? activeCol : inactiveCol);

        const float sw = (i == 0 || i == 6 || i == 12) ? 1.35f : 0.9f;
        g.drawLine(cx + sinA * rTickIn, cy + cosA * rTickIn,
                   cx + sinA * rTickOut, cy + cosA * rTickOut, sw);
    }

    // Subtle grounding shadow
    g.setColour(juce::Colour(0x2d0f1113));
    g.fillEllipse(cx - rRim, cy - rRim + 1.5f, rRim * 2.0f, rRim * 2.0f);

    // Subtle hover feedback ring
    if (hovered)
    {
        g.setColour((styleName == "red" ? Palette::kCrimson : Palette::kTeal).withAlpha(0.35f));
        g.drawEllipse(cx - rRim - 1.3f, cy - rRim - 1.3f, (rRim + 1.3f) * 2.0f, (rRim + 1.3f) * 2.0f, 1.2f);
    }

    // Base rim skirt
    g.setColour(pal.rim);
    g.fillEllipse(cx - rRim, cy - rRim + 0.4f, rRim * 2.0f, rRim * 2.0f);

    // Machined flat-top cap with crisp specular highlight rim
    g.setColour(hovered ? pal.top.brighter(0.05f) : pal.top);
    g.fillEllipse(cx - rTop, cy - rTop - 0.5f, rTop * 2.0f, rTop * 2.0f);
    g.setColour(pal.hi);
    g.drawEllipse(cx - rTop, cy - rTop - 0.5f, rTop * 2.0f, rTop * 2.0f, 0.85f);

    // High-contrast pointer line
    const float sinP = std::sin(angle);
    const float cosP = -std::cos(angle);
    const float p1 = rTop * 0.24f;
    const float p2 = rTop * 0.88f;
    g.setColour(enabled ? pal.ptr : pal.ptr.withAlpha(0.45f));
    g.drawLine(cx + sinP * p1, cy - 0.5f + cosP * p1,
               cx + sinP * p2, cy - 0.5f + cosP * p2,
               isHero ? 2.4f : 1.75f);
}

void CratewarmerLookAndFeel::drawLinearSlider(juce::Graphics& g,
                                              int x, int y, int width, int height,
                                              float sliderPos, float, float,
                                              juce::Slider::SliderStyle style,
                                              juce::Slider& slider)
{
    const bool enabled = slider.isEnabled();
    const bool hovered = enabled && slider.isMouseOverOrDragging();

    if (style == juce::Slider::LinearHorizontal)
    {
        const float trackH = 11.0f;
        const float trackY = static_cast<float>(y) + (static_cast<float>(height) - trackH) * 0.5f;
        const float trackX = static_cast<float>(x) + 4.0f;
        const float trackW = std::max(10.0f, static_cast<float>(width) - 8.0f);
        const juce::Rectangle<float> track(trackX, trackY, trackW, trackH);

        // Recessed stone-grey track
        g.setColour(juce::Colour(0xffbab6ac));
        g.fillRoundedRectangle(track, 2.5f);

        const float clampedPos = juce::jlimit(track.getX(), track.getRight(), sliderPos);
        const float fillW = std::max(0.0f, clampedPos - track.getX());
        if (fillW > 1.0f)
        {
            g.setColour(enabled ? juce::Colour(0xff2c3033) : juce::Colour(0xff787a7c));
            g.fillRoundedRectangle(track.getX() + 0.5f, track.getY() + 0.5f, fillW, trackH - 1.0f, 1.5f);
        }

        g.setColour(Palette::kLightKeyBorder);
        g.drawRoundedRectangle(track.reduced(0.5f), 2.5f, 1.0f);

        // Cream thumb with crimson center tick
        const float thumbW = 11.0f;
        const float thumbH = 14.0f;
        const float tx = juce::jlimit(track.getX() - 1.0f, track.getRight() - thumbW + 1.0f, clampedPos - thumbW * 0.5f);
        const float ty = track.getCentreY() - thumbH * 0.5f;
        const juce::Rectangle<float> thumb(tx, ty, thumbW, thumbH);

        g.setColour(juce::Colour(0x38000000));
        g.fillRoundedRectangle(thumb.translated(0.0f, 1.0f), 2.0f);

        juce::ColourGradient thumbGrad(hovered ? juce::Colour(0xfff5f3ec) : juce::Colour(0xffece9e0),
                                       tx, ty, juce::Colour(0xffd4d0c6), tx, ty + thumbH, false);
        g.setGradientFill(thumbGrad);
        g.fillRoundedRectangle(thumb, 2.0f);
        g.setColour(juce::Colour(0xff3c4043));
        g.drawRoundedRectangle(thumb.reduced(0.5f), 2.0f, 1.0f);

        // Crimson hairline marker
        g.setColour(Palette::kCrimson);
        g.fillRect(thumb.getCentreX() - 0.75f, ty + 3.0f, 1.5f, thumbH - 6.0f);
        return;
    }

    if (style == juce::Slider::LinearVertical)
    {
        const float trackW = 10.0f;
        const float trackX = static_cast<float>(x) + (static_cast<float>(width) - trackW) * 0.5f;
        const float trackY = static_cast<float>(y) + 5.0f;
        const float trackH = std::max(14.0f, static_cast<float>(height) - 10.0f);
        const juce::Rectangle<float> track(trackX, trackY, trackW, trackH);

        // Dark recessed console channel
        g.setColour(juce::Colour(0xff262a2d));
        g.fillRoundedRectangle(track, 2.5f);

        const float clampedY = juce::jlimit(track.getY(), track.getBottom(), sliderPos);
        const float fillH = std::max(0.0f, track.getBottom() - 1.0f - clampedY);
        if (fillH > 1.0f)
        {
            g.setColour(juce::Colour(0xff539e94));
            g.fillRoundedRectangle(track.getX() + 1.5f, clampedY, trackW - 3.0f, fillH, 1.0f);
        }

        g.setColour(Palette::kDarkBandBorder);
        g.drawRoundedRectangle(track.reduced(0.5f), 2.5f, 1.0f);

        // Tactile console fader cap (dark for input, cream for output)
        const bool darkCap = (slider.getProperties().getWithDefault("faderCap", juce::String("light")).toString() == "dark");
        const float capW = 24.0f;
        const float capH = 11.0f;
        const float cx = track.getCentreX() - capW * 0.5f;
        const float cy = juce::jlimit(track.getY() - 2.0f, track.getBottom() - capH + 2.0f, clampedY - capH * 0.5f);
        const juce::Rectangle<float> cap(cx, cy, capW, capH);

        g.setColour(juce::Colour(0x40000000));
        g.fillRoundedRectangle(cap.translated(0.0f, 1.2f), 2.0f);

        if (darkCap)
        {
            juce::ColourGradient capGrad(hovered ? juce::Colour(0xff474c50) : juce::Colour(0xff3c4044),
                                         cx, cy, juce::Colour(0xff272b2e), cx, cy + capH, false);
            g.setGradientFill(capGrad);
            g.fillRoundedRectangle(cap, 2.0f);
            g.setColour(juce::Colour(0xff181a1c));
            g.drawRoundedRectangle(cap.reduced(0.5f), 2.0f, 1.0f);
            g.setColour(juce::Colour(0xfff0ece3));
            g.fillRect(cx + 5.0f, cap.getCentreY() - 0.75f, capW - 10.0f, 1.5f);
        }
        else
        {
            juce::ColourGradient capGrad(hovered ? juce::Colour(0xfff5f3ec) : juce::Colour(0xffece9e0),
                                         cx, cy, juce::Colour(0xffcfcbc1), cx, cy + capH, false);
            g.setGradientFill(capGrad);
            g.fillRoundedRectangle(cap, 2.0f);
            g.setColour(juce::Colour(0xff383c3f));
            g.drawRoundedRectangle(cap.reduced(0.5f), 2.0f, 1.0f);
            g.setColour(Palette::kInkDark);
            g.fillRect(cx + 5.0f, cap.getCentreY() - 0.75f, capW - 10.0f, 1.5f);
        }
        return;
    }

    LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
}

juce::Label* CratewarmerLookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox(slider);
    l->setFont(makeRetroFont(7.8f, true));
    l->setColour(juce::Label::backgroundColourId, Palette::kLcdBoxBg);
    l->setColour(juce::Label::textColourId, Palette::kTeal);
    l->setColour(juce::Label::outlineColourId, juce::Colour(0xff2a3d42));
    l->setColour(juce::Label::textWhenEditingColourId, Palette::kTealBright);
    l->setColour(juce::Label::backgroundWhenEditingColourId, Palette::kLcdCenter);
    return l;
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
        const float r = 6.5f;
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();

        g.setColour(isOn ? Palette::kPanelTop : Palette::kChassisBot);
        g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);

        g.setColour(isOn ? juce::Colour(0xffa8352d) : (highlighted ? Palette::kInkSub : juce::Colour(0xff827f76)));
        g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 1.15f);

        const float dotR = isOn ? 3.2f : 2.7f;
        if (isOn)
        {
            g.setColour(Palette::kCrimsonBright.withAlpha(0.32f));
            g.fillEllipse(cx - dotR * 1.55f, cy - dotR * 1.55f, dotR * 3.1f, dotR * 3.1f);
        }
        g.setColour(isOn ? Palette::kCrimsonBright : juce::Colour(0xff949087));
        g.fillEllipse(cx - dotR, cy - dotR, dotR * 2.0f, dotR * 2.0f);
        return;
    }

    const bool isDarkKey = (button.getComponentID() == "darkBypass");
    const auto pill = bounds.reduced(0.5f);

    if (isDarkKey)
    {
        juce::ColourGradient grad(highlighted ? Palette::kDarkKeyTop.brighter(0.08f) : Palette::kDarkKeyTop,
                                  pill.getX(), pill.getY(),
                                  Palette::kDarkKeyBot, pill.getX(), pill.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(pill, 3.0f);
        g.setColour(isOn ? Palette::kCrimson : Palette::kDarkKeyBorder);
        g.drawRoundedRectangle(pill, 3.0f, 1.0f);

        const float dotR = 2.8f;
        const float dotX = pill.getX() + 12.0f;
        const float dotY = pill.getCentreY();
        if (isOn)
        {
            g.setColour(Palette::kCrimsonBright.withAlpha(0.38f));
            g.fillEllipse(dotX - 5.0f, dotY - 5.0f, 10.0f, 10.0f);
        }
        g.setColour(isOn ? Palette::kCrimsonBright : juce::Colour(0xff7d8186));
        g.fillEllipse(dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);

        g.setColour(isOn ? Palette::kWordmarkLight : Palette::kDarkKeyText);
        g.setFont(makeRetroFont(9.4f, true));
        g.drawText(button.getButtonText(),
                   pill.withLeft(dotX + 6.5f).toNearestInt(),
                   juce::Justification::centredLeft, false);
        return;
    }

    // Light stone-grey tactile pill with crimson active LED dot (auto, clip, ext)
    juce::ColourGradient grad(highlighted ? Palette::kLightKeyTop.brighter(0.04f) : Palette::kLightKeyTop,
                              pill.getX(), pill.getY(),
                              Palette::kLightKeyBot, pill.getX(), pill.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(pill, 3.0f);

    g.setColour(juce::Colour(0x90ffffff));
    g.drawHorizontalLine(static_cast<int>(pill.getY() + 1.0f), pill.getX() + 2.0f, pill.getRight() - 2.0f);
    g.setColour(isOn ? juce::Colour(0xff6b6860) : Palette::kLightKeyBorder);
    g.drawRoundedRectangle(pill, 3.0f, 1.0f);

    const float dotR = 2.5f;
    const float dotX = pill.getX() + (pill.getWidth() < 50.0f ? 7.0f : 9.0f);
    const float dotY = pill.getCentreY();
    if (isOn)
    {
        g.setColour(Palette::kCrimsonBright.withAlpha(0.35f));
        g.fillEllipse(dotX - 4.5f, dotY - 4.5f, 9.0f, 9.0f);
    }
    g.setColour(isOn ? Palette::kCrimsonBright : juce::Colour(0xff969288));
    g.fillEllipse(dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);

    g.setColour(isOn ? Palette::kInkDark : Palette::kInkSub);
    g.setFont(makeRetroFont(pill.getWidth() < 50.0f ? 8.3f : 8.8f, true));
    g.drawText(button.getButtonText(),
               pill.withLeft(dotX + 5.0f).toNearestInt(),
               juce::Justification::centredLeft, false);
}

void CratewarmerLookAndFeel::drawComboBox(juce::Graphics& g,
                                          int width, int height,
                                          bool,
                                          int buttonX, int buttonY, int buttonW, int buttonH,
                                          juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    const bool enabled = box.isEnabled();
    const bool tealBorder = static_cast<bool>(box.getProperties().getWithDefault("tealBorder", false));

    juce::ColourGradient grad(enabled ? Palette::kComboTop : juce::Colour(0xff424548),
                              0.0f, 0.0f,
                              enabled ? Palette::kComboBot : juce::Colour(0xff3a3d40),
                              0.0f, static_cast<float>(height), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 3.0f);

    g.setColour(tealBorder ? juce::Colour(0xff4a8c83) : (enabled ? Palette::kComboBorder : juce::Colour(0xff6b6f72)));
    g.drawRoundedRectangle(bounds, 3.0f, 1.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(buttonX) + static_cast<float>(buttonW) * 0.55f;
    const float cy = static_cast<float>(buttonY) + static_cast<float>(buttonH) * 0.52f;
    arrow.addTriangle(cx - 3.0f, cy - 1.6f, cx + 3.0f, cy - 1.6f, cx, cy + 2.4f);
    g.setColour(enabled ? Palette::kTeal : Palette::kInkMuted);
    g.fillPath(arrow);
}

juce::Font CratewarmerLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return makeRetroFont(9.0f, true);
}

juce::Font CratewarmerLookAndFeel::getPopupMenuFont()
{
    return makeRetroFont(10.5f, false);
}

void CratewarmerLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                                  juce::Button& button,
                                                  const juce::Colour&,
                                                  bool highlighted,
                                                  bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const auto id = button.getComponentID();
    const bool isOn = button.getToggleState();

    if (id == "lcdBtn")
    {
        drawLcdWell(g, bounds, 3.0f, true);
        if (highlighted)
        {
            g.setColour(Palette::kTeal.withAlpha(0.55f));
            g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
        }
        return;
    }

    if (id == "darkKey")
    {
        auto top = isOn ? Palette::kCrimsonBright : Palette::kDarkKeyTop;
        auto bot = isOn ? Palette::kCrimson : Palette::kDarkKeyBot;
        if (down) { top = top.darker(0.08f); bot = bot.darker(0.08f); }
        else if (highlighted) { top = top.brighter(0.08f); bot = bot.brighter(0.06f); }

        juce::ColourGradient grad(top, bounds.getX(), bounds.getY(), bot, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 3.0f);

        g.setColour(juce::Colour(0x18ffffff));
        g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + 2.0f, bounds.getRight() - 2.0f);
        g.setColour(isOn ? Palette::kCrimsonDark : (highlighted ? juce::Colour(0xff60666c) : Palette::kDarkKeyBorder));
        g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
        return;
    }

    if (id == "dangerKey")
    {
        auto fill = down ? Palette::kCrimsonDark : (highlighted ? Palette::kCrimsonBright : Palette::kCrimson);
        g.setColour(fill);
        g.fillRoundedRectangle(bounds, 3.0f);
        g.setColour(Palette::kCrimsonDark);
        g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
        return;
    }

    // Default tactile stone-grey hardware key (e.g., snap, overlay category buttons, close, reroll)
    if (isOn)
    {
        juce::ColourGradient grad(Palette::kComboTop, bounds.getX(), bounds.getY(),
                                  Palette::kDarkBandBot, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 3.0f);
        g.setColour(Palette::kDarkBandBorder);
        g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
        return;
    }

    auto top = Palette::kLightKeyTop;
    auto bot = Palette::kLightKeyBot;
    if (down) { top = top.darker(0.06f); bot = bot.darker(0.06f); }
    else if (highlighted) { top = top.brighter(0.04f); bot = bot.brighter(0.02f); }

    juce::ColourGradient grad(top, bounds.getX(), bounds.getY(), bot, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 3.0f);

    g.setColour(juce::Colour(0x90ffffff));
    g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + 2.0f, bounds.getRight() - 2.0f);
    g.setColour(highlighted ? juce::Colour(0xff6b6860) : Palette::kLightKeyBorder);
    g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
}

void CratewarmerLookAndFeel::drawButtonText(juce::Graphics& g,
                                            juce::TextButton& button,
                                            bool, bool)
{
    const auto id = button.getComponentID();
    const bool isOn = button.getToggleState();

    juce::Colour textCol = Palette::kInkDark;
    float fontSize = 9.2f;

    if (id == "lcdBtn")
    {
        textCol = Palette::kTeal;
        fontSize = 10.0f;
    }
    else if (id == "darkKey")
    {
        textCol = isOn ? Palette::kWordmarkLight : Palette::kDarkKeyText;
        fontSize = 9.2f;
    }
    else if (id == "dangerKey")
    {
        textCol = Palette::kWordmarkLight;
        fontSize = 9.2f;
    }
    else if (isOn)
    {
        textCol = Palette::kTeal;
    }

    g.setColour(textCol);
    g.setFont(makeRetroFont(fontSize, true));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(3, 1),
                     juce::Justification::centred, 1);
}

void CratewarmerLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(Palette::kLcdBoxBg);
    g.setColour(Palette::kTealDim);
    g.drawRect(0, 0, width, height, 1);
}

void CratewarmerLookAndFeel::drawBubble(juce::Graphics& g,
                                        juce::BubbleComponent&,
                                        const juce::Point<float>&,
                                        const juce::Rectangle<float>& body)
{
    g.setColour(Palette::kLcdBoxBg);
    g.fillRoundedRectangle(body, 3.0f);
    g.setColour(Palette::kTeal);
    g.drawRoundedRectangle(body.reduced(0.5f), 3.0f, 1.0f);
}

juce::Font CratewarmerLookAndFeel::getSliderPopupFont(juce::Slider&)
{
    return makeRetroFont(9.5f, true);
}

juce::Rectangle<int> CratewarmerLookAndFeel::getTooltipBounds(const juce::String& tipText,
                                                              juce::Point<int> screenPos,
                                                              juce::Rectangle<int> parentArea)
{
    const auto font = makeRetroFont(10.0f, false);
    const int maxW = 280;
    juce::AttributedString s;
    s.setJustification(juce::Justification::centredLeft);
    s.append(tipText, font, Palette::kTealBright);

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
    g.setColour(Palette::kLcdBoxBg.withAlpha(0.96f));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(Palette::kTeal.withAlpha(0.85f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);

    juce::AttributedString s;
    s.setJustification(juce::Justification::centredLeft);
    s.append(text, makeRetroFont(10.0f, false), Palette::kTealBright);

    juce::TextLayout tl;
    tl.createLayout(s, static_cast<float>(width - 16));
    tl.draw(g, bounds.reduced(8.0f, 5.0f));
}
} // namespace cratewarmer::ui
