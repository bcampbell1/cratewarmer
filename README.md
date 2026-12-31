# CRATEWARMER

macOS audio effect plugin (VST3 / AUv2 / Standalone) by **Crates**, built with C++20, JUCE 8, and CMake. Designed for hip-hop production, vintage sampling, analog coloration, and sample flipping in Ableton Live.

- **Formats:** VST3, AUv2, Standalone
- **Architecture:** Universal Binary (`arm64;x86_64` — native Apple Silicon, Rosetta, and Intel Macs)
- **Minimum macOS:** 13.0 (Ventura)
- **Latency:** 0 samples

## Features

### 6 Processing Modules (All OFF by Default)
1. **Tape** — Studio, Vintage, and Saturated tape personalities at 7.5 / 15 / 30 ips with bias, drive, head-bump emphasis, harmonics, compression, and parallel mix.
2. **Sampler** — Three vintage sampler models with configurable bit depth, sample rate, reconstruction filtering, aliasing, and quantization style:
   - **E-mu SP-1200** (`26,040 Hz` 12-bit linear, ZOH aliasing, selectable Out 1–2 `SSM2044`-inspired dynamic 4-pole filter, Out 3–6 static LPF, or raw Out 7–8)
   - **Akai MPC60** (`40 kHz` 12-bit non-linear companding model, `L4003` pre/de-emphasis stage)
   - **Akai S950** (variable `7.5–48 kHz` 12-bit linear, 6th-order Butterworth `MF6-50` reconstruction filter)
   > *Hardware modeling note: Public primary documentation does not include the exact Akai MPC60 factory companding ROM table or every SP-1200 static output R/C cutoff value; those stages use documented, tunable approximations rather than claiming bit-identical hardware ROM clones.*
3. **Saturation** — Tube, Transformer, Transistor, and Console models with independent even/odd harmonic shaping and mix.
4. **Tone** — Pre / Post / Split 3-band EQ (with draggable CRT nodes), HPF/LPF, low emphasis, and high-frequency softening.
5. **Dynamics** — Compressor with attack, release, density, parallel mix, and gain-reduction metering (0–20 dB).
6. **Movement** — Mono-tight wow, flutter, drift, noise floor, clock instability jitter (linked to Sampler), width, and deterministic seed.

### Always-Active Post-Chain Global Strip
Runs after the 6 modules even when every module is turned `OFF`:
- **TEXTURE** (`WARM` ↔ `GRIT`), **WARMTH**, **CRUNCH**, **WEIGHT** (~68 Hz bump), **TONE** (dark ↔ bright tilt), and global **MIX**
- **4 Zero-Latency Creative FX Modes** (grid-locked for sample chopping, mono-linked):
  - **GHOST** — Crossfaded micro-reverse swells blended underneath the live audio
  - **RING** — Warm sine ring-modulator (dusty AM throb to hollow bells)
  - **WARP** — 4-stage liquid allpass phase disperser + smooth sinusoidal wavefolder
  - **SUB** — Continuous `-1` octave dark vinyl sub-ghost

### Workflow & Interface
- Dusty phosphor green matte gunmetal hardware UI with monospace typography and 3D milk crate icon
- Starts clean on **`INIT - Clean`** with a one-click **`RESET`** button
- Full **Preset Browser** overlay with categories, live search, and 12 built-in gain-staged presets (plus user preset save/duplicate/delete)
- **A / B** comparison slots, **6 curated signal routings** (click any block in the bottom routing bar to toggle modules ON/OFF)
- Hover **helper tooltips** on every control; drag for live numeric value popups; double-click to reset; Shift-drag for fine control
- Dual analog VU meters, stereo peak LED bars, Input/Output trim, and UI scale toggle (`85%` / `100%` / `115%`)

## Installing Pre-Built Plugins (macOS)

1. Download and unzip `CRATEWARMER-v0.1.0-macOS-Universal.zip` from the [Releases](https://github.com/bcampbell1/cratewarmer/releases) page.
2. Copy the bundles into your system plugin folders:
   - `CRATEWARMER.vst3` → `/Library/Audio/Plug-Ins/VST3/`
   - `CRATEWARMER.component` → `/Library/Audio/Plug-Ins/Components/`
3. Clear the macOS download quarantine tag (required because builds are ad-hoc signed, not Apple-notarized):
   ```bash
   xattr -cr /Library/Audio/Plug-Ins/VST3/CRATEWARMER.vst3 /Library/Audio/Plug-Ins/Components/CRATEWARMER.component
   ```
   *(Without this step, macOS Gatekeeper may block the plugin or your DAW may silently skip it during scanning.)*
4. Restart your DAW (in **Ableton Live**, hold **Option** and click **Rescan** under **Settings → Plug-Ins** if it doesn't appear).
5. Load **Crates → CRATEWARMER** (AUv2 or VST3).

## Building from Source

### Prerequisites
- macOS 13+ with **Xcode** (Command Line Tools alone do not include all Audio Unit headers)
- **CMake** and **Ninja**
- Local dependencies placed inside `external/` (gitignored):
  - **JUCE** `8.0.18-security` at `external/JUCE`
  - **Catch2** `v3.16.1` at `external/Catch2`
- Optional validator: **pluginval** `v1.0.4` at `tools/pluginval`

### Configure, Build, and Test
```bash
cmake -S . -B builds/release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0

cmake --build builds/release --parallel 10

builds/release/cratewarmer_unit_tests --reporter console
builds/release/cratewarmer_integration_tests --reporter console
```

Built bundles are written to:
- `builds/release/CRATEWARMER_artefacts/Release/VST3/CRATEWARMER.vst3`
- `builds/release/CRATEWARMER_artefacts/Release/AU/CRATEWARMER.component`
- `builds/release/CRATEWARMER_artefacts/Release/Standalone/CRATEWARMER.app`

### Validation (macOS)
```bash
auval -v aufx Crwm Crts
arch -x86_64 auval -v aufx Crwm Crts
tools/pluginval/pluginval.app/Contents/MacOS/pluginval --strictness-level 8 --validate-in-process --validate /Library/Audio/Plug-Ins/VST3/CRATEWARMER.vst3
tools/pluginval/pluginval.app/Contents/MacOS/pluginval --strictness-level 8 --validate-in-process --validate /Library/Audio/Plug-Ins/Components/CRATEWARMER.component
```

## Project Layout

```text
src/
  dsp/
    core/      # TPT filters, biquads, oversampler, quantizer, parameter smoothing
    engine/    # CratewarmerEngine (6 curated routings, dry/wet, metering, bypass)
    modules/   # Tape, Sampler (SP-1200/MPC60/S950), Saturation, Tone, Dynamics, Movement, GlobalPostStage
  plugin/      # JUCE AudioProcessor, parameter IDs, PresetManager, A/B slots
  ui/          # CratewarmerLookAndFeel, HardwareDisplays, PresetBrowserOverlay, PluginEditor
tests/
  unit/        # DSP module & engine Catch2 unit tests
  integration/ # JUCE processor integration tests
docs/          # PROJECT_SPEC.md, DSP_SPEC.md, DEVELOPMENT_PLAN.md, RESEARCH.md
```

## Licensing Note

This project is currently developed for personal and non-commercial use under JUCE 8's free tier (GPLv3). The Steinberg VST 3.8 SDK is MIT-licensed.