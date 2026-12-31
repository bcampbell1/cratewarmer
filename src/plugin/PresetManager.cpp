#include "plugin/PresetManager.h"
#include "plugin/ParameterIDs.h"

namespace chonkbox
{
PresetManager::PresetManager(juce::AudioProcessorValueTreeState& apvts)
    : apvts_(apvts)
{
    buildFactoryPresets();
    refreshUserPresets();
}

juce::File PresetManager::getUserPresetDir()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Crates")
        .getChildFile("CRATEWARMER")
        .getChildFile("Presets");
}

void PresetManager::buildFactoryPresets()
{
    using namespace params;

    presets_.clear();

    // 1. Balanced Vintage (Default)
    presets_.push_back({
        "Balanced Vintage", "Butter", true, {},
        { { kRouting, 0 }, { kMacroTexture, 0.50f }, { kMacroWarmth, 0.50f }, { kMacroCrunch, 0.50f },
          { kMacroWeight, 0.50f }, { kMacroMovement, 0.50f }, { kMacroTone, 0.50f },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.25f }, { kTapeBias, 0.50f },
          { kTapeHarmonics, 0.30f }, { kTapeLowEmph, 0.30f }, { kTapeHighEmph, 0.50f }, { kTapeComp, 0.20f }, { kTapeMix, 0.80f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.65f }, { kSamplerAlias, 0.50f }, { kSamplerQuantMode, 0 }, { kSp1200OutMode, 0 },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.20f }, { kSatCharacter, 0.45f }, { kSatEven, 0.30f }, { kSatOdd, 0.25f }, { kSatMix, 0.55f },
          { kToneEnabled, 1 }, { kTonePlacement, 2 }, { kToneLowDb, 0.0f }, { kToneMidDb, 0.0f }, { kToneHighDb, 0.0f },
          { kToneHpfHz, 20.0f }, { kToneLpfHz, 20000.0f }, { kToneLowEmph, 0.15f }, { kToneHfSoften, 0.10f },
          { kDynEnabled, 1 }, { kDynComp, 0.20f }, { kDynAttackMs, 12.0f }, { kDynReleaseMs, 120.0f }, { kDynDensity, 0.25f }, { kDynMix, 0.75f },
          { kMovEnabled, 1 }, { kMovWow, 0.0f }, { kMovFlutter, 0.0f }, { kMovDrift, 0.0f }, { kMovNoise, 0.0f }, { kMovClockInstab, 0.0f }, { kMovWidth, 0.50f } }
    });

    // 2. Soul Break • Buttery Crunch
    presets_.push_back({
        "Soul Break - Buttery Crunch", "Soul", true, {},
        { { kRouting, 0 }, { kMacroTexture, 0.56f }, { kMacroWarmth, 0.68f }, { kMacroCrunch, 0.54f }, { kMacroWeight, 0.62f },
          { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.38f }, { kTapeLowEmph, 0.45f }, { kTapeMix, 0.85f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 26040.0f }, { kSamplerRecon, 0.70f }, { kSamplerAlias, 0.48f }, { kSp1200OutMode, 0 },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.35f }, { kSatEven, 0.55f }, { kSatMix, 0.65f },
          { kToneLowDb, 1.5f }, { kToneHighDb, -1.0f }, { kToneHfSoften, 0.25f },
          { kDynComp, 0.35f }, { kDynDensity, 0.40f }, { kDynMix, 0.80f },
          { kMovWow, 0.10f }, { kMovFlutter, 0.05f }, { kMovNoise, 0.06f } }
    });

    // 3. Silky Butter Bus
    presets_.push_back({
        "Silky Butter Bus", "Butter", true, {},
        { { kRouting, 2 }, { kMacroTexture, 0.34f }, { kMacroWarmth, 0.70f }, { kMacroWeight, 0.58f },
          { kTapePersonality, 0 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.22f }, { kTapeBias, 0.60f }, { kTapeMix, 0.70f },
          { kSamplerEnabled, 0 },
          { kSatEnabled, 1 }, { kSatModel, 3 }, { kSatDrive, 0.24f }, { kSatMix, 0.50f },
          { kToneLowDb, 0.8f }, { kToneHighDb, 0.6f }, { kToneHfSoften, 0.15f },
          { kDynComp, 0.28f }, { kDynAttackMs, 20.0f }, { kDynReleaseMs, 180.0f }, { kDynDensity, 0.38f }, { kDynMix, 0.65f },
          { kMovWow, 0.0f }, { kMovFlutter, 0.0f }, { kMovNoise, 0.0f } }
    });

    // 4. Clean Analog Sheen
    presets_.push_back({
        "Clean Analog Sheen", "Clean Color", true, {},
        { { kRouting, 5 }, { kMacroTexture, 0.26f }, { kMacroWarmth, 0.58f }, { kMacroTone, 0.58f },
          { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.18f }, { kTapeHighEmph, 0.62f }, { kTapeMix, 0.55f },
          { kSamplerEnabled, 0 },
          { kSatEnabled, 1 }, { kSatModel, 3 }, { kSatDrive, 0.18f }, { kSatEven, 0.35f }, { kSatMix, 0.45f },
          { kToneLowDb, 0.5f }, { kToneHighDb, 1.2f }, { kToneHfSoften, 0.0f },
          { kDynComp, 0.15f }, { kDynDensity, 0.22f }, { kDynMix, 0.50f },
          { kMovWow, 0.0f }, { kMovFlutter, 0.0f }, { kMovNoise, 0.0f } }
    });

    // 5. Warm Reel 7.5
    presets_.push_back({
        "Warm Reel 7.5", "Tape", true, {},
        { { kRouting, 0 }, { kMacroTexture, 0.45f }, { kMacroWarmth, 0.78f }, { kMacroTone, 0.36f },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.52f }, { kTapeBias, 0.55f },
          { kTapeLowEmph, 0.65f }, { kTapeHighEmph, 0.36f }, { kTapeComp, 0.42f }, { kTapeMix, 0.92f },
          { kSamplerEnabled, 0 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.25f }, { kSatMix, 0.45f },
          { kToneHfSoften, 0.30f },
          { kMovWow, 0.18f }, { kMovFlutter, 0.12f }, { kMovDrift, 0.16f }, { kMovNoise, 0.10f } }
    });

    // 6. SP-1200 Raw Grit
    presets_.push_back({
        "SP-1200 Raw Grit", "SP Character", true, {},
        { { kRouting, 1 }, { kMacroTexture, 0.76f }, { kMacroCrunch, 0.72f }, { kMacroWeight, 0.58f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.22f }, { kSamplerAlias, 0.90f }, { kSamplerQuantMode, 1 }, { kSp1200OutMode, 2 },
          { kTapePersonality, 1 }, { kTapeDrive, 0.30f }, { kTapeMix, 0.55f },
          { kSatEnabled, 1 }, { kSatModel, 2 }, { kSatDrive, 0.36f }, { kSatOdd, 0.55f }, { kSatMix, 0.55f },
          { kDynComp, 0.45f }, { kDynAttackMs, 8.0f }, { kDynReleaseMs, 95.0f }, { kDynDensity, 0.52f }, { kDynMix, 0.85f } }
    });

    // 7. SP-1200 Dynamic Tom
    presets_.push_back({
        "SP-1200 Dynamic Tom", "SP Character", true, {},
        { { kRouting, 1 }, { kMacroTexture, 0.58f }, { kMacroWarmth, 0.62f }, { kMacroCrunch, 0.55f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.92f }, { kSamplerAlias, 0.55f }, { kSamplerQuantMode, 0 }, { kSp1200OutMode, 0 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.32f }, { kSatMix, 0.55f },
          { kToneLowDb, 2.0f }, { kToneLowEmph, 0.45f },
          { kDynComp, 0.38f }, { kDynDensity, 0.42f } }
    });

    // 8. Dusty MPC60 Groove
    presets_.push_back({
        "Dusty MPC60 Groove", "Dust", true, {},
        { { kRouting, 4 }, { kMacroTexture, 0.62f }, { kMacroWarmth, 0.64f }, { kMacroMovement, 0.60f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 40000.0f },
          { kSamplerRecon, 0.85f }, { kSamplerAlias, 0.38f }, { kSamplerQuantMode, 0 },
          { kTapePersonality, 1 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.36f }, { kTapeMix, 0.78f },
          { kToneLpfHz, 12500.0f }, { kToneHfSoften, 0.35f },
          { kMovWow, 0.22f }, { kMovFlutter, 0.14f }, { kMovDrift, 0.20f }, { kMovNoise, 0.32f }, { kMovClockInstab, 0.18f } }
    });

    // 9. 90s Boom Bap Drums
    presets_.push_back({
        "90s Boom Bap Drums", "Boom Bap", true, {},
        { { kRouting, 3 }, { kMacroTexture, 0.68f }, { kMacroCrunch, 0.64f }, { kMacroWeight, 0.74f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 18500.0f },
          { kSamplerRecon, 0.90f }, { kSamplerAlias, 0.25f }, { kSamplerQuantMode, 0 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.48f }, { kSatCharacter, 0.65f }, { kSatMix, 0.72f },
          { kTapePersonality, 2 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.38f }, { kTapeLowEmph, 0.55f },
          { kDynComp, 0.52f }, { kDynAttackMs, 10.0f }, { kDynReleaseMs, 90.0f }, { kDynDensity, 0.60f }, { kDynMix, 0.85f } }
    });

    // 10. Lo-Fi Destroyed
    presets_.push_back({
        "Lo-Fi Destroyed", "Destroy", true, {},
        { { kRouting, 4 }, { kMacroTexture, 0.95f }, { kMacroCrunch, 0.92f }, { kMacroMovement, 0.80f }, { kMacroTone, 0.28f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 8.0f }, { kSamplerRateHz, 11500.0f },
          { kSamplerRecon, 0.15f }, { kSamplerAlias, 0.95f }, { kSamplerQuantMode, 3 }, { kSp1200OutMode, 2 },
          { kTapePersonality, 2 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.85f }, { kTapeBias, 0.18f }, { kTapeComp, 0.65f }, { kTapeMix, 1.0f },
          { kSatEnabled, 1 }, { kSatModel, 2 }, { kSatDrive, 0.78f }, { kSatOdd, 0.85f }, { kSatMix, 0.85f },
          { kToneHpfHz, 180.0f }, { kToneLpfHz, 5200.0f }, { kToneHfSoften, 0.60f },
          { kDynComp, 0.70f }, { kDynDensity, 0.75f }, { kDynMix, 0.90f },
          { kMovWow, 0.45f }, { kMovFlutter, 0.35f }, { kMovDrift, 0.40f }, { kMovNoise, 0.48f }, { kMovClockInstab, 0.55f } }
    });
}

juce::StringArray PresetManager::getCategories() const
{
    return { "All", "Butter", "Soul", "Tape", "SP Character", "Dust", "Boom Bap", "Destroy", "Clean Color" };
}

std::vector<int> PresetManager::getIndicesForCategory(const juce::String& category) const
{
    std::vector<int> indices;
    const bool all = category.isEmpty() || category.equalsIgnoreCase("All");
    for (size_t i = 0; i < presets_.size(); ++i)
    {
        if (all || presets_[i].category.equalsIgnoreCase(category))
            indices.push_back(static_cast<int>(i));
    }
    return indices;
}

juce::String PresetManager::getCurrentName() const
{
    return getPresetName(currentIndex_);
}

juce::String PresetManager::getPresetName(int index) const
{
    if (index < 0 || index >= static_cast<int>(presets_.size()))
        return "Balanced Vintage";
    return presets_[static_cast<size_t>(index)].name;
}

bool PresetManager::loadPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presets_.size()))
        return false;

    const auto& entry = presets_[static_cast<size_t>(index)];
    if (entry.isFactory)
    {
        // Reset parameters to their defaults first so partial overrides stay clean.
        for (auto* param : apvts_.processor.getParameters())
        {
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
                ranged->setValueNotifyingHost(ranged->getDefaultValue());
        }

        for (const auto& [paramId, plainValue] : entry.factoryValues)
        {
            if (auto* ranged = apvts_.getParameter(paramId))
            {
                const float norm = ranged->convertTo0to1(plainValue);
                ranged->setValueNotifyingHost(norm);
            }
        }
    }
    else if (entry.file.existsAsFile())
    {
        if (auto xml = juce::parseXML(entry.file))
        {
            if (xml->hasTagName(apvts_.state.getType()))
            {
                auto tree = juce::ValueTree::fromXml(*xml);
                if (tree.isValid())
                    apvts_.replaceState(tree);
            }
        }
        else
        {
            return false;
        }
    }

    currentIndex_ = index;
    return true;
}

bool PresetManager::loadNextInCategory(const juce::String& category)
{
    const auto indices = getIndicesForCategory(category);
    if (indices.empty())
        return false;

    for (size_t i = 0; i < indices.size(); ++i)
    {
        if (indices[i] == currentIndex_)
            return loadPreset(indices[(i + 1) % indices.size()]);
    }
    return loadPreset(indices.front());
}

bool PresetManager::loadPrevInCategory(const juce::String& category)
{
    const auto indices = getIndicesForCategory(category);
    if (indices.empty())
        return false;

    for (size_t i = 0; i < indices.size(); ++i)
    {
        if (indices[i] == currentIndex_)
        {
            const size_t prev = (i == 0) ? (indices.size() - 1) : (i - 1);
            return loadPreset(indices[prev]);
        }
    }
    return loadPreset(indices.front());
}

bool PresetManager::saveUserPreset(const juce::String& name, const juce::String& category)
{
    const auto cleanName = name.trim();
    if (cleanName.isEmpty())
        return false;

    auto dir = getUserPresetDir();
    if (!dir.createDirectory())
        return false;

    auto state = apvts_.copyState();
    state.setProperty("presetName", cleanName, nullptr);
    state.setProperty("presetCategory", category.isEmpty() ? "User" : category, nullptr);

    const auto file = dir.getChildFile(juce::File::createLegalFileName(cleanName) + ".xml");
    if (auto xml = state.createXml())
    {
        if (!xml->writeTo(file))
            return false;
        refreshUserPresets();
        for (size_t i = 0; i < presets_.size(); ++i)
        {
            if (presets_[i].file == file)
            {
                currentIndex_ = static_cast<int>(i);
                break;
            }
        }
        return true;
    }
    return false;
}

bool PresetManager::deleteUserPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presets_.size()))
        return false;

    const auto& entry = presets_[static_cast<size_t>(index)];
    if (entry.isFactory || !entry.file.existsAsFile())
        return false;

    const bool ok = entry.file.deleteFile();
    if (ok)
    {
        refreshUserPresets();
        currentIndex_ = juce::jlimit(0, std::max(0, getNumPresets() - 1), currentIndex_);
    }
    return ok;
}

void PresetManager::refreshUserPresets()
{
    presets_.erase(std::remove_if(presets_.begin(), presets_.end(),
                                  [](const PresetEntry& e) { return !e.isFactory; }),
                   presets_.end());

    const auto dir = getUserPresetDir();
    if (!dir.isDirectory())
        return;

    for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, "*.xml"))
    {
        juce::String category = "User";
        juce::String displayName = f.getFileNameWithoutExtension();
        if (auto xml = juce::parseXML(f))
        {
            if (xml->hasAttribute("presetName"))
                displayName = xml->getStringAttribute("presetName", displayName);
            if (xml->hasAttribute("presetCategory"))
                category = xml->getStringAttribute("presetCategory", category);
        }
        presets_.push_back({ displayName, category, false, f, {} });
    }
}
} // namespace chonkbox
