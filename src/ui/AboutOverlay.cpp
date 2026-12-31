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

    githubLink_.setFont(makeRetroFont(10.8f, true), false, juce::Justification::centred);
    githubLink_.setColour(juce::HyperlinkButton::textColourId, Palette::kCrimson);
    githubLink_.setTooltip("opens the CRATEWARMER github repository in your browser.");
    addAndMakeVisible(githubLink_);

    closeBtn_.setComponentID("darkKey");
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
    g.fillAll(juce::Colour(0xa816191b));

    drawMpcPanel(g, dialogBounds_, 5.0f, false);

    // Dark charcoal MPC header band with 2px crimson stripe & pure Option A wordmark (no logo, no tagline)
    const auto headerRect = dialogBounds_.withHeight(58.0f);
    drawDarkBand(g, headerRect, 5.0f, true);

    const int dx = static_cast<int>(dialogBounds_.getX());
    const int dy = static_cast<int>(dialogBounds_.getY());
    const int dw = static_cast<int>(dialogBounds_.getWidth());

    g.setColour(Palette::kWordmarkLight);
    g.setFont(makeWordmarkFont(20.0f));
    g.drawText("CRATEWARMER", dx + 20, dy + 10, 260, 24, juce::Justification::centredLeft, false);

    g.setColour(Palette::kTeal);
    g.setFont(makeRetroFont(9.0f, true));
    g.drawText("by crates  |  v0.3.0", dx + 20, dy + 35, 240, 14, juce::Justification::centredLeft, false);

    // Recessed backlit teal-slate MPC60 II LCD readout
    drawLcdWell(g, crtBounds_, 3.5f, true);

    struct InfoRow
    {
        const char* key;
        const char* value;
    };
    static constexpr InfoRow kRows[] = {
        { "built by",   "crates" },
        { "built with", "google antigravity" },
        { "models",     "gemini helium & gemini 4 neon" },
        { "built on",   "december 31, 2026" },
        { "engine",     "c++20 / juce 8 / cmake (0-sample latency default)" },
        { "formats",    "macos vst3 & au  |  windows vst3  |  linux vst3 & lv2" }
    };

    const int cx = static_cast<int>(crtBounds_.getX()) + 16;
    const int cw = static_cast<int>(crtBounds_.getWidth()) - 32;
    int ry = static_cast<int>(crtBounds_.getY()) + 14;

    for (const auto& row : kRows)
    {
        g.setColour(Palette::kTeal);
        g.setFont(makeRetroFont(9.8f, true));
        g.drawText(row.key, cx, ry, 92, 18, juce::Justification::centredLeft, false);

        g.setColour(Palette::kTealMuted);
        g.drawText(":", cx + 92, ry, 12, 18, juce::Justification::centred, false);

        g.setColour(Palette::kTealBright);
        g.setFont(makeRetroFont(9.8f, false));
        g.drawText(row.value, cx + 108, ry, cw - 108, 18, juce::Justification::centredLeft, true);

        ry += 23;
    }

    g.setColour(Palette::kLcdGrid);
    g.drawHorizontalLine(ry + 5, crtBounds_.getX() + 14.0f, crtBounds_.getRight() - 14.0f);

    g.setColour(Palette::kTealMuted);
    g.setFont(makeRetroFont(9.0f, false));
    g.drawFittedText(
        "built by crates with google antigravity (gemini helium & gemini 4 neon) in december 2026. "
        "drag any module header left or right to reorder the signal chain; hover any control for help.",
        cx, ry + 12, cw, 34, juce::Justification::centredLeft, 3);

    g.setColour(Palette::kInkSub);
    g.setFont(makeRetroFont(8.8f, true));
    g.drawText("github repository", dx + 22, static_cast<int>(crtBounds_.getBottom()) + 10,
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

    closeBtn_.setBounds(dx + dw - 84, dy + 16, 66, 25);
    crtBounds_ = { dialogBounds_.getX() + 18.0f,
                   dialogBounds_.getY() + 72.0f,
                   dialogBounds_.getWidth() - 36.0f,
                   214.0f };

    githubLink_.setBounds(dx + 24, static_cast<int>(crtBounds_.getBottom()) + 26, dw - 48, 24);
}
} // namespace cratewarmer::ui
