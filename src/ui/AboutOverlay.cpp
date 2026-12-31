#include "ui/AboutOverlay.h"
#include "ui/CratewarmerLookAndFeel.h"

namespace cratewarmer::ui
{
namespace
{
constexpr const char* kGithubUrl = "https://github.com/bcampbell1/cratewarmer";
} // namespace

AboutOverlay::AboutOverlay()
    : githubLink_(kGithubUrl, juce::URL(kGithubUrl))
{
    setWantsKeyboardFocus(true);

    githubLink_.setFont(makeRetroFont(11.0f, true), false, juce::Justification::centred);
    githubLink_.setColour(juce::HyperlinkButton::textColourId, Palette::kPhosphorBright);
    githubLink_.setTooltip("opens the CRATEWARMER github repository in your browser.");
    addAndMakeVisible(githubLink_);

    closeBtn_.setColour(juce::TextButton::buttonColourId, Palette::kPanelRecessed);
    closeBtn_.setColour(juce::TextButton::textColourOffId, Palette::kIvory);
    closeBtn_.onClick = [this] {
        if (onCloseRequested)
            onCloseRequested();
    };
    addAndMakeVisible(closeBtn_);
}

void AboutOverlay::mouseDown(const juce::MouseEvent& e)
{
    if (!dialogBounds_.contains(e.position) && onCloseRequested)
        onCloseRequested();
}

bool AboutOverlay::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && onCloseRequested)
    {
        onCloseRequested();
        return true;
    }
    return false;
}

void AboutOverlay::paint(juce::Graphics& g)
{
    // Dim backdrop over plugin rack
    g.fillAll(juce::Colour(0xc8080c0a));

    // Hardware chassis card
    g.setColour(juce::Colour(0xf2161b18));
    g.fillRoundedRectangle(dialogBounds_, 6.0f);
    g.setColour(Palette::kPhosphor.withAlpha(0.85f));
    g.drawRoundedRectangle(dialogBounds_.reduced(0.5f), 6.0f, 1.3f);

    // Corner screws
    const float inset = 10.0f;
    drawHardwareScrew(g, dialogBounds_.getX() + inset, dialogBounds_.getY() + inset, 3.4f);
    drawHardwareScrew(g, dialogBounds_.getRight() - inset, dialogBounds_.getY() + inset, 3.4f);
    drawHardwareScrew(g, dialogBounds_.getX() + inset, dialogBounds_.getBottom() - inset, 3.4f);
    drawHardwareScrew(g, dialogBounds_.getRight() - inset, dialogBounds_.getBottom() - inset, 3.4f);

    // Header: 3D milk crate logo + uppercase CRATEWARMER (no tagline!) + version
    const int dx = static_cast<int>(dialogBounds_.getX());
    const int dy = static_cast<int>(dialogBounds_.getY());
    const int dw = static_cast<int>(dialogBounds_.getWidth());

    drawMilkCrateLogo(g, { dialogBounds_.getX() + 24.0f, dialogBounds_.getY() + 16.0f, 36.0f, 36.0f });
    g.setColour(Palette::kIvory);
    g.setFont(makeRetroFont(20.0f, true));
    g.drawText("CRATEWARMER", dx + 68, dy + 17, 220, 26, juce::Justification::centredLeft, false);

    g.setColour(Palette::kPhosphor);
    g.setFont(makeRetroFont(9.5f, true));
    g.drawText("by crates  |  v0.2.0", dx + 68, dy + 42, 240, 14, juce::Justification::centredLeft, false);

    g.setColour(Palette::kPhosphorDim.withAlpha(0.55f));
    g.drawHorizontalLine(dy + 64, dialogBounds_.getX() + 18.0f, dialogBounds_.getRight() - 18.0f);

    // Recessed dusty phosphor green CRT readout panel
    g.setColour(Palette::kLcdBg);
    g.fillRoundedRectangle(crtBounds_, 4.0f);
    g.setColour(Palette::kPhosphorDim.withAlpha(0.75f));
    g.drawRoundedRectangle(crtBounds_.reduced(0.5f), 4.0f, 1.0f);

    // Subtle CRT scanlines inside the readout box
    g.setColour(juce::Colour(0x16000000));
    for (int y = static_cast<int>(crtBounds_.getY()) + 3; y < static_cast<int>(crtBounds_.getBottom()) - 2; y += 3)
        g.drawHorizontalLine(y, crtBounds_.getX() + 2.0f, crtBounds_.getRight() - 2.0f);

    struct InfoRow
    {
        const char* key;
        const char* value;
    };
    static constexpr InfoRow kRows[] = {
        { "built by",   "crates" },
        { "built with", "google antigravity" },
        { "models",     "gemini helium & gemini 4 neon" },
        { "built on",   "december 30, 2026" },
        { "engine",     "c++20 / juce 8 / cmake (0-sample latency)" },
        { "formats",    "macos vst3 & au  |  windows vst3  |  linux vst3 & lv2" }
    };

    const int cx = static_cast<int>(crtBounds_.getX()) + 16;
    const int cw = static_cast<int>(crtBounds_.getWidth()) - 32;
    int ry = static_cast<int>(crtBounds_.getY()) + 14;

    for (const auto& row : kRows)
    {
        g.setColour(Palette::kPhosphor);
        g.setFont(makeRetroFont(10.0f, true));
        g.drawText(row.key, cx, ry, 96, 18, juce::Justification::centredLeft, false);

        g.setColour(Palette::kPhosphorDim);
        g.drawText(":", cx + 96, ry, 12, 18, juce::Justification::centred, false);

        g.setColour(Palette::kIvory);
        g.setFont(makeRetroFont(10.2f, false));
        g.drawText(row.value, cx + 112, ry, cw - 112, 18, juce::Justification::centredLeft, true);

        ry += 24;
    }

    // Subtle divider + build summary inside CRT
    g.setColour(Palette::kPhosphorDim.withAlpha(0.4f));
    g.drawHorizontalLine(ry + 6, crtBounds_.getX() + 14.0f, crtBounds_.getRight() - 14.0f);

    g.setColour(Palette::kIvoryMuted);
    g.setFont(makeRetroFont(9.4f, false));
    g.drawFittedText(
        "built by crates with google antigravity (gemini helium & gemini 4 neon) in december 2026. "
        "drag any module header left or right to reorder the signal chain; hover any control for help.",
        cx, ry + 14, cw, 34, juce::Justification::centredLeft, 3);

    // GitHub label above hyperlink
    g.setColour(Palette::kIvoryMuted);
    g.setFont(makeRetroFont(9.2f, true));
    g.drawText("github repository", dx + 22, static_cast<int>(crtBounds_.getBottom()) + 12,
               dw - 44, 14, juce::Justification::centred, false);
}

void AboutOverlay::resized()
{
    const float w = std::min(580.0f, static_cast<float>(getWidth() - 100));
    const float h = std::min(368.0f, static_cast<float>(getHeight() - 100));
    dialogBounds_ = { (static_cast<float>(getWidth()) - w) * 0.5f,
                      (static_cast<float>(getHeight()) - h) * 0.5f,
                      w, h };

    const int dx = static_cast<int>(dialogBounds_.getX());
    const int dy = static_cast<int>(dialogBounds_.getY());
    const int dw = static_cast<int>(dialogBounds_.getWidth());

    closeBtn_.setBounds(dx + dw - 88, dy + 22, 66, 26);
    crtBounds_ = { dialogBounds_.getX() + 20.0f,
                   dialogBounds_.getY() + 76.0f,
                   dialogBounds_.getWidth() - 40.0f,
                   214.0f };

    githubLink_.setBounds(dx + 24, static_cast<int>(crtBounds_.getBottom()) + 28, dw - 48, 24);
}
} // namespace cratewarmer::ui
