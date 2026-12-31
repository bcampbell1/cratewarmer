#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace cratewarmer::ui
{
/**
 * Hardware-styled CRT About window for CRATEWARMER (by Crates).
 * Displays build credits, Antigravity model info, build date, stack,
 * and a clickable link to the GitHub repository.
 */
class AboutOverlay final : public juce::Component
{
public:
    AboutOverlay();

    std::function<void()> onCloseRequested;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    juce::Rectangle<float> dialogBounds_;
    juce::Rectangle<float> crtBounds_;
    juce::HyperlinkButton githubLink_;
    juce::TextButton closeBtn_{ "close" };
};
} // namespace cratewarmer::ui
