#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <utility>
#include <vector>

namespace chonkbox
{
struct PresetEntry
{
    juce::String name;
    juce::String category;
    bool isFactory = true;
    juce::File file;
    std::vector<std::pair<const char*, float>> factoryValues;
};

/**
 * Manages curated factory presets across all 8 CHONKBOX categories plus
 * optional user presets saved as XML files under Application Support.
 */
class PresetManager
{
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& apvts);

    [[nodiscard]] const std::vector<PresetEntry>& getAllPresets() const noexcept { return presets_; }
    [[nodiscard]] juce::StringArray getCategories() const;
    [[nodiscard]] std::vector<int> getIndicesForCategory(const juce::String& category) const;

    [[nodiscard]] int getNumPresets() const noexcept { return static_cast<int>(presets_.size()); }
    [[nodiscard]] int getCurrentIndex() const noexcept { return currentIndex_; }
    [[nodiscard]] juce::String getCurrentName() const;
    [[nodiscard]] juce::String getPresetName(int index) const;

    bool loadPreset(int index);
    bool loadNextInCategory(const juce::String& category);
    bool loadPrevInCategory(const juce::String& category);

    /** Saves the current APVTS state as a user preset (only when explicitly invoked). */
    bool saveUserPreset(const juce::String& name, const juce::String& category);
    bool deleteUserPreset(int index);

    void refreshUserPresets();

private:
    void buildFactoryPresets();
    static juce::File getUserPresetDir();

    juce::AudioProcessorValueTreeState& apvts_;
    std::vector<PresetEntry> presets_;
    int currentIndex_ = 0;
};
} // namespace chonkbox
