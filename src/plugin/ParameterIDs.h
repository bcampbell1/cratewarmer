#pragma once

namespace cratewarmer::params
{
// Global
inline constexpr const char* kInputGainDb = "input_gain_db";
inline constexpr const char* kOutputGainDb = "output_gain_db";
inline constexpr const char* kMix = "mix";
inline constexpr const char* kBypass = "bypass";
inline constexpr const char* kRouting = "routing";
inline constexpr const char* kAutoGain = "auto_gain";
inline constexpr const char* kSoftClip = "soft_clip";
inline constexpr const char* kStereoMode = "stereo_mode";
inline constexpr const char* kHqMode = "hq_mode";
inline constexpr const char* kFxSync = "fx_sync";
inline constexpr const char* kFxFreeMs = "fx_free_ms";

// Global Post-Chain Controls (independent of module power switches!)
inline constexpr const char* kMacroTexture = "macro_texture";
inline constexpr const char* kMacroWarmth = "macro_warmth";
inline constexpr const char* kMacroCrunch = "macro_crunch";
inline constexpr const char* kMacroGhost = "macro_ghost";
inline constexpr const char* kMacroRing = "macro_ring";
inline constexpr const char* kMacroWarp = "macro_warp";
inline constexpr const char* kMacroSub = "macro_sub";
inline constexpr const char* kMacroWeight = "macro_weight";
inline constexpr const char* kMacroTone = "macro_tone";

// Module 01 — Tape
inline constexpr const char* kTapeEnabled = "tape_enabled";
inline constexpr const char* kTapePersonality = "tape_personality";
inline constexpr const char* kTapeSpeed = "tape_speed";
inline constexpr const char* kTapeDrive = "tape_drive";
inline constexpr const char* kTapeBias = "tape_bias";
inline constexpr const char* kTapeHarmonics = "tape_harmonics";
inline constexpr const char* kTapeLowEmph = "tape_low_emph";
inline constexpr const char* kTapeHighEmph = "tape_high_emph";
inline constexpr const char* kTapeComp = "tape_comp";
inline constexpr const char* kTapeMix = "tape_mix";

// Module 02 — Sampler
inline constexpr const char* kSamplerEnabled = "sampler_enabled";
inline constexpr const char* kSamplerModel = "sampler_model";
inline constexpr const char* kSamplerBitDepth = "sampler_bit_depth";
inline constexpr const char* kSamplerRateHz = "sampler_rate_hz";
inline constexpr const char* kSamplerRecon = "sampler_recon";
inline constexpr const char* kSamplerAlias = "sampler_alias";
inline constexpr const char* kSamplerResample = "sampler_resample";
inline constexpr const char* kSamplerQuantMode = "sampler_quant_mode";
inline constexpr const char* kSp1200OutMode = "sp1200_out_mode";

// Module 03 — Saturation
inline constexpr const char* kSatEnabled = "sat_enabled";
inline constexpr const char* kSatModel = "sat_model";
inline constexpr const char* kSatDrive = "sat_drive";
inline constexpr const char* kSatCharacter = "sat_character";
inline constexpr const char* kSatEven = "sat_even";
inline constexpr const char* kSatOdd = "sat_odd";
inline constexpr const char* kSatMix = "sat_mix";

// Module 04 — Tone
inline constexpr const char* kToneEnabled = "tone_enabled";
inline constexpr const char* kTonePlacement = "tone_placement";
inline constexpr const char* kToneLowDb = "tone_low_db";
inline constexpr const char* kToneMidDb = "tone_mid_db";
inline constexpr const char* kToneMidHz = "tone_mid_hz";
inline constexpr const char* kToneHighDb = "tone_high_db";
inline constexpr const char* kToneHpfHz = "tone_hpf_hz";
inline constexpr const char* kToneLpfHz = "tone_lpf_hz";
inline constexpr const char* kToneLpfRes = "tone_lpf_res";
inline constexpr const char* kToneLowEmph = "tone_low_emph";
inline constexpr const char* kToneHfSoften = "tone_hf_soften";

// Module 05 — Dynamics
inline constexpr const char* kDynEnabled = "dyn_enabled";
inline constexpr const char* kDynComp = "dyn_comp";
inline constexpr const char* kDynRatio = "dyn_ratio";
inline constexpr const char* kDynScHpf = "dyn_sc_hpf";
inline constexpr const char* kDynExtSc = "dyn_ext_sc";
inline constexpr const char* kDynAttackMs = "dyn_attack_ms";
inline constexpr const char* kDynReleaseMs = "dyn_release_ms";
inline constexpr const char* kDynDensity = "dyn_density";
inline constexpr const char* kDynMix = "dyn_mix";

// Module 06 — Movement
inline constexpr const char* kMovEnabled = "mov_enabled";
inline constexpr const char* kMovWow = "mov_wow";
inline constexpr const char* kMovFlutter = "mov_flutter";
inline constexpr const char* kMovDrift = "mov_drift";
inline constexpr const char* kMovNoise = "mov_noise";
inline constexpr const char* kMovNoiseFlavor = "mov_noise_flavor";
inline constexpr const char* kMovClockInstab = "mov_clock_instab";
inline constexpr const char* kMovWidth = "mov_width";
inline constexpr const char* kMovSeed = "mov_seed";

// Pre-Chain Pitch & Tune Section
inline constexpr const char* kPitchEnabled = "pitch_enabled";
inline constexpr const char* kPitchMode = "pitch_mode";
inline constexpr const char* kPitchSemitones = "pitch_semitones";
inline constexpr const char* kPitchCents = "pitch_cents";
inline constexpr const char* kPitchFormant = "pitch_formant";
inline constexpr const char* kPitchKey = "pitch_key";
inline constexpr const char* kPitchScale = "pitch_scale";
inline constexpr const char* kPitchRetune = "pitch_retune";
} // namespace cratewarmer::params
