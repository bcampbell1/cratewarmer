# CRATEWARMER

Cross-platform audio effect plugin (macOS VST3 / AUv2 / Standalone, Windows VST3 / Standalone, Linux VST3 / LV2 / Standalone) by Crates, built with C++20, JUCE 8, and CMake. Designed for sampler emulation and coloration effects.

- **Formats:** VST3 (macOS / Windows / Linux), AUv2 (macOS), LV2 (Linux), Standalone
- **macOS Architecture:** Universal Binary (`arm64;x86_64` — native Apple Silicon, Rosetta, and Intel Macs, macOS 13.0+)
- **Windows / Linux Architecture:** 64-bit (`x64`)
- **Latency:** 0 samples

## Features

### 6 Processing Modules (All OFF by Default)
1. **Tape** — Studio, Vintage, and Saturated tape personalities at 7.5 / 15 / 30 ips with bias, drive, head-bump emphasis, harmonics, compression, and parallel mix.
2. **Sampler** — Three vintage sampler models with configurable bit depth, sample rate, reconstruction filtering, aliasing, quantization style, and **45 RPM pitch-down `resmpl`** clock-foldover artifact (with live post-sampler waveform CRT):
   - **E-mu SP-1200** (`26,040 Hz` 12-bit linear, ZOH aliasing, selectable Out 1–2 `SSM2044`-inspired dynamic 4-pole filter, Out 3–6 static LPF, or raw Out 7–8)
   - **Akai MPC60** (`40 kHz` 12-bit non-linear companding model, `L4003` pre/de-emphasis stage)
   - **Akai S950** (variable `7.5–48 kHz` 12-bit linear, 6th-order Butterworth `MF6-50` reconstruction filter)
   > *Hardware modeling note: Public primary documentation does not include the exact Akai MPC60 factory companding ROM table or every SP-1200 static output R/C cutoff value; those stages use documented, tunable approximations rather than claiming bit-identical hardware ROM clones.*
3. **Saturation** — Tube, Transformer, Transistor, and Console models with independent even/odd harmonic shaping and mix.
4. **Tone** — Pre / Post / Split 3-band EQ (with draggable CRT nodes + live 24-band phosphor spectrum analyzer), HPF/LPF, low emphasis, and high-frequency softening.
5. **Dynamics** — Compressor with attack, release, density, parallel mix, and gain-reduction metering (0–20 dB).
6. **Movement** — Mono-tight wow, flutter, drift, selectable vintage noise textures (**tape hiss**, **vinyl crackle**, **crate dust**, **amp hum**) with signal-following auto-ducking, clock instability jitter (linked to Sampler), width, and deterministic seed.

### Always-Active Post-Chain Global Strip
Runs after the 6 modules even when every module is turned `OFF`:
- **TEXTURE** (`WARM` ↔ `GRIT`), **WARMTH**, **CRUNCH**, **WEIGHT** (~68 Hz bump), **TONE** (dark ↔ bright tilt), and global **MIX**
- **4 Independent, Stackable Zero-Latency Creative FX** (grid-locked for sample chopping, mono-linked — blend any or all simultaneously):
  - **GHOST** — Crossfaded micro-reverse swells blended underneath the live audio
  - **RING** — Warm sine ring-modulator (dusty AM throb to hollow bells)
  - **WARP** — 4-stage liquid allpass phase disperser + smooth sinusoidal wavefolder
  - **SUB** — Continuous `-1` octave dark vinyl sub-ghost

### Workflow & Interface
- Dusty phosphor green matte gunmetal hardware UI with all-lowercase Menlo monospace typography (`CRATEWARMER` brand mark uppercase) and 3D milk crate icon
- **Top-to-bottom drag-to-reorder layout** — grab any of the 6 module bay headers left/right to reorder the live signal chain directly (no redundant routing bar), feeding straight down into the always-active **master / post-chain** stage
- Starts clean on **`init - clean`** with a one-click **`reset`** button
- Full **Preset Browser** overlay with categories, live search, and 12 built-in gain-staged presets (plus user preset save/duplicate/delete), plus hardware CRT **About** window
- **A / B** comparison slots (preserving custom drag-and-drop module order per slot)
- Hover **helper tooltips** on every control; drag for live numeric value popups; double-click to reset; Shift-drag for fine control
- Studio-calibrated dual analog VU meters (`0 vu = -18 dbfs`, click to cycle `-18 / -14 / -12 db`), **RMS + Peak + Peak-Hold** stereo LED meter with `clip` latch, live CRT output telemetry (`pk`, `rms`, `crest`, `auto`), **`auto gain`**, **`soft clip`**, **`stereo / bass mono / mono`** master mode, Input/Output trim, and UI scale toggle (`85%` / `100%` / `115%`)

## Installing Pre-Built Plugins

Download the release `.zip` for your OS from the [Releases](https://github.com/bcampbell1/cratewarmer/releases) page.

### macOS (Universal `arm64` + `x86_64`)
1. Unzip `CRATEWARMER-v0.2.0-macOS-Universal.zip`.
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

### Windows (64-bit)
1. Unzip `CRATEWARMER-v0.2.0-Windows-x64.zip`.
2. Copy `CRATEWARMER.vst3` into:
   ```text
   C:\Program Files\Common Files\VST3\
   ```
3. Rescan plugins in your DAW and load **Crates → CRATEWARMER**.
   *(You can also run `CRATEWARMER.exe` directly as a standalone app.)*

### Linux (64-bit)
1. Unzip `CRATEWARMER-v0.2.0-Linux-x64.zip`.
2. Copy the plugin bundle(s) into your user plugin folder(s):
   - `CRATEWARMER.vst3` → `~/.vst3/`
   - `CRATEWARMER.lv2` → `~/.lv2/`
3. Rescan plugins in your DAW (Reaper, Bitwig, Ardour, etc.).

## Building from Source

If `external/JUCE` (`8.0.18-security`) and `external/Catch2` (`v3.16.1`) are not already cloned locally, CMake automatically fetches those exact pinned tags via `FetchContent`.

### macOS
Requires Xcode, CMake, and Ninja:
```bash
cmake -S . -B builds/release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0

cmake --build builds/release --parallel
builds/release/cratewarmer_unit_tests --reporter console
builds/release/cratewarmer_integration_tests --reporter console
```

### Windows
Requires Visual Studio 2022 (Desktop development with C++) and CMake:
```powershell
cmake -S . -B builds/release -G "Visual Studio 17 2022" -A x64
cmake --build builds/release --config Release --parallel
builds\release\Release\cratewarmer_unit_tests.exe --reporter console
builds\release\Release\cratewarmer_integration_tests.exe --reporter console
```

### Linux (Ubuntu / Debian)
Install JUCE system prerequisites first:
```bash
sudo apt-get install -y ninja-build pkg-config libasound2-dev libjack-jackd2-dev \
  libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev \
  libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev

cmake -S . -B builds/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build builds/release --parallel
builds/release/cratewarmer_unit_tests --reporter console
builds/release/cratewarmer_integration_tests --reporter console
```

### Packaging Release Zips
- **Local (macOS / Linux):** `./scripts/package_release.sh v0.1.0`
- **All 3 OSes automatically (macOS + Windows + Linux):** Push a version tag (e.g., `git tag v0.1.0 && git push origin v0.1.0`) or trigger the **Build & Package CRATEWARMER** GitHub Actions workflow.

### Validation (macOS)
```bash
auval -v aufx Crwm Crts
arch -x86_64 auval -v aufx Crwm Crts
tools/pluginval/pluginval.app/Contents/MacOS/pluginval --strictness-level 8 --validate-in-process --validate builds/release/CRATEWARMER_artefacts/Release/VST3/CRATEWARMER.vst3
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
scripts/       # Release packaging scripts
.github/       # Multi-OS CI & release workflow (macOS, Windows, Linux)
docs/          # PROJECT_SPEC.md, DSP_SPEC.md, DEVELOPMENT_PLAN.md, RESEARCH.md
```

## Licensing Note

This project is currently developed for personal and non-commercial use under JUCE 8's free tier (GPLv3). The Steinberg VST 3.8 SDK is MIT-licensed.
