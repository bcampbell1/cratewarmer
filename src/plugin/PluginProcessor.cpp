#include "plugin/PluginProcessor.h"
#include "dsp/core/Safety.h"
#include "plugin/ParameterIDs.h"
#include "ui/PluginEditor.h"

#include <cmath>
#include <memory>

namespace cratewarmer
{
namespace
{
constexpr int kMaxSupportedChannels = 2;
constexpr int kStateSchemaVersion = 10;
constexpr const char* kCustomOrderProp = "customRoutingOrder";

juce::String encodeOrder(const std::array<int, 6>& order)
{
    juce::String s;
    for (size_t i = 0; i < 6; ++i)
    {
        if (i > 0) s += ",";
        s += juce::String(order[i]);
    }
    return s;
}

bool decodeOrder(const juce::String& text, std::array<int, 6>& outOrder)
{
    juce::StringArray tokens;
    tokens.addTokens(text, ",", "");
    if (tokens.size() != 6)
        return false;
    std::array<int, 6> parsed{};
    for (int i = 0; i < 6; ++i)
        parsed[static_cast<size_t>(i)] = tokens[i].trim().getIntValue();
    if (!dsp::isValidModuleOrder(parsed))
        return false;
    outOrder = parsed;
    return true;
}
} // namespace

CratewarmerAudioProcessor::CratewarmerAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts_(*this, &undoManager_, "CRATEWARMER_STATE", createParameterLayout()),
      presetManager_(apvts_)
{
    inputGainParam_ = apvts_.getRawParameterValue(params::kInputGainDb);
    outputGainParam_ = apvts_.getRawParameterValue(params::kOutputGainDb);
    mixParam_ = apvts_.getRawParameterValue(params::kMix);
    bypassParam_ = apvts_.getRawParameterValue(params::kBypass);
    routingParam_ = apvts_.getRawParameterValue(params::kRouting);
    autoGainParam_ = apvts_.getRawParameterValue(params::kAutoGain);
    softClipParam_ = apvts_.getRawParameterValue(params::kSoftClip);
    stereoModeParam_ = apvts_.getRawParameterValue(params::kStereoMode);
    hqModeParam_ = apvts_.getRawParameterValue(params::kHqMode);
    fxSyncParam_ = apvts_.getRawParameterValue(params::kFxSync);
    fxFreeMsParam_ = apvts_.getRawParameterValue(params::kFxFreeMs);

    macroTextureParam_ = apvts_.getRawParameterValue(params::kMacroTexture);
    macroWarmthParam_ = apvts_.getRawParameterValue(params::kMacroWarmth);
    macroCrunchParam_ = apvts_.getRawParameterValue(params::kMacroCrunch);
    macroGhostParam_ = apvts_.getRawParameterValue(params::kMacroGhost);
    macroRingParam_ = apvts_.getRawParameterValue(params::kMacroRing);
    macroWarpParam_ = apvts_.getRawParameterValue(params::kMacroWarp);
    macroSubParam_ = apvts_.getRawParameterValue(params::kMacroSub);
    macroWeightParam_ = apvts_.getRawParameterValue(params::kMacroWeight);
    macroToneParam_ = apvts_.getRawParameterValue(params::kMacroTone);

    tapeEnabledParam_ = apvts_.getRawParameterValue(params::kTapeEnabled);
    tapePersonalityParam_ = apvts_.getRawParameterValue(params::kTapePersonality);
    tapeSpeedParam_ = apvts_.getRawParameterValue(params::kTapeSpeed);
    tapeDriveParam_ = apvts_.getRawParameterValue(params::kTapeDrive);
    tapeBiasParam_ = apvts_.getRawParameterValue(params::kTapeBias);
    tapeHarmonicsParam_ = apvts_.getRawParameterValue(params::kTapeHarmonics);
    tapeLowEmphParam_ = apvts_.getRawParameterValue(params::kTapeLowEmph);
    tapeHighEmphParam_ = apvts_.getRawParameterValue(params::kTapeHighEmph);
    tapeCompParam_ = apvts_.getRawParameterValue(params::kTapeComp);
    tapeMixParam_ = apvts_.getRawParameterValue(params::kTapeMix);

    samplerEnabledParam_ = apvts_.getRawParameterValue(params::kSamplerEnabled);
    samplerModelParam_ = apvts_.getRawParameterValue(params::kSamplerModel);
    samplerBitDepthParam_ = apvts_.getRawParameterValue(params::kSamplerBitDepth);
    samplerRateHzParam_ = apvts_.getRawParameterValue(params::kSamplerRateHz);
    samplerReconParam_ = apvts_.getRawParameterValue(params::kSamplerRecon);
    samplerAliasParam_ = apvts_.getRawParameterValue(params::kSamplerAlias);
    samplerResampleParam_ = apvts_.getRawParameterValue(params::kSamplerResample);
    samplerQuantModeParam_ = apvts_.getRawParameterValue(params::kSamplerQuantMode);
    sp1200OutModeParam_ = apvts_.getRawParameterValue(params::kSp1200OutMode);

    satEnabledParam_ = apvts_.getRawParameterValue(params::kSatEnabled);
    satModelParam_ = apvts_.getRawParameterValue(params::kSatModel);
    satDriveParam_ = apvts_.getRawParameterValue(params::kSatDrive);
    satCharacterParam_ = apvts_.getRawParameterValue(params::kSatCharacter);
    satEvenParam_ = apvts_.getRawParameterValue(params::kSatEven);
    satOddParam_ = apvts_.getRawParameterValue(params::kSatOdd);
    satMixParam_ = apvts_.getRawParameterValue(params::kSatMix);

    toneEnabledParam_ = apvts_.getRawParameterValue(params::kToneEnabled);
    tonePlacementParam_ = apvts_.getRawParameterValue(params::kTonePlacement);
    toneLowDbParam_ = apvts_.getRawParameterValue(params::kToneLowDb);
    toneMidDbParam_ = apvts_.getRawParameterValue(params::kToneMidDb);
    toneMidHzParam_ = apvts_.getRawParameterValue(params::kToneMidHz);
    toneHighDbParam_ = apvts_.getRawParameterValue(params::kToneHighDb);
    toneHpfHzParam_ = apvts_.getRawParameterValue(params::kToneHpfHz);
    toneLpfHzParam_ = apvts_.getRawParameterValue(params::kToneLpfHz);
    toneLpfResParam_ = apvts_.getRawParameterValue(params::kToneLpfRes);
    toneLowEmphParam_ = apvts_.getRawParameterValue(params::kToneLowEmph);
    toneHfSoftenParam_ = apvts_.getRawParameterValue(params::kToneHfSoften);

    dynEnabledParam_ = apvts_.getRawParameterValue(params::kDynEnabled);
    dynCompParam_ = apvts_.getRawParameterValue(params::kDynComp);
    dynRatioParam_ = apvts_.getRawParameterValue(params::kDynRatio);
    dynScHpfParam_ = apvts_.getRawParameterValue(params::kDynScHpf);
    dynExtScParam_ = apvts_.getRawParameterValue(params::kDynExtSc);
    dynAttackMsParam_ = apvts_.getRawParameterValue(params::kDynAttackMs);
    dynReleaseMsParam_ = apvts_.getRawParameterValue(params::kDynReleaseMs);
    dynDensityParam_ = apvts_.getRawParameterValue(params::kDynDensity);
    dynMixParam_ = apvts_.getRawParameterValue(params::kDynMix);

    movEnabledParam_ = apvts_.getRawParameterValue(params::kMovEnabled);
    movWowParam_ = apvts_.getRawParameterValue(params::kMovWow);
    movFlutterParam_ = apvts_.getRawParameterValue(params::kMovFlutter);
    movDriftParam_ = apvts_.getRawParameterValue(params::kMovDrift);
    movNoiseParam_ = apvts_.getRawParameterValue(params::kMovNoise);
    movNoiseFlavorParam_ = apvts_.getRawParameterValue(params::kMovNoiseFlavor);
    movClockInstabParam_ = apvts_.getRawParameterValue(params::kMovClockInstab);
    movWidthParam_ = apvts_.getRawParameterValue(params::kMovWidth);
    movSeedParam_ = apvts_.getRawParameterValue(params::kMovSeed);

    pitchEnabledParam_ = apvts_.getRawParameterValue(params::kPitchEnabled);
    pitchModeParam_ = apvts_.getRawParameterValue(params::kPitchMode);
    pitchSemitonesParam_ = apvts_.getRawParameterValue(params::kPitchSemitones);
    pitchCentsParam_ = apvts_.getRawParameterValue(params::kPitchCents);
    pitchFormantParam_ = apvts_.getRawParameterValue(params::kPitchFormant);
    pitchKeyParam_ = apvts_.getRawParameterValue(params::kPitchKey);
    pitchScaleParam_ = apvts_.getRawParameterValue(params::kPitchScale);
    pitchRetuneParam_ = apvts_.getRawParameterValue(params::kPitchRetune);

    slotAState_ = apvts_.copyState();
    slotBState_ = apvts_.copyState();
}

juce::AudioProcessorValueTreeState::ParameterLayout CratewarmerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    auto dbFormat = [](float value, int) {
        if (value <= dsp::kMinGainDb + 0.01f)
            return juce::String("-inf db");
        return juce::String(value, 1) + " db";
    };
    auto eqDbFormat = [](float value, int) { return juce::String(value, 1) + " db"; };
    auto percentFormat = [](float value, int) { return juce::String(static_cast<int>(std::lround(value * 100.0f))) + " %"; };
    auto bitFormat = [](float value, int) { return juce::String(value, 1) + " bit"; };
    auto khzFormat = [](float value, int) { return juce::String(value / 1000.0f, 2) + " khz"; };
    auto hzFormat = [](float value, int) {
        return value >= 1000.0f ? (juce::String(value / 1000.0f, 1) + " khz")
                                : (juce::String(static_cast<int>(std::lround(value))) + " hz");
    };
    auto msFormat = [](float value, int) { return juce::String(value, 1) + " ms"; };
    auto ringFormat = [](float value, int) {
        if (value <= 0.001f)
            return juce::String("off");
        const double hz = 8.0 * std::pow(110.0, static_cast<double>(value));
        const int midi = static_cast<int>(std::lround(69.0 + 12.0 * std::log2(hz / 440.0)));
        static constexpr const char* kNotes[12] = { "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" };
        const int noteIdx = ((midi % 12) + 12) % 12;
        const int octave = (midi / 12) - 1;
        const juce::String hzTxt = hz >= 100.0 ? juce::String(static_cast<int>(std::lround(hz))) : juce::String(hz, 1);
        if (midi >= 12 && midi <= 108)
            return hzTxt + " hz (" + kNotes[noteIdx] + juce::String(octave) + ")";
        return hzTxt + " hz";
    };

    auto pctParam = [&](const char* id, const char* name, float def) {
        return std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ id, 1 }, name,
            juce::NormalisableRange<float>{ 0.0f, 1.0f, 0.001f }, def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction(percentFormat));
    };
    auto driveDbFormat = [](float value, int) {
        const float db = -6.0f + value * 30.0f;
        return (db >= 0.05f ? "+" : "") + juce::String(db, 1) + " db";
    };
    auto driveParam = [&](const char* id, const char* name, float def) {
        return std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ id, 1 }, name,
            juce::NormalisableRange<float>{ 0.0f, 1.0f, 0.001f }, def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction(driveDbFormat));
    };

    // Global
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kInputGainDb, 1 }, "Input Gain",
        juce::NormalisableRange<float>{ dsp::kMinGainDb, dsp::kMaxGainDb, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbFormat)));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kOutputGainDb, 1 }, "Output Gain",
        juce::NormalisableRange<float>{ dsp::kMinGainDb, dsp::kMaxGainDb, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbFormat)));
    layout.push_back(pctParam(params::kMix, "Mix", 1.0f));
    layout.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ params::kBypass, 1 }, "Bypass", false));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kRouting, 1 }, "Routing",
        juce::StringArray{
            "Classic Console",
            "Sampler First",
            "Warm Bus Glue",
            "Analog Punch",
            "Lo-Fi Tape Print",
            "Clean Color",
            "Custom"
        },
        0));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kAutoGain, 1 }, "Auto Gain",
        juce::StringArray{ "Off", "Punch", "Unity" }, 1));
    layout.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ params::kSoftClip, 1 }, "Soft Clip", true));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kStereoMode, 1 }, "Stereo Mode",
        juce::StringArray{ "Stereo", "Bass Mono", "Mono" }, 0));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kHqMode, 1 }, "HQ Oversampling",
        juce::StringArray{ "1x", "2x", "4x" }, 0));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kFxSync, 1 }, "FX Tempo Sync",
        juce::StringArray{ "Free", "1/16", "1/8", "1/8d", "1/4", "1/2" }, 0));
    juce::NormalisableRange<float> fxMsRange{ 40.0f, 1000.0f, 1.0f };
    fxMsRange.setSkewForCentre(220.0f);
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kFxFreeMs, 1 }, "FX Free Time", fxMsRange, 220.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
            return juce::String(static_cast<int>(std::lround(v))) + " ms";
        })));

    // Global Post-Chain Controls (independent of module power switches; clean/neutral by default!)
    layout.push_back(pctParam(params::kMacroTexture, "Texture", 0.50f));
    layout.push_back(pctParam(params::kMacroWarmth, "Warmth", 0.0f));
    layout.push_back(pctParam(params::kMacroCrunch, "Crunch", 0.0f));
    layout.push_back(pctParam(params::kMacroGhost, "Ghost", 0.0f));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kMacroRing, 1 }, "Ring",
        juce::NormalisableRange<float>{ 0.0f, 1.0f, 0.001f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(ringFormat)));
    layout.push_back(pctParam(params::kMacroWarp, "Warp", 0.0f));
    layout.push_back(pctParam(params::kMacroSub, "Sub", 0.0f));
    layout.push_back(pctParam(params::kMacroWeight, "Weight", 0.0f));
    layout.push_back(pctParam(params::kMacroTone, "Tone Macro", 0.50f));

    // Module 01 — Tape (OFF on initial load so plugin starts clean)
    layout.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ params::kTapeEnabled, 1 }, "Tape On", false));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kTapePersonality, 1 }, "Tape Personality",
        juce::StringArray{ "Studio Tape", "Vintage Tape", "Saturated Tape" }, 1));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kTapeSpeed, 1 }, "Tape Speed",
        juce::StringArray{ "7.5 ips", "15 ips", "30 ips" }, 1));
    layout.push_back(driveParam(params::kTapeDrive, "Tape Drive", 0.25f));
    layout.push_back(pctParam(params::kTapeBias, "Tape Bias", 0.50f));
    layout.push_back(pctParam(params::kTapeHarmonics, "Tape Harmonics", 0.30f));
    layout.push_back(pctParam(params::kTapeLowEmph, "Tape Low Emph", 0.30f));
    layout.push_back(pctParam(params::kTapeHighEmph, "Tape High Emph", 0.50f));
    layout.push_back(pctParam(params::kTapeComp, "Tape Comp", 0.20f));
    layout.push_back(pctParam(params::kTapeMix, "Tape Mix", 0.80f));

    // Module 02 — Sampler (OFF on initial load)
    layout.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ params::kSamplerEnabled, 1 }, "Sampler On", false));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kSamplerModel, 1 }, "Sampler Model",
        juce::StringArray{ "SP-1200", "MPC60", "S950" }, 0));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kSamplerBitDepth, 1 }, "Bit Depth",
        juce::NormalisableRange<float>{ 4.0f, 24.0f, 0.1f }, 12.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(bitFormat)));
    juce::NormalisableRange<float> rateRange{ 7500.0f, 48000.0f, 10.0f };
    rateRange.setSkewForCentre(26040.0f);
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kSamplerRateHz, 1 }, "Sample Rate", rateRange, 26040.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(khzFormat)));
    layout.push_back(pctParam(params::kSamplerRecon, "Recon Filter", 0.50f));
    layout.push_back(pctParam(params::kSamplerAlias, "Aliasing", 0.50f));
    layout.push_back(pctParam(params::kSamplerResample, "Resample", 0.0f));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kSamplerQuantMode, 1 }, "Quantization",
        juce::StringArray{ "Classic", "Mid-Rise", "Dithered", "Hard Clip" }, 0));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kSp1200OutMode, 1 }, "SP-1200 Output",
        juce::StringArray{ "Out 1-2 (SSM2044)", "Out 3-6 (Static)", "Out 7-8 (Raw)" }, 0));

    // Module 03 — Saturation (OFF on initial load)
    layout.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ params::kSatEnabled, 1 }, "Saturation On", false));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kSatModel, 1 }, "Saturation Model",
        juce::StringArray{ "Tube", "Transformer", "Transistor", "Console" }, 0));
    layout.push_back(driveParam(params::kSatDrive, "Sat Drive", 0.20f));
    layout.push_back(pctParam(params::kSatCharacter, "Sat Character", 0.45f));
    layout.push_back(pctParam(params::kSatEven, "Sat Even", 0.30f));
    layout.push_back(pctParam(params::kSatOdd, "Sat Odd", 0.25f));
    layout.push_back(pctParam(params::kSatMix, "Sat Mix", 0.55f));

    // Module 04 — Tone (OFF on initial load)
    layout.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ params::kToneEnabled, 1 }, "Tone On", false));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kTonePlacement, 1 }, "Tone Placement",
        juce::StringArray{ "Pre", "Post", "Split" }, 2));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kToneLowDb, 1 }, "Tone Low",
        juce::NormalisableRange<float>{ -12.0f, 12.0f, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(eqDbFormat)));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kToneMidDb, 1 }, "Tone Mid",
        juce::NormalisableRange<float>{ -12.0f, 12.0f, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(eqDbFormat)));
    juce::NormalisableRange<float> midHzRange{ 200.0f, 4500.0f, 1.0f };
    midHzRange.setSkewForCentre(950.0f);
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kToneMidHz, 1 }, "Tone Mid Freq", midHzRange, 950.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzFormat)));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kToneHighDb, 1 }, "Tone High",
        juce::NormalisableRange<float>{ -12.0f, 12.0f, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(eqDbFormat)));
    juce::NormalisableRange<float> hpfRange{ 20.0f, 2000.0f, 1.0f };
    hpfRange.setSkewForCentre(160.0f);
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kToneHpfHz, 1 }, "Tone HPF", hpfRange, 20.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzFormat)));
    juce::NormalisableRange<float> lpfRange{ 200.0f, 20000.0f, 10.0f };
    lpfRange.setSkewForCentre(3800.0f);
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kToneLpfHz, 1 }, "Tone LPF", lpfRange, 20000.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzFormat)));
    layout.push_back(pctParam(params::kToneLpfRes, "Tone LPF Res", 0.0f));
    layout.push_back(pctParam(params::kToneLowEmph, "Tone Low Emph", 0.0f));
    layout.push_back(pctParam(params::kToneHfSoften, "Tone HF Soften", 0.0f));

    // Module 05 — Dynamics (OFF on initial load)
    layout.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ params::kDynEnabled, 1 }, "Dynamics On", false));
    layout.push_back(pctParam(params::kDynComp, "Comp", 0.20f));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kDynRatio, 1 }, "Ratio",
        juce::StringArray{ "2:1", "4:1", "8:1", "Smash" }, 1));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kDynScHpf, 1 }, "Sidechain HPF",
        juce::StringArray{ "Off", "90 Hz", "180 Hz" }, 1));
    layout.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ params::kDynExtSc, 1 }, "External Sidechain", false));
    juce::NormalisableRange<float> attRange{ 0.5f, 100.0f, 0.1f };
    attRange.setSkewForCentre(15.0f);
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kDynAttackMs, 1 }, "Attack", attRange, 12.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msFormat)));
    juce::NormalisableRange<float> relRange{ 20.0f, 800.0f, 1.0f };
    relRange.setSkewForCentre(160.0f);
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kDynReleaseMs, 1 }, "Release", relRange, 120.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msFormat)));
    layout.push_back(pctParam(params::kDynDensity, "Density", 0.25f));
    layout.push_back(pctParam(params::kDynMix, "Dynamics Mix", 0.75f));

    // Module 06 — Movement (OFF on initial load)
    layout.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ params::kMovEnabled, 1 }, "Movement On", false));
    layout.push_back(pctParam(params::kMovWow, "Wow", 0.0f));
    layout.push_back(pctParam(params::kMovFlutter, "Flutter", 0.0f));
    layout.push_back(pctParam(params::kMovDrift, "Drift", 0.0f));
    layout.push_back(pctParam(params::kMovNoise, "Noise", 0.0f));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kMovNoiseFlavor, 1 }, "Noise Flavor",
        juce::StringArray{ "Tape Hiss", "Vinyl Crackle", "Crate Dust", "Amp Hum" }, 0));
    layout.push_back(pctParam(params::kMovClockInstab, "Clock Instability", 0.0f));
    layout.push_back(pctParam(params::kMovWidth, "Stereo Width", 0.50f));
    layout.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ params::kMovSeed, 1 }, "Movement Seed", 1, 9999, 1987));

    // Pre-Chain Vintage Pitch & Tune Section (OFF on initial load -> 0% CPU & 0 latency)
    auto semiFormat = [](float v, int) {
        const int s = static_cast<int>(std::lround(v));
        return (s > 0 ? "+" : "") + juce::String(s) + " st";
    };
    auto centsFormat = [](float v, int) {
        const int c = static_cast<int>(std::lround(v));
        return (c > 0 ? "+" : "") + juce::String(c) + " c";
    };
    layout.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ params::kPitchEnabled, 1 }, "Pitch On", false));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kPitchMode, 1 }, "Pitch Mode",
        juce::StringArray{ "Grain", "Clean", "Tune" }, 0));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kPitchSemitones, 1 }, "Semitones",
        juce::NormalisableRange<float>{ -12.0f, 12.0f, 1.0f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(semiFormat)));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kPitchCents, 1 }, "Fine Cents",
        juce::NormalisableRange<float>{ -50.0f, 50.0f, 1.0f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(centsFormat)));
    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ params::kPitchFormant, 1 }, "Formant",
        juce::NormalisableRange<float>{ -12.0f, 12.0f, 0.5f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
            return (v > 0.05f ? "+" : "") + juce::String(v, 1) + " st";
        })));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kPitchKey, 1 }, "Tune Key",
        juce::StringArray{ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ params::kPitchScale, 1 }, "Tune Scale",
        juce::StringArray{ "Chrom", "Major", "Minor", "Pent Min" }, 2));
    layout.push_back(pctParam(params::kPitchRetune, "Retune Speed", 0.75f));

    return { layout.begin(), layout.end() };
}

float CratewarmerAudioProcessor::loadParam(const std::atomic<float>* p, float fallback) const noexcept
{
    return p != nullptr ? p->load(std::memory_order_relaxed) : fallback;
}

void CratewarmerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const int numChannels = juce::jlimit(1, kMaxSupportedChannels, getTotalNumOutputChannels());
    syncEngineParams();
    engine_.prepare(sampleRate, samplesPerBlock, numChannels);
    desiredLatencySamples_.store(engine_.getLatencySamples(), std::memory_order_relaxed);
    setLatencySamples(engine_.getLatencySamples());
}

void CratewarmerAudioProcessor::syncHostLatency()
{
    const int target = desiredLatencySamples_.load(std::memory_order_relaxed);
    if (getLatencySamples() != target)
        setLatencySamples(target);
}

void CratewarmerAudioProcessor::releaseResources()
{
    engine_.reset();
}

bool CratewarmerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainIn != mainOut)
        return false;
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto scIn = layouts.getChannelSet(true, 1);
        if (!scIn.isDisabled()
            && scIn != juce::AudioChannelSet::mono()
            && scIn != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void CratewarmerAudioProcessor::syncEngineParams() noexcept
{
    dsp::CratewarmerEngine::Params p;
    p.inputGainDb = loadParam(inputGainParam_, 0.0f);
    p.outputGainDb = loadParam(outputGainParam_, 0.0f);
    p.mix = loadParam(mixParam_, 1.0f);
    p.bypassed = loadParam(bypassParam_, 0.0f) >= 0.5f;
    p.routing = static_cast<dsp::RoutingConfig>(
        juce::jlimit(0, 6, static_cast<int>(std::lround(loadParam(routingParam_, 0.0f)))));
    for (size_t i = 0; i < 6; ++i)
        p.customOrder[i] = customOrder_[i].load(std::memory_order_relaxed);
    p.autoGainMode = static_cast<dsp::AutoGainMode>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(autoGainParam_, 1.0f)))));
    p.softClip = loadParam(softClipParam_, 1.0f) >= 0.5f;
    p.stereoMode = static_cast<dsp::StereoMode>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(stereoModeParam_, 0.0f)))));
    p.hqMode = static_cast<dsp::HqMode>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(hqModeParam_, 0.0f)))));
    p.fxSync = static_cast<dsp::FxSyncMode>(
        juce::jlimit(0, 5, static_cast<int>(std::lround(loadParam(fxSyncParam_, 0.0f)))));
    p.fxFreeMs = loadParam(fxFreeMsParam_, 220.0f);
    p.hostBpm = hostBpm_;

    p.macros.texture = loadParam(macroTextureParam_, 0.50f);
    p.macros.warmth = loadParam(macroWarmthParam_, 0.0f);
    p.macros.crunch = loadParam(macroCrunchParam_, 0.0f);
    p.macros.ghost = loadParam(macroGhostParam_, 0.0f);
    p.macros.ring = loadParam(macroRingParam_, 0.0f);
    p.macros.warp = loadParam(macroWarpParam_, 0.0f);
    p.macros.sub = loadParam(macroSubParam_, 0.0f);
    p.macros.weight = loadParam(macroWeightParam_, 0.0f);
    p.macros.tone = loadParam(macroToneParam_, 0.50f);

    p.tape.enabled = loadParam(tapeEnabledParam_, 0.0f) >= 0.5f;
    p.tape.personality = static_cast<dsp::TapePersonality>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(tapePersonalityParam_, 1.0f)))));
    p.tape.speed = static_cast<dsp::TapeSpeed>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(tapeSpeedParam_, 1.0f)))));
    p.tape.drive = loadParam(tapeDriveParam_, 0.25f);
    p.tape.bias = loadParam(tapeBiasParam_, 0.50f);
    p.tape.harmonics = loadParam(tapeHarmonicsParam_, 0.30f);
    p.tape.lowEmph = loadParam(tapeLowEmphParam_, 0.30f);
    p.tape.highEmph = loadParam(tapeHighEmphParam_, 0.50f);
    p.tape.comp = loadParam(tapeCompParam_, 0.20f);
    p.tape.mix = loadParam(tapeMixParam_, 0.80f);

    p.sampler.enabled = loadParam(samplerEnabledParam_, 0.0f) >= 0.5f;
    p.sampler.model = static_cast<dsp::SamplerModel>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(samplerModelParam_, 0.0f)))));
    p.sampler.engine.bitDepth = loadParam(samplerBitDepthParam_, 12.0f);
    p.sampler.engine.sampleRateHz = loadParam(samplerRateHzParam_, 26040.0f);
    p.sampler.engine.recon = loadParam(samplerReconParam_, 0.50f);
    p.sampler.engine.alias = loadParam(samplerAliasParam_, 0.50f);
    p.sampler.engine.resample = loadParam(samplerResampleParam_, 0.0f);
    p.sampler.engine.quantMode = static_cast<dsp::QuantizationMode>(
        juce::jlimit(0, 3, static_cast<int>(std::lround(loadParam(samplerQuantModeParam_, 0.0f)))));
    p.sampler.engine.spOutMode = static_cast<dsp::Sp1200OutputMode>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(sp1200OutModeParam_, 0.0f)))));

    p.saturation.enabled = loadParam(satEnabledParam_, 0.0f) >= 0.5f;
    p.saturation.model = static_cast<dsp::SaturationModel>(
        juce::jlimit(0, 3, static_cast<int>(std::lround(loadParam(satModelParam_, 0.0f)))));
    p.saturation.drive = loadParam(satDriveParam_, 0.20f);
    p.saturation.character = loadParam(satCharacterParam_, 0.45f);
    p.saturation.even = loadParam(satEvenParam_, 0.30f);
    p.saturation.odd = loadParam(satOddParam_, 0.25f);
    p.saturation.mix = loadParam(satMixParam_, 0.55f);

    p.tone.enabled = loadParam(toneEnabledParam_, 0.0f) >= 0.5f;
    p.tone.placement = static_cast<dsp::TonePlacement>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(tonePlacementParam_, 2.0f)))));
    p.tone.lowDb = loadParam(toneLowDbParam_, 0.0f);
    p.tone.midDb = loadParam(toneMidDbParam_, 0.0f);
    p.tone.midHz = loadParam(toneMidHzParam_, 950.0f);
    p.tone.highDb = loadParam(toneHighDbParam_, 0.0f);
    p.tone.hpfHz = loadParam(toneHpfHzParam_, 20.0f);
    p.tone.lpfHz = loadParam(toneLpfHzParam_, 20000.0f);
    p.tone.lpfRes = loadParam(toneLpfResParam_, 0.0f);
    p.tone.lowEmph = loadParam(toneLowEmphParam_, 0.0f);
    p.tone.hfSoften = loadParam(toneHfSoftenParam_, 0.0f);

    p.dynamics.enabled = loadParam(dynEnabledParam_, 0.0f) >= 0.5f;
    p.dynamics.comp = loadParam(dynCompParam_, 0.20f);
    p.dynamics.ratio = static_cast<dsp::DynRatio>(
        juce::jlimit(0, 3, static_cast<int>(std::lround(loadParam(dynRatioParam_, 1.0f)))));
    p.dynamics.scHpf = static_cast<dsp::DynScHpf>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(dynScHpfParam_, 1.0f)))));
    p.dynamics.extSidechain = loadParam(dynExtScParam_, 0.0f) >= 0.5f;
    p.dynamics.attackMs = loadParam(dynAttackMsParam_, 12.0f);
    p.dynamics.releaseMs = loadParam(dynReleaseMsParam_, 120.0f);
    p.dynamics.density = loadParam(dynDensityParam_, 0.25f);
    p.dynamics.mix = loadParam(dynMixParam_, 0.75f);

    p.movement.enabled = loadParam(movEnabledParam_, 0.0f) >= 0.5f;
    p.movement.wow = loadParam(movWowParam_, 0.0f);
    p.movement.flutter = loadParam(movFlutterParam_, 0.0f);
    p.movement.drift = loadParam(movDriftParam_, 0.0f);
    p.movement.noise = loadParam(movNoiseParam_, 0.0f);
    p.movement.noiseFlavor = static_cast<dsp::NoiseFlavor>(
        juce::jlimit(0, 3, static_cast<int>(std::lround(loadParam(movNoiseFlavorParam_, 0.0f)))));
    p.movement.clockInstability = loadParam(movClockInstabParam_, 0.0f);
    p.movement.width = loadParam(movWidthParam_, 0.50f);
    p.movement.seed = static_cast<uint32_t>(juce::jlimit(1, 9999, static_cast<int>(std::lround(loadParam(movSeedParam_, 1987.0f)))));

    p.pitchTune.enabled = loadParam(pitchEnabledParam_, 0.0f) >= 0.5f;
    p.pitchTune.mode = static_cast<dsp::PitchMode>(
        juce::jlimit(0, 2, static_cast<int>(std::lround(loadParam(pitchModeParam_, 0.0f)))));
    p.pitchTune.semitones = loadParam(pitchSemitonesParam_, 0.0f);
    p.pitchTune.cents = loadParam(pitchCentsParam_, 0.0f);
    p.pitchTune.formant = loadParam(pitchFormantParam_, 0.0f);
    p.pitchTune.key = juce::jlimit(0, 11, static_cast<int>(std::lround(loadParam(pitchKeyParam_, 0.0f))));
    p.pitchTune.scale = static_cast<dsp::PitchScale>(
        juce::jlimit(0, 3, static_cast<int>(std::lround(loadParam(pitchScaleParam_, 2.0f)))));
    p.pitchTune.retune = loadParam(pitchRetuneParam_, 0.75f);

    engine_.setParams(p);
    desiredLatencySamples_.store(engine_.getLatencySamples(), std::memory_order_relaxed);
}

void CratewarmerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            if (const auto bpm = pos->getBpm())
                hostBpm_ = juce::jlimit(40.0, 240.0, *bpm);
        }
    }

    auto mainBus = getBusBuffer(buffer, false, 0);
    const int numMainChannels = mainBus.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    const int mainInCh = getBusBuffer(buffer, true, 0).getNumChannels();
    for (int ch = mainInCh; ch < numMainChannels; ++ch)
        mainBus.clear(ch, 0, numSamples);

    const float* scPtrs[2] = { nullptr, nullptr };
    int scChannels = 0;
    if (getBusCount(true) > 1 && getBus(true, 1)->isEnabled())
    {
        auto scBus = getBusBuffer(buffer, true, 1);
        scChannels = juce::jlimit(0, kMaxSupportedChannels, scBus.getNumChannels());
        for (int ch = 0; ch < scChannels; ++ch)
            scPtrs[ch] = scBus.getReadPointer(ch);
    }

    syncEngineParams();
    engine_.process(mainBus.getArrayOfWritePointers(), numMainChannels, numSamples,
                    (scChannels > 0 ? scPtrs : nullptr), scChannels);
}

juce::AudioProcessorEditor* CratewarmerAudioProcessor::createEditor()
{
    return new CratewarmerAudioProcessorEditor(*this);
}

int CratewarmerAudioProcessor::getNumPrograms()
{
    return std::max(1, presetManager_.getNumPresets());
}

int CratewarmerAudioProcessor::getCurrentProgram()
{
    return juce::jlimit(0, getNumPrograms() - 1, presetManager_.getCurrentIndex());
}

void CratewarmerAudioProcessor::setCurrentProgram(int index)
{
    presetManager_.loadPreset(juce::jlimit(0, getNumPrograms() - 1, index));
    syncCustomOrderFromTree();
    syncEngineParams();
    syncHostLatency();
}

const juce::String CratewarmerAudioProcessor::getProgramName(int index)
{
    return presetManager_.getPresetName(index);
}

std::array<int, 6> CratewarmerAudioProcessor::getModuleOrder() const noexcept
{
    const int routeIdx = juce::jlimit(0, 6, static_cast<int>(std::lround(loadParam(routingParam_, 0.0f))));
    if (routeIdx < 6)
        return dsp::getPresetRoutingOrder(static_cast<dsp::RoutingConfig>(routeIdx));

    std::array<int, 6> out{};
    for (size_t i = 0; i < 6; ++i)
        out[i] = customOrder_[i].load(std::memory_order_relaxed);
    return dsp::isValidModuleOrder(out) ? out : dsp::getPresetRoutingOrder(dsp::RoutingConfig::ClassicConsole);
}

void CratewarmerAudioProcessor::setCustomModuleOrder(const std::array<int, 6>& newOrder)
{
    if (!dsp::isValidModuleOrder(newOrder))
        return;

    for (size_t i = 0; i < 6; ++i)
        customOrder_[i].store(newOrder[i], std::memory_order_relaxed);
    apvts_.state.setProperty(kCustomOrderProp, encodeOrder(newOrder), nullptr);

    // If the dragged order matches one of the 6 curated presets, select that preset cleanly;
    // otherwise select Custom (index 6).
    int targetRouteIdx = 6;
    for (int i = 0; i < 6; ++i)
    {
        if (newOrder == dsp::getPresetRoutingOrder(static_cast<dsp::RoutingConfig>(i)))
        {
            targetRouteIdx = i;
            break;
        }
    }
    if (auto* p = apvts_.getParameter(params::kRouting))
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(targetRouteIdx)));
}

void CratewarmerAudioProcessor::syncCustomOrderFromTree() noexcept
{
    if (apvts_.state.hasProperty(kCustomOrderProp))
    {
        std::array<int, 6> parsed{};
        if (decodeOrder(apvts_.state.getProperty(kCustomOrderProp).toString(), parsed))
        {
            for (size_t i = 0; i < 6; ++i)
                customOrder_[i].store(parsed[i], std::memory_order_relaxed);
        }
    }
}

void CratewarmerAudioProcessor::selectSlotA()
{
    if (!slotBActive_)
        return;
    slotBState_ = apvts_.copyState();
    slotBActive_ = false;
    if (slotAState_.isValid())
    {
        apvts_.replaceState(slotAState_.createCopy());
        syncCustomOrderFromTree();
    }
}

void CratewarmerAudioProcessor::selectSlotB()
{
    if (slotBActive_)
        return;
    slotAState_ = apvts_.copyState();
    slotBActive_ = true;
    if (slotBState_.isValid())
    {
        apvts_.replaceState(slotBState_.createCopy());
        syncCustomOrderFromTree();
    }
}

void CratewarmerAudioProcessor::copyActiveSlotToOther()
{
    auto copy = apvts_.copyState();
    if (slotBActive_)
        slotAState_ = copy;
    else
        slotBState_ = copy;
}

void CratewarmerAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    state.setProperty("schemaVersion", kStateSchemaVersion, nullptr);
    std::array<int, 6> cur{};
    for (size_t i = 0; i < 6; ++i)
        cur[i] = customOrder_[i].load(std::memory_order_relaxed);
    state.setProperty(kCustomOrderProp, encodeOrder(cur), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void CratewarmerAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState == nullptr)
        return;

    if (!xmlState->hasTagName(apvts_.state.getType()))
        return;

    const auto restored = juce::ValueTree::fromXml(*xmlState);
    if (restored.isValid())
    {
        apvts_.replaceState(restored);
        syncCustomOrderFromTree();
        // Sync discrete boolean parameters explicitly so VST3's host-side
        // controller cache reflects exact 0.0 / 1.0 values after state recall.
        for (auto* param : getParameters())
        {
            if (auto* boolParam = dynamic_cast<juce::AudioParameterBool*>(param))
                boolParam->setValueNotifyingHost(boolParam->get() ? 1.0f : 0.0f);
        }
        syncEngineParams();
        syncHostLatency();
    }
}
} // namespace cratewarmer
