#pragma once

#include "plugin/PresetManager.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace cratewarmer::ui
{
/**
 * Full browsable dusty phosphor green CRT Preset Browser overlay.
 * Houses category filtering, live search, preset descriptions, and user-preset deletion.
 */
class PresetBrowserOverlay final : public juce::Component,
                                   private juce::ListBoxModel
{
public:
    explicit PresetBrowserOverlay(PresetManager& presetManager);

    std::function<void()> onPresetLoaded;
    std::function<void()> onCloseRequested;

    void refreshList();
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    int getNumRows() override;
    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void deleteKeyPressed(int lastRowSelected) override;

    PresetManager& presetManager_;
    juce::String activeCategory_{ "All" };
    std::vector<int> filteredIndices_;

    juce::Rectangle<float> dialogBounds_;
    juce::Label titleLabel_{ {}, "PRESET BROWSER" };
    juce::TextEditor searchBox_;
    juce::TextButton deleteBtn_{ "DEL" };
    juce::TextButton closeBtn_{ "CLOSE" };
    std::vector<std::unique_ptr<juce::TextButton>> categoryButtons_;
    juce::ListBox listBox_;
};
} // namespace cratewarmer::ui
