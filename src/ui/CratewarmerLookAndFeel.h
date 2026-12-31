#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace chonkbox::ui
{
namespace Palette
{
inline const juce::Colour kChassisDark{ 0xff111112 };
inline const juce::Colour kPanelBase{ 0xff1b1b1d };
inline const juce::Colour kPanelRecessed{ 0xff131315 };
inline const juce::Colour kPanelBevelLight{ 0xff363539 };
inline const juce::Colour kPanelBevelDark{ 0xff0b0b0c };
inline const juce::Colour kAmber{ 0xfff5a238 };
inline const juce::Colour kAmberBright{ 0xffffcb6b };
inline const juce::Colour kAmberGlow{ 0x55f5a238 };
inline const juce::Colour kAmberDim{ 0xff6e4618 };
inline const juce::Colour kLcdBg{ 0xff191006 };
inline const juce::Colour kVuFaceLight{ 0xfff2c57c };
inline const juce::Colour kVuFaceEdge{ 0xffc8822e };
inline const juce::Colour kIvory{ 0xfff0e9dc };
inline const juce::Colour kIvoryMuted{ 0xffa79e90 };
inline const juce::Colour kLedGreen{ 0xff7bd64f };
inline const juce::Colour kLedRed{ 0xffe44a32 };
} // namespace Palette

/** Draws a subtle machined screw fastener at (cx, cy). */
void drawHardwareScrew(juce::Graphics& g, float cx, float cy, float radius);

/** Draws a raised dark brushed hardware panel with beveled border and optional screws. */
void drawHardwarePanel(juce::Graphics& g,
                       juce::Rectangle<float> bounds,
                       float cornerRadius,
                       bool withScrews = true,
                       bool withTexture = false,
                       const juce::Image* brushedTexture = nullptr);

/** Generates a tileable dark brushed charcoal anodized metal texture. */
[[nodiscard]] juce::Image makeBrushedMetalTexture(int width, int height);

/**
 * Custom vintage hardware LookAndFeel for CRATEWARMER.
 * Tactile brushed rotary knobs with glowing amber arcs, ivory pointer ticks,
 * engraved dark combo boxes, amber LED power toggles, and warm category pills.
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

    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g,
                      int width, int height,
                      bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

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
};
} // namespace chonkbox::ui
