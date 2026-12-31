#pragma once

namespace chonkbox::params
{
// Global
inline constexpr const char* kInputGainDb = "input_gain_db";
inline constexpr const char* kOutputGainDb = "output_gain_db";
inline constexpr const char* kMix = "mix";
inline constexpr const char* kBypass = "bypass";

// Module 02 — Sampler
inline constexpr const char* kSamplerEnabled = "sampler_enabled";
inline constexpr const char* kSamplerModel = "sampler_model";
inline constexpr const char* kSamplerBitDepth = "sampler_bit_depth";
inline constexpr const char* kSamplerRateHz = "sampler_rate_hz";
inline constexpr const char* kSamplerRecon = "sampler_recon";
inline constexpr const char* kSamplerAlias = "sampler_alias";
inline constexpr const char* kSamplerQuantMode = "sampler_quant_mode";
inline constexpr const char* kSp1200OutMode = "sp1200_out_mode";
} // namespace chonkbox::params
