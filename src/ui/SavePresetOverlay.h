#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace cratewarmer::ui
{
/**
 * Custom hardware-styled CRT Save Preset dialog matching PresetBrowserOverlay & AboutOverlay.
 * Eliminates the generic OS/JUCE AlertWindow for cohesive hardware styling.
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
    juce::StringArray categories_{ "User", "Boom Bap", "Soul", "SP Character", "Tape", "Pitch & Flip", "Butter", "Destroy" };
    std::vector<std::unique_ptr<juce::TextButton>> catButtons_;
    juce::String selectedCategory_{ "User" };

    juce::TextButton saveBtn_{ "save" };
    juce::TextButton cancelBtn_{ "cancel" };
};
} // namespace cratewarmer::ui
