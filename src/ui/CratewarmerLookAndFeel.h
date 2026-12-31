#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cratewarmer::ui
{
namespace Palette
{
// Matte gunmetal / charcoal-slate powder-coated chassis
inline const juce::Colour kChassisDark{ 0xff121514 };
inline const juce::Colour kPanelBase{ 0xff1b1f1d };
inline const juce::Colour kPanelUpper{ 0xff222725 };
inline const juce::Colour kPanelRecessed{ 0xff0f1311 };
inline const juce::Colour kPanelBevelLight{ 0xff3b423e };
inline const juce::Colour kPanelBevelDark{ 0xff0a0c0b };

// Aged dusty phosphor green (Akai S950 / Tektronix CRT inspired — calm, non-neon!)
inline const juce::Colour kPhosphor{ 0xff88c999 };
inline const juce::Colour kPhosphorBright{ 0xffb2e3be };
inline const juce::Colour kPhosphorGlow{ 0x4588c999 };
inline const juce::Colour kPhosphorDim{ 0xff3e6148 };
inline const juce::Colour kLcdBg{ 0xff0a130d };

// Vintage sage-tinted VU face
inline const juce::Colour kVuFaceLight{ 0xffb8cbb4 };
inline const juce::Colour kVuFaceEdge{ 0xff708a6f };

// Bone-ivory silkscreen labels
inline const juce::Colour kIvory{ 0xffdedbcc };
inline const juce::Colour kIvoryMuted{ 0xff8f9489 };
inline const juce::Colour kIvoryDim{ 0xff525853 };

// Muted terracotta warning/clip only
inline const juce::Colour kWarnRed{ 0xffc9523b };
inline const juce::Colour kLedAmber{ 0xffd2a452 };
} // namespace Palette

/** Authentic old-school computer monospace font (Menlo on macOS, Consolas on Windows, system mono on Linux). */
[[nodiscard]] juce::Font makeRetroFont(float height, bool bold = false);

/** Draws a subtle machined hex/slotted screw fastener at (cx, cy). */
void drawHardwareScrew(juce::Graphics& g, float cx, float cy, float radius);

/** Draws an isometric 3D angled slatted milk crate icon (Crates / CRATEWARMER logo). */
void drawMilkCrateLogo(juce::Graphics& g, juce::Rectangle<float> bounds);

/** Draws a raised matte powder-coated gunmetal steel panel with beveled edges. */
void drawHardwarePanel(juce::Graphics& g,
                       juce::Rectangle<float> bounds,
                       float cornerRadius,
                       bool withScrews = true,
                       const juce::Image* steelTexture = nullptr,
                       bool dimmed = false,
                       bool slightlyLighter = false);

/** Generates a gritty tileable matte powder-coated steel texture with fine wear. */
[[nodiscard]] juce::Image makeGrittySteelTexture(int width, int height);

/**
 * Custom vintage 1988 drum-sampler LookAndFeel for CRATEWARMER (by Crates).
 * Dusty phosphor green LEDs/arcs, bone-ivory retro monospace silkscreen, tactile knobs.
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
