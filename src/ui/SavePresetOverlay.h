#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace cratewarmer::ui
{
/**
 * Custom Tactile Minimalist MPC60 II Save Preset dialog.
 * Matches PresetBrowserOverlay & AboutOverlay with dark slate header,
 * backlit teal-slate LCD name input, and stone-grey category keys.
 */
class SavePresetOverlay final : public juce::Component
{
public:
    SavePresetOverlay();

    void openWithDefaultName(const juce::String& defaultName);

    std::function<void(const juce::String& name, const juce::String& category)> onSaveConfirmed;
    std::function<void()> onCloseRequested;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void confirmSave();

    juce::Rectangle<float> dialogBounds_;
    juce::TextEditor nameEditor_;
    juce::StringArray categories_{
        "User", "Drums & Breaks", "Samplers", "Soul & Keys", "Bass & 808",
        "Vocals & Chops", "Tape & Mix Bus", "Pitch & Flip", "Creative FX", "Clean"
    };
    std::vector<std::unique_ptr<juce::TextButton>> catButtons_;
    juce::String selectedCategory_{ "User" };

    juce::TextButton saveBtn_{ "save" };
    juce::TextButton cancelBtn_{ "cancel" };
};
} // namespace cratewarmer::ui
