#include "plugin/PresetManager.h"
#include "plugin/ParameterIDs.h"

namespace cratewarmer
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

    // 0. INIT - Clean (exact default load state — zero coloration!)
    presets_.push_back({
        "INIT - Clean", "Clean Color",
        "All modules OFF, neutral post-chain (transparent pass-through)",
        true, {}, {}
    });

    // 1. Soul Velvet 15 ips
    presets_.push_back({
        "Soul Velvet 15 ips", "Soul",
        "Silky Vintage Tape | gentle Tube bloom | soft glue for Rhodes & soul loops",
        true, {},
        { { kRouting, 2 },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.34f },
          { kTapeBias, 0.56f }, { kTapeLowEmph, 0.38f }, { kTapeHighEmph, 0.54f }, { kTapeComp, 0.25f }, { kTapeMix, 0.85f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.22f }, { kSatEven, 0.58f }, { kSatOdd, 0.14f }, { kSatMix, 0.50f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLowDb, 1.2f }, { kToneHighDb, 0.0f }, { kToneHfSoften, 0.10f },
          { kDynEnabled, 1 }, { kDynComp, 0.28f }, { kDynAttackMs, 18.0f }, { kDynReleaseMs, 160.0f }, { kDynDensity, 0.32f }, { kDynMix, 0.65f },
          { kMacroWarmth, 0.25f }, { kMacroWeight, 0.18f } }
    });

    // 2. SP-1200 Boom Bap Kick/Snare
    presets_.push_back({
        "SP-1200 Boom Bap", "SP Character",
        "26.04 kHz 12-bit linear | Out 1-2 SSM2044 snap | Transformer punch",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.68f }, { kSamplerAlias, 0.58f }, { kSamplerQuantMode, 0 }, { kSp1200OutMode, 0 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.36f }, { kSatCharacter, 0.62f }, { kSatEven, 0.30f }, { kSatOdd, 0.45f }, { kSatMix, 0.62f },
          { kDynEnabled, 1 }, { kDynComp, 0.42f }, { kDynAttackMs, 11.0f }, { kDynReleaseMs, 95.0f }, { kDynDensity, 0.48f }, { kDynMix, 0.80f },
          { kToneEnabled, 1 }, { kTonePlacement, 2 }, { kToneLowDb, 2.2f }, { kToneLowEmph, 0.40f }, { kToneHighDb, 0.5f },
          { kMacroWeight, 0.22f }, { kMacroCrunch, 0.12f } }
    });

    // 3. SP-1200 Raw Hats (Out 7-8)
    presets_.push_back({
        "SP-1200 Raw Hats", "SP Character",
        "Unfiltered Out 7-8 crunch | ringing 26 kHz foldover | sharp hi-hat sizzle",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 11.5f }, { kSamplerRateHz, 24000.0f },
          { kSamplerRecon, 0.10f }, { kSamplerAlias, 0.96f }, { kSamplerQuantMode, 1 }, { kSp1200OutMode, 2 },
          { kToneEnabled, 1 }, { kTonePlacement, 2 }, { kToneHpfHz, 260.0f }, { kToneHighDb, 1.8f },
          { kSatEnabled, 1 }, { kSatModel, 2 }, { kSatDrive, 0.28f }, { kSatOdd, 0.55f }, { kSatMix, 0.48f },
          { kMacroTexture, 0.72f }, { kMacroCrunch, 0.25f } }
    });

    // 4. MPC60 Tight Drums
    presets_.push_back({
        "MPC60 Tight Drums", "Boom Bap",
        "40 kHz companded 12-bit | L4003 pre/de-emphasis sheen | punchy bus glue",
        true, {},
        { { kRouting, 3 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 40000.0f },
          { kSamplerRecon, 0.92f }, { kSamplerAlias, 0.28f }, { kSamplerQuantMode, 0 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.28f }, { kTapeComp, 0.30f }, { kTapeMix, 0.65f },
          { kDynEnabled, 1 }, { kDynComp, 0.48f }, { kDynAttackMs, 14.0f }, { kDynReleaseMs, 85.0f }, { kDynDensity, 0.50f }, { kDynMix, 0.75f },
          { kMacroWeight, 0.28f }, { kMacroTexture, 0.56f } }
    });

    // 5. Akai S950 Warm Chop
    presets_.push_back({
        "S950 Warm Chop", "Soul",
        "18 kHz variable rate | steep MF6-50 Butterworth roll-off | fat sample body",
        true, {},
        { { kRouting, 0 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 20500.0f },
          { kSamplerRecon, 0.82f }, { kSamplerAlias, 0.18f }, { kSamplerQuantMode, 0 },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.32f }, { kTapeLowEmph, 0.42f }, { kTapeHighEmph, 0.55f }, { kTapeMix, 0.72f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLowDb, 1.5f }, { kToneHfSoften, 0.08f },
          { kMacroWarmth, 0.28f }, { kMacroWeight, 0.20f } }
    });

    // 6. S950 Dark Sub Bass
    presets_.push_back({
        "S950 Dark Bass", "Boom Bap",
        "11.5 kHz Butterworth filter | Transformer LF weight | tight mono punch",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 11500.0f },
          { kSamplerRecon, 1.0f }, { kSamplerAlias, 0.10f }, { kSamplerQuantMode, 0 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.52f }, { kSatCharacter, 0.72f }, { kSatEven, 0.25f }, { kSatOdd, 0.50f }, { kSatMix, 0.78f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLpfHz, 4200.0f }, { kToneLowDb, 2.5f }, { kToneLowEmph, 0.55f },
          { kMacroWeight, 0.38f }, { kMacroTone, 0.35f } }
    });

    // 7. Buttery Master Bus
    presets_.push_back({
        "Buttery Master Bus", "Butter",
        "No sampler | Studio 30 ips tape | Console sheen | gentle bus glue",
        true, {},
        { { kRouting, 5 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.20f }, { kTapeBias, 0.62f },
          { kTapeLowEmph, 0.24f }, { kTapeHighEmph, 0.58f }, { kTapeComp, 0.18f }, { kTapeMix, 0.65f },
          { kSatEnabled, 1 }, { kSatModel, 3 }, { kSatDrive, 0.22f }, { kSatEven, 0.42f }, { kSatOdd, 0.15f }, { kSatMix, 0.48f },
          { kDynEnabled, 1 }, { kDynComp, 0.20f }, { kDynAttackMs, 24.0f }, { kDynReleaseMs, 190.0f }, { kDynDensity, 0.28f }, { kDynMix, 0.50f },
          { kMacroWarmth, 0.22f }, { kMacroTone, 0.54f } }
    });

    // 8. Hot Reel 7.5 ips
    presets_.push_back({
        "Hot Reel 7.5 ips", "Tape",
        "Saturated slow tape | deep head bump | mono-tight capstan wobble",
        true, {},
        { { kRouting, 0 },
          { kTapeEnabled, 1 }, { kTapePersonality, 2 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.58f }, { kTapeBias, 0.42f },
          { kTapeLowEmph, 0.62f }, { kTapeHighEmph, 0.46f }, { kTapeComp, 0.48f }, { kTapeMix, 0.90f },
          { kMovEnabled, 1 }, { kMovWow, 0.20f }, { kMovFlutter, 0.14f }, { kMovDrift, 0.18f }, { kMovNoise, 0.08f }, { kMovWidth, 0.50f },
          { kMacroWarmth, 0.30f }, { kMacroTone, 0.46f } }
    });

    // 9. Dusty Crate Vinyl
    presets_.push_back({
        "Dusty Crate Vinyl", "Dust",
        "MPC60 + mono wobble | tasteful dust & hiss | rolled-off old-record warmth",
        true, {},
        { { kRouting, 4 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 32000.0f },
          { kSamplerRecon, 0.85f }, { kSamplerAlias, 0.35f },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.32f }, { kTapeMix, 0.72f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 65.0f }, { kToneLpfHz, 12500.0f }, { kToneHfSoften, 0.16f },
          { kMovEnabled, 1 }, { kMovWow, 0.24f }, { kMovFlutter, 0.16f }, { kMovDrift, 0.22f }, { kMovNoise, 0.28f }, { kMovClockInstab, 0.20f }, { kMovWidth, 0.44f },
          { kMacroWarmth, 0.24f }, { kMacroSub, 0.14f } }
    });

    // 10. Clean Analog Glow
    presets_.push_back({
        "Clean Analog Glow", "Clean Color",
        "Subtle Tube + Studio Tape warmth | zero degradation | airy sheen",
        true, {},
        { { kRouting, 5 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.15f }, { kTapeMix, 0.45f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.16f }, { kSatEven, 0.40f }, { kSatMix, 0.35f },
          { kMacroWarmth, 0.18f }, { kMacroTone, 0.56f } }
    });

    // 11. Haunted Tape Flip
    presets_.push_back({
        "Haunted Tape Flip", "Destroy",
        "GHOST reverse swells + subtle WARP | 9-bit SP crunch | heavy wobble & Transistor bite",
        true, {},
        { { kRouting, 4 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 9.0f }, { kSamplerRateHz, 14500.0f },
          { kSamplerRecon, 0.20f }, { kSamplerAlias, 0.88f }, { kSamplerQuantMode, 3 }, { kSp1200OutMode, 2 },
          { kTapeEnabled, 1 }, { kTapePersonality, 2 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.72f }, { kTapeBias, 0.25f }, { kTapeMix, 0.90f },
          { kSatEnabled, 1 }, { kSatModel, 2 }, { kSatDrive, 0.62f }, { kSatOdd, 0.78f }, { kSatMix, 0.72f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 150.0f }, { kToneLpfHz, 7200.0f },
          { kMovEnabled, 1 }, { kMovWow, 0.32f }, { kMovFlutter, 0.28f }, { kMovNoise, 0.22f }, { kMovClockInstab, 0.42f }, { kMovWidth, 0.45f },
          { kMacroTexture, 0.88f }, { kMacroCrunch, 0.45f }, { kMacroGhost, 0.48f }, { kMacroWarp, 0.18f } }
    });

    // 12. 90s Drum Bus Glue
    presets_.push_back({
        "90s Drum Bus Glue", "Boom Bap",
        "4:1 punch with 90 Hz SC HPF | Transformer body | crisp Studio 15 ips tape",
        true, {},
        { { kRouting, 3 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.26f }, { kTapeLowEmph, 0.32f }, { kTapeHighEmph, 0.56f }, { kTapeMix, 0.60f },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.30f }, { kSatEven, 0.28f }, { kSatOdd, 0.40f }, { kSatMix, 0.45f },
          { kDynEnabled, 1 }, { kDynComp, 0.44f }, { kDynRatio, 1 }, { kDynScHpf, 1 }, { kDynAttackMs, 16.0f }, { kDynReleaseMs, 95.0f }, { kDynDensity, 0.40f }, { kDynMix, 0.72f },
          { kMacroWeight, 0.20f } }
    });

    // 13. Parallel Drum Smash
    presets_.push_back({
        "Parallel Drum Smash", "Boom Bap",
        "14:1 all-buttons smash blended 42% parallel | Transistor edge | open top end",
        true, {},
        { { kRouting, 3 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 2 }, { kSatDrive, 0.42f }, { kSatOdd, 0.62f }, { kSatMix, 0.45f },
          { kDynEnabled, 1 }, { kDynComp, 0.72f }, { kDynRatio, 3 }, { kDynScHpf, 2 }, { kDynAttackMs, 4.0f }, { kDynReleaseMs, 68.0f }, { kDynDensity, 0.65f }, { kDynMix, 0.42f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLowDb, 1.5f }, { kToneHighDb, 1.2f } }
    });

    // 14. Filter Bass Isolation
    presets_.push_back({
        "Filter Bass Isolation", "Boom Bap",
        "Classic MPC/S950 resonant LPF bass flip | Bass Mono <140 Hz | Transformer weight",
        true, {},
        { { kRouting, 1 }, { kStereoMode, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 16000.0f }, { kSamplerRecon, 0.85f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLpfHz, 340.0f }, { kToneLpfRes, 0.62f }, { kToneLowDb, 3.0f }, { kToneLowEmph, 0.45f },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.40f }, { kSatMix, 0.60f },
          { kMacroWeight, 0.35f } }
    });

    // 15. 45 RPM SP-1200 Crunch
    presets_.push_back({
        "45 RPM SP Crunch", "SP Character",
        "Pitched-down 45->33 clock foldover | Out 1-2 SSM2044 snap | crispy drums",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.55f }, { kSamplerAlias, 0.64f }, { kSamplerResample, 0.44f }, { kSp1200OutMode, 0 },
          { kDynEnabled, 1 }, { kDynComp, 0.38f }, { kDynRatio, 1 }, { kDynAttackMs, 14.0f }, { kDynReleaseMs, 90.0f }, { kDynMix, 0.70f },
          { kMacroCrunch, 0.14f } }
    });

    // 16. SP-1200 Snare Crack
    presets_.push_back({
        "SP-1200 Snare Crack", "SP Character",
        "Out 3-6 punch | 2.4 kHz sweepable mid bite | fast 8:1 transient snap",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 11.5f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.45f }, { kSamplerAlias, 0.60f }, { kSp1200OutMode, 1 },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 110.0f }, { kToneMidDb, 2.8f }, { kToneMidHz, 2400.0f }, { kToneHighDb, 1.0f },
          { kDynEnabled, 1 }, { kDynComp, 0.40f }, { kDynRatio, 2 }, { kDynAttackMs, 22.0f }, { kDynReleaseMs, 75.0f }, { kDynMix, 0.75f } }
    });

    // 17. MPC60 Golden Era Chops
    presets_.push_back({
        "MPC60 Golden Chops", "Soul",
        "40 kHz companded sheen | subtle vinyl crackle | open Studio Tape air",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 40000.0f },
          { kSamplerRecon, 0.80f }, { kSamplerAlias, 0.24f },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.24f }, { kTapeHighEmph, 0.56f }, { kTapeMix, 0.55f },
          { kMovEnabled, 1 }, { kMovWow, 0.12f }, { kMovFlutter, 0.06f }, { kMovNoise, 0.14f }, { kMovNoiseFlavor, 1 } }
    });

    // 18. Rhodes Satin Bloom
    presets_.push_back({
        "Rhodes Satin Bloom", "Soul",
        "Lush Tube even harmonics | gentle 320 Hz mud dip | subtle stereo shimmer",
        true, {},
        { { kRouting, 2 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.28f }, { kSatEven, 0.65f }, { kSatOdd, 0.12f }, { kSatMix, 0.55f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneMidDb, -2.0f }, { kToneMidHz, 320.0f }, { kToneHighDb, 1.4f },
          { kMovEnabled, 1 }, { kMovWow, 0.14f }, { kMovDrift, 0.16f }, { kMovWidth, 0.62f },
          { kMacroWarmth, 0.26f } }
    });

    // 19. Tempo Ghost Swells (1/8)
    presets_.push_back({
        "Tempo Ghost 1/8", "Soul",
        "DAW-synced 1/8 reverse ghost swells | airy Vintage Tape | silky Tube glow",
        true, {},
        { { kRouting, 0 }, { kFxSync, 2 },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.24f }, { kTapeMix, 0.55f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.18f }, { kSatEven, 0.48f }, { kSatMix, 0.40f },
          { kMacroGhost, 0.46f }, { kMacroWarmth, 0.18f } }
    });

    // 20. Dotted Ghost Dream (1/8d)
    presets_.push_back({
        "Dotted Ghost 1/8d", "Soul",
        "Hypnotic dotted-eighth reverse pocket + gentle Warp movement | wide keys & guitar",
        true, {},
        { { kRouting, 5 }, { kFxSync, 3 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.18f }, { kTapeMix, 0.50f },
          { kMovEnabled, 1 }, { kMovWow, 0.18f }, { kMovDrift, 0.15f }, { kMovWidth, 0.64f },
          { kMacroGhost, 0.52f }, { kMacroWarp, 0.22f } }
    });

    // 21. Chipmunk Soul (+5 st)
    presets_.push_back({
        "Chipmunk Soul +5", "Pitch & Flip",
        "Classic +5 st spectral vocal chop flip with lifted formant + MPC60 grit",
        true, {},
        { { kRouting, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 1 }, { kPitchSemitones, 5.0f }, { kPitchFormant, 4.5f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 34000.0f }, { kSamplerRecon, 0.72f },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.28f }, { kTapeMix, 0.60f },
          { kMacroWarmth, 0.20f } }
    });

    // 22. Chopped & Screwed (-4 st)
    presets_.push_back({
        "Chopped & Screwed", "Pitch & Flip",
        "Deep -4 st vintage grain flip | dark formant | slow 7.5 ips tape & vinyl dust",
        true, {},
        { { kRouting, 0 },
          { kPitchEnabled, 1 }, { kPitchMode, 0 }, { kPitchSemitones, -4.0f }, { kPitchFormant, -3.5f },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.38f }, { kTapeLowEmph, 0.50f }, { kTapeMix, 0.78f },
          { kMovEnabled, 1 }, { kMovWow, 0.22f }, { kMovDrift, 0.20f }, { kMovNoise, 0.18f }, { kMovNoiseFlavor, 2 },
          { kMacroWeight, 0.28f } }
    });

    // 23. Clean Key Flip (-3 st)
    presets_.push_back({
        "Clean Key Flip -3", "Pitch & Flip",
        "Natural formant-preserving -3 st spectral transpose for full jazz/soul loops",
        true, {},
        { { kRouting, 5 }, { kHqMode, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 1 }, { kPitchSemitones, -3.0f }, { kPitchFormant, 0.0f },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.16f }, { kTapeMix, 0.45f } }
    });

    // 24. Vinyl Fine Detune (-18c)
    presets_.push_back({
        "Vinyl Fine Tune", "Pitch & Flip",
        "Subtle -18 cent turntable pitch offset for tuning off-pitch vinyl crates",
        true, {},
        { { kRouting, 5 },
          { kPitchEnabled, 1 }, { kPitchMode, 1 }, { kPitchSemitones, 0.0f }, { kPitchCents, -18.0f },
          { kMovEnabled, 1 }, { kMovNoise, 0.14f }, { kMovNoiseFlavor, 1 } }
    });

    // 25. Trap Vocal Snap (C Min)
    presets_.push_back({
        "Vocal Auto-Tune Cm", "Pitch & Flip",
        "Fast C Minor mono auto-tune snap | airy Tube presence | 2:1 vocal control",
        true, {},
        { { kRouting, 2 }, { kHqMode, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 2 }, { kPitchKey, 0 }, { kPitchScale, 2 }, { kPitchRetune, 0.92f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.22f }, { kSatEven, 0.50f }, { kSatMix, 0.40f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 95.0f }, { kToneHighDb, 1.8f },
          { kDynEnabled, 1 }, { kDynComp, 0.35f }, { kDynRatio, 0 }, { kDynAttackMs, 8.0f }, { kDynReleaseMs, 95.0f }, { kDynMix, 0.80f } }
    });

    // 26. 808 Sub Auto-Lock (C Pent)
    presets_.push_back({
        "808 Sub Auto-Lock", "Pitch & Flip",
        "Mono auto-tune locks unruly 808 glides into C Minor Pentatonic | Bass Mono + Transformer",
        true, {},
        { { kRouting, 3 }, { kStereoMode, 1 }, { kHqMode, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 2 }, { kPitchKey, 0 }, { kPitchScale, 3 }, { kPitchRetune, 0.85f },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.46f }, { kSatCharacter, 0.65f }, { kSatOdd, 0.52f }, { kSatMix, 0.68f },
          { kMacroWeight, 0.32f } }
    });

    // 27. Mastering HQ Tape (30 ips)
    presets_.push_back({
        "Master HQ 30 ips", "Butter",
        "4x HQ oversampling | ultra-clean 30 ips Studio Tape | 2:1 gentle glue | Bass Mono",
        true, {},
        { { kRouting, 5 }, { kHqMode, 2 }, { kStereoMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.14f }, { kTapeBias, 0.64f }, { kTapeLowEmph, 0.18f }, { kTapeHighEmph, 0.60f }, { kTapeMix, 0.50f },
          { kSatEnabled, 1 }, { kSatModel, 3 }, { kSatDrive, 0.16f }, { kSatEven, 0.35f }, { kSatMix, 0.35f },
          { kDynEnabled, 1 }, { kDynComp, 0.18f }, { kDynRatio, 0 }, { kDynScHpf, 1 }, { kDynAttackMs, 28.0f }, { kDynReleaseMs, 180.0f }, { kDynMix, 0.45f } }
    });

    // 28. Silk Console Bus
    presets_.push_back({
        "Silk Console Bus", "Butter",
        "2x HQ analog console summing sheen | subtle low punch | zero mud",
        true, {},
        { { kRouting, 5 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 3 }, { kSatDrive, 0.24f }, { kSatCharacter, 0.52f }, { kSatEven, 0.46f }, { kSatOdd, 0.14f }, { kSatMix, 0.58f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLowDb, 0.8f }, { kToneHighDb, 1.0f },
          { kMacroWarmth, 0.16f } }
    });

    // 29. Warm 808 Growl
    presets_.push_back({
        "Warm 808 Growl", "Boom Bap",
        "Iron-core Transformer harmonics for small-speaker translation | Bass Mono | 2x HQ",
        true, {},
        { { kRouting, 3 }, { kStereoMode, 1 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.54f }, { kSatCharacter, 0.70f }, { kSatEven, 0.32f }, { kSatOdd, 0.58f }, { kSatMix, 0.72f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLpfHz, 4800.0f }, { kToneLpfRes, 0.22f }, { kToneLowDb, 2.0f },
          { kMacroWeight, 0.30f } }
    });

    // 30. Sidechain Pump Loop
    presets_.push_back({
        "Kick Duck Loop", "Boom Bap",
        "Ready for DAW external sidechain kick ducking | warm MPC60 texture | 8:1 pump",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 36000.0f }, { kSamplerRecon, 0.75f },
          { kDynEnabled, 1 }, { kDynComp, 0.62f }, { kDynRatio, 2 }, { kDynScHpf, 0 }, { kDynExtSc, 1 },
          { kDynAttackMs, 3.0f }, { kDynReleaseMs, 115.0f }, { kDynDensity, 0.35f }, { kDynMix, 0.90f } }
    });

    // 31. Amp Hum & Crate Dust
    presets_.push_back({
        "Amp Hum & Dust", "Dust",
        "60 Hz vintage amp warmth | resonant mid-scoop | gentle tape sway",
        true, {},
        { { kRouting, 0 },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.30f }, { kTapeMix, 0.65f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 70.0f }, { kToneLpfHz, 11500.0f }, { kToneLpfRes, 0.20f },
          { kMovEnabled, 1 }, { kMovWow, 0.16f }, { kMovDrift, 0.14f }, { kMovNoise, 0.24f }, { kMovNoiseFlavor, 3 } }
    });

    // 32. Cassette 4-Track
    presets_.push_back({
        "Cassette 4-Track", "Tape",
        "Saturated 7.5 ips cassette print | tape hiss + flutter | punchy mid focus",
        true, {},
        { { kRouting, 0 },
          { kTapeEnabled, 1 }, { kTapePersonality, 2 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.64f }, { kTapeBias, 0.35f },
          { kTapeComp, 0.55f }, { kTapeHighEmph, 0.42f }, { kTapeMix, 0.92f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 85.0f }, { kToneMidDb, 1.8f }, { kToneMidHz, 1100.0f }, { kToneLpfHz, 11000.0f },
          { kMovEnabled, 1 }, { kMovWow, 0.26f }, { kMovFlutter, 0.24f }, { kMovNoise, 0.22f }, { kMovNoiseFlavor, 0 } }
    });

    // 33. S950 Resonant Piano
    presets_.push_back({
        "S950 Resonant Keys", "Soul",
        "22 kHz S950 bandwidth + warm resonant LPF sweep | silky Tube glow",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 22000.0f }, { kSamplerRecon, 0.78f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.24f }, { kSatEven, 0.55f }, { kSatMix, 0.48f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLpfHz, 5400.0f }, { kToneLpfRes, 0.38f } }
    });

    // 34. Liquid Warp & Sub
    presets_.push_back({
        "Liquid Warp & Sub", "Destroy",
        "2x HQ anti-aliased Warp wavefolder + -1 octave Sub + 1/16 tempo sync",
        true, {},
        { { kRouting, 4 }, { kHqMode, 1 }, { kFxSync, 1 },
          { kMacroWarp, 0.56f }, { kMacroSub, 0.42f }, { kMacroCrunch, 0.22f }, { kMacroWarmth, 0.20f } }
    });

    // 35. Lo-Fi Bell Ring Mod
    presets_.push_back({
        "Hollow Bell Ring", "Destroy",
        "2x HQ warm sine ring-mod + 1/8 Ghost swells + SP-1200 texture",
        true, {},
        { { kRouting, 4 }, { kHqMode, 1 }, { kFxSync, 2 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 10.5f }, { kSamplerRateHz, 20000.0f }, { kSamplerRecon, 0.40f },
          { kMacroRing, 0.46f }, { kMacroGhost, 0.35f }, { kMacroWarmth, 0.22f } }
    });
}

juce::StringArray PresetManager::getCategories() const
{
    return { "All", "Butter", "Soul", "Tape", "SP Character", "Boom Bap", "Pitch & Flip", "Dust", "Destroy", "Clean Color", "User" };
}

std::vector<int> PresetManager::getIndicesForCategory(const juce::String& category,
                                                      const juce::String& searchQuery) const
{
    std::vector<int> indices;
    const bool all = category.isEmpty() || category.equalsIgnoreCase("All");
    const auto query = searchQuery.trim().toLowerCase();

    for (size_t i = 0; i < presets_.size(); ++i)
    {
        const auto& p = presets_[i];
        if (!all && !p.category.equalsIgnoreCase(category))
            continue;
        if (query.isNotEmpty()
            && !p.name.toLowerCase().contains(query)
            && !p.description.toLowerCase().contains(query)
            && !p.category.toLowerCase().contains(query))
            continue;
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
        return "INIT - Clean";
    return presets_[static_cast<size_t>(index)].name;
}

bool PresetManager::resetToInit()
{
    return loadPreset(0);
}

bool PresetManager::loadPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presets_.size()))
        return false;

    const auto& entry = presets_[static_cast<size_t>(index)];
    if (entry.isFactory)
    {
        for (auto* param : apvts_.processor.getParameters())
        {
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
                ranged->setValueNotifyingHost(ranged->getDefaultValue());
        }

        for (const auto& [paramId, plainValue] : entry.factoryValues)
        {
            if (auto* ranged = apvts_.getParameter(paramId))
                ranged->setValueNotifyingHost(ranged->convertTo0to1(plainValue));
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

bool PresetManager::loadNext()
{
    if (presets_.empty()) return false;
    return loadPreset((currentIndex_ + 1) % getNumPresets());
}

bool PresetManager::loadPrev()
{
    if (presets_.empty()) return false;
    const int prev = (currentIndex_ <= 0) ? (getNumPresets() - 1) : (currentIndex_ - 1);
    return loadPreset(prev);
}

bool PresetManager::saveUserPreset(const juce::String& name,
                                   const juce::String& category,
                                   const juce::String& description)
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
    state.setProperty("presetDescription", description.isEmpty() ? "Custom user preset" : description, nullptr);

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
        juce::String description = "Custom user preset";
        if (auto xml = juce::parseXML(f))
        {
            if (xml->hasAttribute("presetName"))
                displayName = xml->getStringAttribute("presetName", displayName);
            if (xml->hasAttribute("presetCategory"))
                category = xml->getStringAttribute("presetCategory", category);
            if (xml->hasAttribute("presetDescription"))
                description = xml->getStringAttribute("presetDescription", description);
        }
        presets_.push_back({ displayName, category, description, false, f, {} });
    }
}
} // namespace cratewarmer
