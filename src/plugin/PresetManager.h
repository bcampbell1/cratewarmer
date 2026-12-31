#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <utility>
#include <vector>

namespace cratewarmer
{
struct PresetEntry
{
    juce::String name;
    juce::String category;
    juce::String description;
    bool isFactory = true;
    juce::File file;
    std::vector<std::pair<const char*, float>> factoryValues;
};

/**
 * Manages curated factory presets (starting with INIT - Clean) plus optional
 * user presets stored under Application Support/Crates/CRATEWARMER/Presets/.
 */
class PresetManager
{
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& apvts);

    [[nodiscard]] const std::vector<PresetEntry>& getAllPresets() const noexcept { return presets_; }
    [[nodiscard]] juce::StringArray getCategories() const;
    [[nodiscard]] std::vector<int> getIndicesForCategory(const juce::String& category,
                                                         const juce::String& searchQuery = {}) const;

    [[nodiscard]] int getNumPresets() const noexcept { return static_cast<int>(presets_.size()); }
    [[nodiscard]] int getCurrentIndex() const noexcept { return currentIndex_; }
    [[nodiscard]] juce::String getCurrentName() const;
    [[nodiscard]] juce::String getPresetName(int index) const;

    bool loadPreset(int index);
    bool resetToInit();
    bool loadNext();
    bool loadPrev();

    bool saveUserPreset(const juce::String& name, const juce::String& category,
                        const juce::String& description = {});
    bool deleteUserPreset(int index);
    void refreshUserPresets();

private:
    void buildFactoryPresets();
    static juce::File getUserPresetDir();

    juce::AudioProcessorValueTreeState& apvts_;
    std::vector<PresetEntry> presets_;
    int currentIndex_ = 0;
};
} // namespace cratewarmer
