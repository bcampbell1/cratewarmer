#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cratewarmer::ui
{
namespace Palette
{
// Tactile Minimalist Akai MPC60 II Chassis & Panels (warm stone-grey)
inline const juce::Colour kChassisTop{ 0xffccc8be };
inline const juce::Colour kChassisBot{ 0xffc4c0b6 };
inline const juce::Colour kPanelTop{ 0xffd7d3c9 };
inline const juce::Colour kPanelBot{ 0xffd1cdc3 };
inline const juce::Colour kPanelDimmed{ 0xffc9c5bb };
inline const juce::Colour kPanelBorder{ 0xff9d998f };
inline const juce::Colour kPanelBorderDim{ 0xffaba79d };
inline const juce::Colour kPanelHighlight{ 0x85fffffc };
inline const juce::Colour kDivider{ 0xffaeaaa0 };

// Dark Charcoal Header / FX Island / Combos
inline const juce::Colour kDarkBandTop{ 0xff2b2f32 };
inline const juce::Colour kDarkBandBot{ 0xff24272a };
inline const juce::Colour kDarkBandBorder{ 0xff1c1f21 };
inline const juce::Colour kDarkDivider{ 0xff40454a };

// Light & Dark Hardware Keys
inline const juce::Colour kLightKeyTop{ 0xffe4e1d8 };
inline const juce::Colour kLightKeyBot{ 0xffdad6cc };
inline const juce::Colour kLightKeyBorder{ 0xff8a867d };
inline const juce::Colour kDarkKeyTop{ 0xff3a3e42 };
inline const juce::Colour kDarkKeyBot{ 0xff313538 };
inline const juce::Colour kDarkKeyBorder{ 0xff484d52 };
inline const juce::Colour kDarkKeyText{ 0xffeae6dc };
inline const juce::Colour kComboTop{ 0xff2d3134 };
inline const juce::Colour kComboBot{ 0xff262a2d };
inline const juce::Colour kComboBorder{ 0xff1e2124 };

// Backlit MPC60 II Teal-Slate LCD
inline const juce::Colour kLcdCenter{ 0xff19353b };
inline const juce::Colour kLcdEdge{ 0xff12252a };
inline const juce::Colour kLcdBoxBg{ 0xff14282d };
inline const juce::Colour kLcdBorder{ 0xff263a3f };
inline const juce::Colour kLcdGrid{ 0xff24464c };
inline const juce::Colour kTeal{ 0xff96f0e1 };
inline const juce::Colour kTealBright{ 0xffedf9f6 };
inline const juce::Colour kTealMuted{ 0xff6ab0a8 };
inline const juce::Colour kTealDim{ 0xff3d6c70 };
inline const juce::Colour kAmber{ 0xffeab66a };

// Akai Crimson Accent (strict 10% discipline)
inline const juce::Colour kCrimson{ 0xffc43c33 };
inline const juce::Colour kCrimsonBright{ 0xffd43e35 };
inline const juce::Colour kCrimsonDark{ 0xff962b24 };

// Vintage Cream Analog VU Face
inline const juce::Colour kVuFaceLight{ 0xffece8dc };
inline const juce::Colour kVuFaceEdge{ 0xffe3dec9 };
inline const juce::Colour kVuBorder{ 0xff5b5e60 };

// Silkscreen Ink (high-contrast dark charcoal on light stone-grey)
inline const juce::Colour kInkDark{ 0xff1f2224 };
inline const juce::Colour kInkSub{ 0xff46494b };
inline const juce::Colour kInkMuted{ 0xff737068 };
inline const juce::Colour kWordmarkLight{ 0xfff2efe8 };
} // namespace Palette

/** Old-school monospace UI font (Menlo on macOS, Consolas on Windows, system mono on Linux). */
[[nodiscard]] juce::Font makeRetroFont(float height, bool bold = false);

/** Pure vintage Akai-style uppercase sans-serif hardware wordmark font (Option A — no logo). */
[[nodiscard]] juce::Font makeWordmarkFont(float height);

/** Draws a tactile minimalist matte stone-grey MPC60 II module panel. */
void drawMpcPanel(juce::Graphics& g,
                  juce::Rectangle<float> bounds,
                  float cornerRadius = 4.0f,
                  bool dimmed = false);

/** Draws a dark charcoal-slate hardware band (top bar / FX island) with optional 2px Akai crimson stripe. */
void drawDarkBand(juce::Graphics& g,
                  juce::Rectangle<float> bounds,
                  float cornerRadius = 4.0f,
                  bool withBottomCrimsonStripe = false);

/** Draws a recessed backlit MPC60 II teal-slate LCD frame (clean, zero scanline clutter). */
void drawLcdWell(juce::Graphics& g,
                 juce::Rectangle<float> bounds,
                 float cornerRadius = 3.0f,
                 bool active = true);

/**
 * Custom Tactile Minimalist Akai MPC60 II LookAndFeel for CRATEWARMER (by Crates).
 * - 2-tier machined flat-top knobs with 13-tick rings & true bipolar center-origin arcs
 * - Strict 60/30/10 color hierarchy (charcoal / pad-grey / cream / crimson hero)
 * - Horizontal micro-faders (module mix) & vertical console faders (in / out)
 * - Recessed teal-slate LCDs, tactile stone-grey & dark-slate keys, crimson LEDs
 */
class CratewarmerLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    CratewarmerLookAndFeel();

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;

    juce::Label* createSliderTextBox(juce::Slider& slider) override;

    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g,
                      int width, int height,
                      bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics& g,
                        juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;

    void drawBubble(juce::Graphics& g,
                    juce::BubbleComponent& comp,
                    const juce::Point<float>& tip,
                    const juce::Rectangle<float>& body) override;

    juce::Font getSliderPopupFont(juce::Slider&) override;

    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText,
                                          juce::Point<int> screenPos,
                                          juce::Rectangle<int> parentArea) override;
    void drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) override;
};
} // namespace cratewarmer::ui
