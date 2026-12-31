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

    // =========================================================================
    // CLEAN (Transparent starting points & subtle analog sheen)
    // =========================================================================

    // 0. INIT - Clean (exact default load state — zero coloration, 0-sample latency)
    presets_.push_back({
        "INIT - Clean", "Clean",
        "All modules off, neutral master stage (transparent pass-through)",
        true, {}, {}
    });

    // 1. Clean Analog Glow
    presets_.push_back({
        "Clean Analog Glow", "Clean",
        "Subtle 30 ips Studio Tape + gentle Tube bloom — open air, zero degradation",
        true, {},
        { { kRouting, 5 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.16f },
          { kTapeBias, 0.60f }, { kTapeLowEmph, 0.20f }, { kTapeHighEmph, 0.56f }, { kTapeMix, 0.45f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.16f }, { kSatEven, 0.42f }, { kSatOdd, 0.08f }, { kSatMix, 0.35f },
          { kMacroWarmth, 0.16f }, { kMacroTone, 0.53f } }
    });

    // =========================================================================
    // DRUMS & BREAKS (Punch, glue, snap, and sidechain pumping)
    // =========================================================================

    // 2. 90s Drum Bus Glue
    presets_.push_back({
        "90s Drum Bus Glue", "Drums & Breaks",
        "4:1 punch with 90 Hz SC HPF | Transformer body | crisp 15 ips Studio Tape",
        true, {},
        { { kRouting, 3 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.26f },
          { kTapeLowEmph, 0.32f }, { kTapeHighEmph, 0.55f }, { kTapeComp, 0.22f }, { kTapeMix, 0.62f },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.30f }, { kSatEven, 0.26f }, { kSatOdd, 0.38f }, { kSatMix, 0.45f },
          { kDynEnabled, 1 }, { kDynComp, 0.44f }, { kDynRatio, 1 }, { kDynScHpf, 1 },
          { kDynAttackMs, 16.0f }, { kDynReleaseMs, 95.0f }, { kDynDensity, 0.38f }, { kDynMix, 0.72f },
          { kMacroWeight, 0.18f } }
    });

    // 3. MPC60 Tight Drums
    presets_.push_back({
        "MPC60 Tight Drums", "Drums & Breaks",
        "40 kHz companded 12-bit sheen | 90 Hz SC HPF glue | tight boom-bap punch",
        true, {},
        { { kRouting, 3 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 40000.0f },
          { kSamplerRecon, 0.90f }, { kSamplerAlias, 0.28f }, { kSamplerQuantMode, 0 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.26f },
          { kTapeComp, 0.28f }, { kTapeHighEmph, 0.54f }, { kTapeMix, 0.62f },
          { kDynEnabled, 1 }, { kDynComp, 0.46f }, { kDynRatio, 1 }, { kDynScHpf, 1 },
          { kDynAttackMs, 14.0f }, { kDynReleaseMs, 85.0f }, { kDynDensity, 0.45f }, { kDynMix, 0.74f },
          { kMacroWeight, 0.24f }, { kMacroTexture, 0.56f } }
    });

    // 4. Parallel Drum Smash
    presets_.push_back({
        "Parallel Drum Smash", "Drums & Breaks",
        "14:1 all-buttons smash blended 40% parallel | 180 Hz SC HPF | Transistor bite",
        true, {},
        { { kRouting, 3 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 2 }, { kSatDrive, 0.42f }, { kSatOdd, 0.60f }, { kSatMix, 0.45f },
          { kDynEnabled, 1 }, { kDynComp, 0.70f }, { kDynRatio, 3 }, { kDynScHpf, 2 },
          { kDynAttackMs, 4.0f }, { kDynReleaseMs, 68.0f }, { kDynDensity, 0.62f }, { kDynMix, 0.40f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLowDb, 1.4f }, { kToneHighDb, 1.0f } }
    });

    // 5. SP-1200 Snare Crack
    presets_.push_back({
        "SP-1200 Snare Crack", "Drums & Breaks",
        "Out 3-6 grit | 2.4 kHz sweepable mid snap | fast 8:1 transient crack",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 11.5f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.48f }, { kSamplerAlias, 0.58f }, { kSp1200OutMode, 1 },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 105.0f }, { kToneMidDb, 2.6f }, { kToneMidHz, 2400.0f }, { kToneHighDb, 1.0f },
          { kDynEnabled, 1 }, { kDynComp, 0.40f }, { kDynRatio, 2 }, { kDynScHpf, 1 },
          { kDynAttackMs, 22.0f }, { kDynReleaseMs, 75.0f }, { kDynMix, 0.72f } }
    });

    // 6. SP-1200 Raw Hats
    presets_.push_back({
        "SP-1200 Raw Hats", "Drums & Breaks",
        "Unfiltered Out 7-8 crunch | ringing 24 kHz foldover | sharp hi-hat sizzle",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 11.5f }, { kSamplerRateHz, 24000.0f },
          { kSamplerRecon, 0.14f }, { kSamplerAlias, 0.92f }, { kSamplerQuantMode, 1 }, { kSp1200OutMode, 2 },
          { kToneEnabled, 1 }, { kTonePlacement, 2 }, { kToneHpfHz, 260.0f }, { kToneHighDb, 1.6f },
          { kSatEnabled, 1 }, { kSatModel, 2 }, { kSatDrive, 0.28f }, { kSatOdd, 0.52f }, { kSatMix, 0.46f },
          { kMacroTexture, 0.70f }, { kMacroCrunch, 0.22f } }
    });

    // 7. Kick Duck Loop
    presets_.push_back({
        "Kick Duck Loop", "Drums & Breaks",
        "External sidechain kick-ducking pocket | 8:1 pump | warm MPC60 glue",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 36000.0f },
          { kSamplerRecon, 0.78f }, { kSamplerAlias, 0.25f },
          { kDynEnabled, 1 }, { kDynComp, 0.62f }, { kDynRatio, 2 }, { kDynScHpf, 0 }, { kDynExtSc, 1 },
          { kDynAttackMs, 3.0f }, { kDynReleaseMs, 115.0f }, { kDynDensity, 0.32f }, { kDynMix, 0.88f } }
    });

    // =========================================================================
    // SAMPLERS (Pure, side-by-side hardware architecture showcases)
    // =========================================================================

    // 8. SP-1200 Boom Bap
    presets_.push_back({
        "SP-1200 Boom Bap", "Samplers",
        "26.04 kHz 12-bit linear | Out 1-2 SSM2044 filter | Transformer punch",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.66f }, { kSamplerAlias, 0.56f }, { kSamplerQuantMode, 0 }, { kSp1200OutMode, 0 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.34f }, { kSatCharacter, 0.58f },
          { kSatEven, 0.28f }, { kSatOdd, 0.42f }, { kSatMix, 0.58f },
          { kDynEnabled, 1 }, { kDynComp, 0.40f }, { kDynRatio, 1 }, { kDynScHpf, 1 },
          { kDynAttackMs, 12.0f }, { kDynReleaseMs, 95.0f }, { kDynDensity, 0.42f }, { kDynMix, 0.74f },
          { kToneEnabled, 1 }, { kTonePlacement, 2 }, { kToneLowDb, 1.8f }, { kToneLowEmph, 0.32f }, { kToneHighDb, 0.6f },
          { kMacroWeight, 0.18f }, { kMacroCrunch, 0.10f } }
    });

    // 9. SP-1200 45 RPM Crunch
    presets_.push_back({
        "45 RPM SP Crunch", "Samplers",
        "Pitched-down 45->33 rpm clock foldover | Out 1-2 SSM2044 snap | crispy grit",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 26040.0f },
          { kSamplerRecon, 0.56f }, { kSamplerAlias, 0.62f }, { kSamplerResample, 0.44f }, { kSp1200OutMode, 0 },
          { kDynEnabled, 1 }, { kDynComp, 0.36f }, { kDynRatio, 1 }, { kDynScHpf, 1 },
          { kDynAttackMs, 14.0f }, { kDynReleaseMs, 90.0f }, { kDynMix, 0.68f },
          { kMacroCrunch, 0.14f } }
    });

    // 10. MPC60 Golden Chops
    presets_.push_back({
        "MPC60 Golden Chops", "Samplers",
        "40 kHz L4003 12-bit compander sheen | light vinyl crackle | open Studio Tape air",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 40000.0f },
          { kSamplerRecon, 0.82f }, { kSamplerAlias, 0.24f },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.22f },
          { kTapeHighEmph, 0.56f }, { kTapeMix, 0.55f },
          { kMovEnabled, 1 }, { kMovWow, 0.10f }, { kMovFlutter, 0.05f }, { kMovNoise, 0.14f }, { kMovNoiseFlavor, 1 } }
    });

    // 11. S950 Warm Chop
    presets_.push_back({
        "S950 Warm Chop", "Samplers",
        "20.5 kHz variable rate | steep MF6-50 Butterworth warmth | fat sample body",
        true, {},
        { { kRouting, 0 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 20500.0f },
          { kSamplerRecon, 0.82f }, { kSamplerAlias, 0.18f }, { kSamplerQuantMode, 0 },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.30f },
          { kTapeLowEmph, 0.38f }, { kTapeHighEmph, 0.55f }, { kTapeMix, 0.72f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLowDb, 1.4f }, { kToneHfSoften, 0.06f },
          { kMacroWarmth, 0.24f }, { kMacroWeight, 0.18f } }
    });

    // 12. S950 Resonant Keys
    presets_.push_back({
        "S950 Resonant Keys", "Samplers",
        "22 kHz S950 bandwidth + warm resonant LPF sweep | silky Tube glow",
        true, {},
        { { kRouting, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 22000.0f },
          { kSamplerRecon, 0.80f }, { kSamplerAlias, 0.16f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.24f }, { kSatEven, 0.52f }, { kSatMix, 0.48f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLpfHz, 6200.0f }, { kToneLpfRes, 0.34f } }
    });

    // =========================================================================
    // SOUL & KEYS (Warm loops, Rhodes, pianos, vinyl crates)
    // =========================================================================

    // 13. Soul Velvet 15 ips
    presets_.push_back({
        "Soul Velvet 15 ips", "Soul & Keys",
        "Silky Vintage Tape | gentle Tube bloom | soft 2:1 glue for Rhodes & soul loops",
        true, {},
        { { kRouting, 2 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.32f },
          { kTapeBias, 0.56f }, { kTapeLowEmph, 0.36f }, { kTapeHighEmph, 0.54f }, { kTapeComp, 0.24f }, { kTapeMix, 0.82f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.22f }, { kSatEven, 0.56f }, { kSatOdd, 0.12f }, { kSatMix, 0.48f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLowDb, 1.2f }, { kToneHighDb, 0.2f }, { kToneHfSoften, 0.08f },
          { kDynEnabled, 1 }, { kDynComp, 0.26f }, { kDynRatio, 0 }, { kDynScHpf, 1 },
          { kDynAttackMs, 18.0f }, { kDynReleaseMs, 160.0f }, { kDynDensity, 0.30f }, { kDynMix, 0.62f },
          { kMacroWarmth, 0.22f }, { kMacroWeight, 0.16f } }
    });

    // 14. Rhodes Satin Bloom
    presets_.push_back({
        "Rhodes Satin Bloom", "Soul & Keys",
        "2x HQ Tube even harmonics | gentle 320 Hz mud dip | subtle stereo drift",
        true, {},
        { { kRouting, 2 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.28f }, { kSatEven, 0.64f }, { kSatOdd, 0.12f }, { kSatMix, 0.54f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneMidDb, -1.8f }, { kToneMidHz, 320.0f }, { kToneHighDb, 1.3f },
          { kMovEnabled, 1 }, { kMovWow, 0.14f }, { kMovDrift, 0.15f }, { kMovWidth, 0.62f },
          { kMacroWarmth, 0.24f } }
    });

    // 15. Dusty Crate Vinyl
    presets_.push_back({
        "Dusty Crate Vinyl", "Soul & Keys",
        "MPC60 + authentic vinyl crackle | mono-tight turntable sway | warm record roll-off",
        true, {},
        { { kRouting, 4 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 32000.0f },
          { kSamplerRecon, 0.85f }, { kSamplerAlias, 0.30f },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.30f },
          { kTapeHighEmph, 0.52f }, { kTapeMix, 0.70f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 60.0f }, { kToneLpfHz, 13000.0f }, { kToneHfSoften, 0.12f },
          { kMovEnabled, 1 }, { kMovWow, 0.22f }, { kMovFlutter, 0.14f }, { kMovDrift, 0.20f },
          { kMovNoise, 0.26f }, { kMovNoiseFlavor, 1 }, { kMovClockInstab, 0.18f }, { kMovWidth, 0.46f },
          { kMacroWarmth, 0.22f }, { kMacroSub, 0.12f } }
    });

    // 16. Amp Hum & Dust
    presets_.push_back({
        "Amp Hum & Dust", "Soul & Keys",
        "60 Hz vintage amp hum & dust | gentle resonant LPF warmth | slow tape sway",
        true, {},
        { { kRouting, 0 },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.28f }, { kTapeMix, 0.64f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 65.0f }, { kToneLpfHz, 12000.0f }, { kToneLpfRes, 0.18f },
          { kMovEnabled, 1 }, { kMovWow, 0.16f }, { kMovDrift, 0.14f }, { kMovNoise, 0.24f }, { kMovNoiseFlavor, 3 } }
    });

    // =========================================================================
    // BASS & 808 (All Bass Mono <140 Hz, tight gain-staged LF harmonics)
    // =========================================================================

    // 17. Warm 808 Growl
    presets_.push_back({
        "Warm 808 Growl", "Bass & 808",
        "2x HQ iron-core Transformer harmonics for small-speaker translation | Bass Mono",
        true, {},
        { { kRouting, 3 }, { kStereoMode, 1 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.50f }, { kSatCharacter, 0.68f },
          { kSatEven, 0.30f }, { kSatOdd, 0.54f }, { kSatMix, 0.72f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLpfHz, 4800.0f }, { kToneLpfRes, 0.20f }, { kToneLowDb, 1.8f },
          { kMacroWeight, 0.28f } }
    });

    // 18. S950 Dark Sub Bass
    presets_.push_back({
        "S950 Dark Bass", "Bass & 808",
        "11.5 kHz S950 Butterworth filter | Transformer LF weight | tight Bass Mono",
        true, {},
        { { kRouting, 1 }, { kStereoMode, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 11500.0f },
          { kSamplerRecon, 1.0f }, { kSamplerAlias, 0.10f }, { kSamplerQuantMode, 0 },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.46f }, { kSatCharacter, 0.68f },
          { kSatEven, 0.24f }, { kSatOdd, 0.46f }, { kSatMix, 0.74f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLpfHz, 4200.0f }, { kToneLowDb, 2.0f }, { kToneLowEmph, 0.45f },
          { kMacroWeight, 0.32f }, { kMacroTone, 0.38f } }
    });

    // 19. Filter Bass Isolation
    presets_.push_back({
        "Filter Bass Isolation", "Bass & 808",
        "Classic MPC/S950 resonant 340 Hz LPF bass flip | Bass Mono | Transformer weight",
        true, {},
        { { kRouting, 1 }, { kStereoMode, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 16000.0f },
          { kSamplerRecon, 0.85f }, { kSamplerAlias, 0.15f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLpfHz, 340.0f }, { kToneLpfRes, 0.58f },
          { kToneLowDb, 2.4f }, { kToneLowEmph, 0.40f },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.38f }, { kSatMix, 0.58f },
          { kMacroWeight, 0.30f } }
    });

    // 20. 808 Sub Auto-Lock
    presets_.push_back({
        "808 Sub Auto-Lock", "Bass & 808",
        "Mono Auto-Tune locks gliding 808s into C Minor Pentatonic | Bass Mono + Transformer",
        true, {},
        { { kRouting, 3 }, { kStereoMode, 1 }, { kHqMode, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 2 }, { kPitchKey, 0 }, { kPitchScale, 3 }, { kPitchRetune, 0.85f },
          { kSatEnabled, 1 }, { kSatModel, 1 }, { kSatDrive, 0.44f }, { kSatCharacter, 0.62f },
          { kSatOdd, 0.48f }, { kSatMix, 0.65f },
          { kMacroWeight, 0.28f } }
    });

    // =========================================================================
    // VOCALS & CHOPS (Presence, Auto-Tune, Chipmunk Soul, Chopped & Screwed)
    // =========================================================================

    // 21. Vocal Tube Presence
    presets_.push_back({
        "Vocal Tube Presence", "Vocals & Chops",
        "2x HQ silky Tube sheen | 95 Hz HPF cleanup | 3.2 kHz presence + smooth 2:1 glue",
        true, {},
        { { kRouting, 2 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.22f }, { kSatEven, 0.54f }, { kSatOdd, 0.12f }, { kSatMix, 0.42f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 95.0f }, { kToneMidDb, 1.5f }, { kToneMidHz, 3200.0f }, { kToneHighDb, 1.4f },
          { kDynEnabled, 1 }, { kDynComp, 0.34f }, { kDynRatio, 0 }, { kDynScHpf, 1 },
          { kDynAttackMs, 10.0f }, { kDynReleaseMs, 110.0f }, { kDynDensity, 0.26f }, { kDynMix, 0.78f } }
    });

    // 22. Vocal Auto-Tune Cm
    presets_.push_back({
        "Vocal Auto-Tune Cm", "Vocals & Chops",
        "Fast C Minor mono Auto-Tune snap | airy Tube presence | 2:1 vocal control",
        true, {},
        { { kRouting, 2 }, { kHqMode, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 2 }, { kPitchKey, 0 }, { kPitchScale, 2 }, { kPitchRetune, 0.92f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.22f }, { kSatEven, 0.50f }, { kSatMix, 0.40f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 95.0f }, { kToneHighDb, 1.6f },
          { kDynEnabled, 1 }, { kDynComp, 0.34f }, { kDynRatio, 0 }, { kDynScHpf, 1 },
          { kDynAttackMs, 8.0f }, { kDynReleaseMs, 95.0f }, { kDynMix, 0.80f } }
    });

    // 23. Chipmunk Soul +5
    presets_.push_back({
        "Chipmunk Soul +5", "Vocals & Chops",
        "Classic +5 st spectral vocal flip with lifted formant + MPC60 grit & Vintage Tape",
        true, {},
        { { kRouting, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 1 }, { kPitchSemitones, 5.0f }, { kPitchFormant, 4.5f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 1 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 34000.0f }, { kSamplerRecon, 0.74f },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.26f }, { kTapeMix, 0.58f },
          { kMacroWarmth, 0.18f } }
    });

    // 24. Chopped & Screwed -4
    presets_.push_back({
        "Chopped & Screwed", "Vocals & Chops",
        "Deep -4 st vintage grain flip | dark formant | slow 7.5 ips tape & crate dust",
        true, {},
        { { kRouting, 0 },
          { kPitchEnabled, 1 }, { kPitchMode, 0 }, { kPitchSemitones, -4.0f }, { kPitchFormant, -3.5f },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.36f },
          { kTapeLowEmph, 0.46f }, { kTapeMix, 0.76f },
          { kMovEnabled, 1 }, { kMovWow, 0.20f }, { kMovDrift, 0.18f }, { kMovNoise, 0.18f }, { kMovNoiseFlavor, 2 },
          { kMacroWeight, 0.24f } }
    });

    // =========================================================================
    // TAPE & MIX BUS (Mastering polish through saturated reel & cassette print)
    // =========================================================================

    // 25. Master HQ 30 ips
    presets_.push_back({
        "Master HQ 30 ips", "Tape & Mix Bus",
        "4x HQ oversampling | ultra-clean 30 ips Studio Tape | 2:1 bus glue | Bass Mono",
        true, {},
        { { kRouting, 5 }, { kHqMode, 2 }, { kStereoMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.14f },
          { kTapeBias, 0.64f }, { kTapeLowEmph, 0.18f }, { kTapeHighEmph, 0.58f }, { kTapeMix, 0.52f },
          { kSatEnabled, 1 }, { kSatModel, 3 }, { kSatDrive, 0.16f }, { kSatEven, 0.34f }, { kSatMix, 0.35f },
          { kDynEnabled, 1 }, { kDynComp, 0.18f }, { kDynRatio, 0 }, { kDynScHpf, 1 },
          { kDynAttackMs, 28.0f }, { kDynReleaseMs, 180.0f }, { kDynMix, 0.45f } }
    });

    // 26. Silk Console Bus
    presets_.push_back({
        "Silk Console Bus", "Tape & Mix Bus",
        "2x HQ analog console summing sheen | subtle low punch & airy top, zero mud",
        true, {},
        { { kRouting, 5 }, { kHqMode, 1 },
          { kSatEnabled, 1 }, { kSatModel, 3 }, { kSatDrive, 0.24f }, { kSatCharacter, 0.52f },
          { kSatEven, 0.46f }, { kSatOdd, 0.14f }, { kSatMix, 0.58f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneLowDb, 0.8f }, { kToneHighDb, 0.9f },
          { kMacroWarmth, 0.15f } }
    });

    // 27. Buttery Mix Glue
    presets_.push_back({
        "Buttery Mix Glue", "Tape & Mix Bus",
        "2x HQ 30 ips Studio Tape + Console sheen + slow-attack 2:1 bus cohesion",
        true, {},
        { { kRouting, 5 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.20f },
          { kTapeBias, 0.62f }, { kTapeLowEmph, 0.24f }, { kTapeHighEmph, 0.56f }, { kTapeComp, 0.18f }, { kTapeMix, 0.65f },
          { kSatEnabled, 1 }, { kSatModel, 3 }, { kSatDrive, 0.22f }, { kSatEven, 0.42f }, { kSatOdd, 0.14f }, { kSatMix, 0.48f },
          { kDynEnabled, 1 }, { kDynComp, 0.20f }, { kDynRatio, 0 }, { kDynScHpf, 1 },
          { kDynAttackMs, 24.0f }, { kDynReleaseMs, 190.0f }, { kDynDensity, 0.26f }, { kDynMix, 0.50f },
          { kMacroWarmth, 0.20f }, { kMacroTone, 0.53f } }
    });

    // 28. Hot Reel 7.5 ips
    presets_.push_back({
        "Hot Reel 7.5 ips", "Tape & Mix Bus",
        "2x HQ Saturated slow tape | deep head bump | authentic tape hiss & capstan wow",
        true, {},
        { { kRouting, 0 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 2 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.56f },
          { kTapeBias, 0.42f }, { kTapeLowEmph, 0.58f }, { kTapeHighEmph, 0.48f }, { kTapeComp, 0.46f }, { kTapeMix, 0.88f },
          { kMovEnabled, 1 }, { kMovWow, 0.20f }, { kMovFlutter, 0.14f }, { kMovDrift, 0.16f },
          { kMovNoise, 0.10f }, { kMovNoiseFlavor, 0 }, { kMovWidth, 0.50f },
          { kMacroWarmth, 0.26f }, { kMacroTone, 0.48f } }
    });

    // 29. Cassette 4-Track
    presets_.push_back({
        "Cassette 4-Track", "Tape & Mix Bus",
        "2x HQ Saturated 7.5 ips cassette print | tape hiss + flutter | punchy mid focus",
        true, {},
        { { kRouting, 0 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 2 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.62f },
          { kTapeBias, 0.36f }, { kTapeComp, 0.52f }, { kTapeHighEmph, 0.44f }, { kTapeMix, 0.90f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 85.0f }, { kToneMidDb, 1.8f },
          { kToneMidHz, 1100.0f }, { kToneLpfHz, 11500.0f },
          { kMovEnabled, 1 }, { kMovWow, 0.24f }, { kMovFlutter, 0.22f }, { kMovNoise, 0.20f }, { kMovNoiseFlavor, 0 } }
    });

    // =========================================================================
    // PITCH & FLIP (Clean sample re-keying & vinyl crate tuning utilities)
    // =========================================================================

    // 30. Clean Key Flip -3
    presets_.push_back({
        "Clean Key Flip -3", "Pitch & Flip",
        "2x HQ formant-preserving -3 st spectral transpose for full jazz & soul loops",
        true, {},
        { { kRouting, 5 }, { kHqMode, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 1 }, { kPitchSemitones, -3.0f }, { kPitchFormant, 0.0f },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.16f }, { kTapeMix, 0.45f } }
    });

    // 31. Vinyl Fine Tune -18c
    presets_.push_back({
        "Vinyl Fine Tune", "Pitch & Flip",
        "Subtle -18 cent turntable pitch offset + light vinyl crackle for off-pitch crates",
        true, {},
        { { kRouting, 5 },
          { kPitchEnabled, 1 }, { kPitchMode, 1 }, { kPitchSemitones, 0.0f }, { kPitchCents, -18.0f },
          { kMovEnabled, 1 }, { kMovNoise, 0.14f }, { kMovNoiseFlavor, 1 } }
    });

    // 32. Vintage Octave Flip
    presets_.push_back({
        "Vintage Octave -12", "Pitch & Flip",
        "Dark -12 st vintage grain sub-flip | warm S950 roll-off | heavy boom-bap texture",
        true, {},
        { { kRouting, 1 }, { kStereoMode, 1 },
          { kPitchEnabled, 1 }, { kPitchMode, 0 }, { kPitchSemitones, -12.0f }, { kPitchFormant, -2.0f },
          { kSamplerEnabled, 1 }, { kSamplerModel, 2 }, { kSamplerBitDepth, 12.0f }, { kSamplerRateHz, 18000.0f }, { kSamplerRecon, 0.80f },
          { kMacroWeight, 0.22f } }
    });

    // =========================================================================
    // CREATIVE FX (Tempo-synced Ghost, Ring, Warp, Sub & Destroy textures)
    // =========================================================================

    // 33. Tempo Ghost 1/8
    presets_.push_back({
        "Tempo Ghost 1/8", "Creative FX",
        "DAW-synced 1/8 reverse Ghost swells | airy Vintage Tape | silky Tube glow",
        true, {},
        { { kRouting, 0 }, { kFxSync, 2 },
          { kTapeEnabled, 1 }, { kTapePersonality, 1 }, { kTapeSpeed, 1 }, { kTapeDrive, 0.24f }, { kTapeMix, 0.55f },
          { kSatEnabled, 1 }, { kSatModel, 0 }, { kSatDrive, 0.18f }, { kSatEven, 0.48f }, { kSatMix, 0.40f },
          { kMacroGhost, 0.46f }, { kMacroWarmth, 0.18f } }
    });

    // 34. Dotted Ghost 1/8d
    presets_.push_back({
        "Dotted Ghost 1/8d", "Creative FX",
        "Hypnotic dotted-eighth reverse pocket + 2x HQ gentle Warp sway for wide keys",
        true, {},
        { { kRouting, 5 }, { kFxSync, 3 }, { kHqMode, 1 },
          { kTapeEnabled, 1 }, { kTapePersonality, 0 }, { kTapeSpeed, 2 }, { kTapeDrive, 0.18f }, { kTapeMix, 0.50f },
          { kMovEnabled, 1 }, { kMovWow, 0.16f }, { kMovDrift, 0.14f }, { kMovWidth, 0.64f },
          { kMacroGhost, 0.52f }, { kMacroWarp, 0.22f } }
    });

    // 35. Liquid Warp & Sub
    presets_.push_back({
        "Liquid Warp & Sub", "Creative FX",
        "2x HQ anti-aliased Warp wavefolder + -1 octave Sub + 1/16 tempo sync",
        true, {},
        { { kRouting, 4 }, { kHqMode, 1 }, { kFxSync, 1 },
          { kMacroWarp, 0.56f }, { kMacroSub, 0.42f }, { kMacroCrunch, 0.20f }, { kMacroWarmth, 0.18f } }
    });

    // 36. Hollow Bell Ring
    presets_.push_back({
        "Hollow Bell Ring", "Creative FX",
        "2x HQ warm sine Ring-mod + 1/8 Ghost swells + gritty SP-1200 texture",
        true, {},
        { { kRouting, 4 }, { kHqMode, 1 }, { kFxSync, 2 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 10.5f }, { kSamplerRateHz, 20000.0f }, { kSamplerRecon, 0.42f },
          { kMacroRing, 0.46f }, { kMacroGhost, 0.35f }, { kMacroWarmth, 0.20f } }
    });

    // 37. Haunted Tape Flip
    presets_.push_back({
        "Haunted Tape Flip", "Creative FX",
        "2x HQ Destroy flagship — 9-bit SP crunch | Ghost + Warp | hot tape & Transistor grit",
        true, {},
        { { kRouting, 4 }, { kHqMode, 1 },
          { kSamplerEnabled, 1 }, { kSamplerModel, 0 }, { kSamplerBitDepth, 9.0f }, { kSamplerRateHz, 14500.0f },
          { kSamplerRecon, 0.22f }, { kSamplerAlias, 0.86f }, { kSamplerQuantMode, 3 }, { kSp1200OutMode, 2 },
          { kTapeEnabled, 1 }, { kTapePersonality, 2 }, { kTapeSpeed, 0 }, { kTapeDrive, 0.68f }, { kTapeBias, 0.28f }, { kTapeMix, 0.86f },
          { kSatEnabled, 1 }, { kSatModel, 2 }, { kSatDrive, 0.58f }, { kSatOdd, 0.72f }, { kSatMix, 0.68f },
          { kToneEnabled, 1 }, { kTonePlacement, 1 }, { kToneHpfHz, 145.0f }, { kToneLpfHz, 7600.0f },
          { kMovEnabled, 1 }, { kMovWow, 0.30f }, { kMovFlutter, 0.24f }, { kMovNoise, 0.20f },
          { kMovNoiseFlavor, 2 }, { kMovClockInstab, 0.40f }, { kMovWidth, 0.46f },
          { kMacroTexture, 0.86f }, { kMacroCrunch, 0.40f }, { kMacroGhost, 0.45f }, { kMacroWarp, 0.18f } }
    });
}

juce::StringArray PresetManager::getCategories() const
{
    return {
        "All", "Drums & Breaks", "Samplers", "Soul & Keys", "Bass & 808",
        "Vocals & Chops", "Tape & Mix Bus", "Pitch & Flip", "Creative FX", "Clean", "User"
    };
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
