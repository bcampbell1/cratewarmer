# CRATEWARMER

Cross-platform audio effect plugin (macOS VST3 / AUv2 / Standalone, Windows VST3 / Standalone, Linux VST3 / LV2 / Standalone) by Crates, built with C++20, JUCE 8, and CMake. Designed for sampler emulation and coloration effects.

![CRATEWARMER plugin interface](docs/images/cratewarmer-ui.png)

- **Formats:** VST3 (macOS / Windows / Linux), AUv2 (macOS), LV2 (Linux), Standalone
- **macOS Architecture:** Universal Binary (`arm64;x86_64` — native Apple Silicon, Rosetta, and Intel Macs, macOS 13.0+)
- **Windows / Linux Architecture:** 64-bit (`x64`)
- **Latency:** 0 samples when Pitch & Movement pitch-mod are off; exact phase-aligned PDC reported automatically when Pitch or Movement wow/flutter/drift are active

## Features

### Pre-Chain Vintage Pitch & Tune Section (0% CPU & 0 Latency When OFF)
- **Live CRT Key Detector** — 4x-decimated chroma estimator displaying real-time musical key estimates (`est: c min`)
- **Grain Mode** — WSOLA cross-correlated vintage hardware-sampler pitch shifter (`±12 st`, `±50 cents` vinyl fine tuning, formant tilt)
- **Clean Mode** — 2048-pt zero-phase Identity Phase-Locked STFT vocoder with true spectral-envelope formant preservation and independent formant shifting (chipmunk soul to chopped-and-screwed)
- **Mono Auto-Tune Mode** — Band-limited YIN pitch detector with 3-frame median filtering, ±18 cent scale-note hysteresis, and pitch-synchronous WSOLA snapping vocals, vocal chops, and 808s to selectable **Key** + **Scale** (`Chromatic`, `Major`, `Minor`, `Minor Pentatonic`) with adjustable **Retune Speed** and live horizontal cents needle

### 6 Processing Modules (All OFF by Default)
1. **Tape** — Studio, Vintage, and Saturated tape personalities at 7.5 / 15 / 30 ips with `-6.0` to `+24.0 dB` analog input drive, open high-end balance, bias, head-bump emphasis, harmonics, compression, and phase-aligned parallel mix.
2. **Sampler** — Three vintage sampler models with configurable bit depth, sample rate, one-click native **`snap`** button, reconstruction filtering, aliasing, quantization style, and **45→33 RPM pitch-down `resmpl`** clock-foldover artifact (with live post-sampler waveform CRT & semitone cue):
   - **E-mu SP-1200** (`26,040 Hz` 12-bit linear, ZOH aliasing, studio-level calibrated Out 1–2 `SSM2044`-inspired dynamic 4-pole filter, Out 3–6 static LPF, or raw Out 7–8)
   - **Akai MPC60** (`40 kHz` 12-bit non-linear companding model, `L4003` pre/de-emphasis stage)
   - **Akai S950** (variable `7.5–48 kHz` 12-bit linear, 6th-order Butterworth `MF6-50` reconstruction filter)
   > *Hardware modeling note: Public primary documentation does not include the exact Akai MPC60 factory companding ROM table or every SP-1200 static output R/C cutoff value; those stages use documented, tunable approximations rather than claiming bit-identical hardware ROM clones.*
3. **Saturation** — Tube, Transformer, Transistor, and Console models (`2x` standard, upgrades to `4x` in `hq 4x`) with `-6.0` to `+24.0 dB` analog input drive, independent even/odd harmonic shaping, and phase-aligned parallel mix.
4. **Tone** — Pre / Post / Split 3-band EQ with **sweepable mid frequency** (`200 Hz – 4.5 kHz`, draggable horizontally & vertically on the live 24-band CRT spectrum), HPF, **resonant LPF (`200 Hz – 20 kHz` + `Q` resonance)**, low emphasis, and high-frequency softening.
5. **Dynamics** — Compressor with independent threshold (`comp`), selectable **ratio (`2:1`, `4:1`, `8:1`, `smash`)**, selectable **sidechain HPF (`off`, `90 Hz`, `180 Hz`)**, **external sidechain bus** input (`ext`), attack, release, density (oversampled in `hq`), parallel mix, and gain-reduction metering (0–20 dB).
6. **Movement** — Phase-aligned, mono-tight wow, flutter, drift (clean parallel dry/wet alignment + host PDC), selectable vintage noise textures (**tape hiss**, **vinyl crackle**, **crate dust**, **amp hum**) with signal-following auto-ducking, clock instability jitter (linked to Sampler), width, and deterministic seed.

### Always-Active Post-Chain Global Strip
Runs after the 6 modules even when every module is turned `OFF`:
- **TEXTURE** (`WARM` ↔ `GRIT`), **WARMTH**, **CRUNCH**, **WEIGHT** (~68 Hz bump), **TONE** (dark ↔ bright tilt), and phase-aligned global **MIX**
- **4 Independent, Stackable Creative FX** with **`free | sync` FX Timing** (rotary **`40–1000 ms`** free delay knob or DAW BPM divisions `1/16`, `1/8`, `1/8d`, `1/4`, `1/2`) and selectable **`hq 1x | 2x | 4x`** anti-aliased oversampling:
  - **GHOST** — Crossfaded micro-reverse swells (free or synced to host BPM)
  - **RING** — Warm sine ring-modulator with musical Hz + note readout (e.g., `440 hz (a4)`)
  - **WARP** — 4-stage liquid allpass phase disperser + smooth sinusoidal wavefolder (tempo-syncable LFO)
  - **SUB** — Continuous `-1` octave dark vinyl sub-ghost

### Workflow & Interface
- **Tactile Minimalist Akai MPC60 II** hardware UI — warm matte stone-grey chassis, dark charcoal top bar with 2 px Akai crimson stripe and pure uppercase **`CRATEWARMER`** wordmark, backlit teal-slate LCDs, vintage cream analog VU meters, and all-lowercase Menlo monospace control typography
- **Ergonomic Control Grammar** — 2-tier machined knobs (charcoal primary / pad-grey secondary / single crimson `texture` hero dial), bipolar center-origin tick arcs, segmented radio switches (`grain | clean | tune`, `7.5 | 15 ips | 30`, `sp12 | mpc60 | s950`, `pre | split | post`, `1x | 2x | 4x`, `a | b`), semitone stepper (`- +0 st +`), horizontal parallel mix micro-faders (`tape mix`, `sat mix`, `dyn mix`), vertical `in`/`out` console faders, deterministic `seed` re-roll button, context-aware sampler spec badge, and 3-way icon stereo switch (`st | sub | m`)
- **Top-to-bottom drag-to-reorder layout** — Pre-chain **pitch / tune** 1U strip -> 6 draggable module bays -> always-active **master / post-chain** & metering deck
- **Undo / Redo** history (`Cmd+Z` / `Cmd+Shift+Z`), **`hq 1x | 2x | 4x`** oversampling switch, **`reset`** to `init - clean`, and **A / B** comparison slots
- Matching MPC60 II **Preset Browser** overlay (**38 gain-staged factory presets** across 10 studio-role categories + live search), custom **Save Preset** dialog, and **About** window
- Hover **helper tooltips** on every control; drag for live numeric value popups; double-click to reset; Shift-drag for fine control
- Studio-calibrated dual analog VU meters (`0 vu = -18 dbfs`, clickable `-18v` badge cycles `-18 / -14 / -12 db`), **RMS + Peak + Peak-Hold** stereo LED meter, live teal-slate output telemetry (`pk`, `rms`, `crest`, `pnch`/`0db`), 3-way **`off | punch | 0db`** Auto-Gain, **`clip`**, 3-way icon **`st | sub | m`** stereo mode, vertical `in`/`out` faders, and UI scale dropdown (`85%` / `100%` / `115%`)

## Installing Pre-Built Plugins

Download the release `.zip` for your OS from the [Releases](https://github.com/bcampbell1/cratewarmer/releases) page.

### macOS (Universal `arm64` + `x86_64`)
1. Unzip `CRATEWARMER-v0.3.0-macOS-Universal.zip`.
2. Copy the bundles into your system plugin folders:
   - `CRATEWARMER.vst3` → `/Library/Audio/Plug-Ins/VST3/`
   - `CRATEWARMER.component` → `/Library/Audio/Plug-Ins/Components/`
3. Allow the unsigned/ad-hoc signed plugin past macOS Gatekeeper (required because builds are not Apple-notarized) using **either** method:
   - **Terminal (fastest, clears both bundles at once):**
     ```bash
     xattr -cr /Library/Audio/Plug-Ins/VST3/CRATEWARMER.vst3 /Library/Audio/Plug-Ins/Components/CRATEWARMER.component
     ```
   - **Without Terminal (System Settings):** If macOS shows *"CRATEWARMER Not Opened"*, click **Done** (not *Move to Trash*), then open **System Settings → Privacy & Security**, scroll to the bottom, and click **Open Anyway**.
   *(Without this step, macOS Gatekeeper may block the plugin or your DAW may silently skip it during scanning.)*
4. Restart your DAW (in **Ableton Live**, hold **Option** and click **Rescan** under **Settings → Plug-Ins** if it doesn't appear).
5. Load **Crates → CRATEWARMER** (AUv2 or VST3).

### Windows (64-bit)
1. Unzip `CRATEWARMER-v0.3.0-Windows-x64.zip`.
2. Copy `CRATEWARMER.vst3` into:
   ```text
   C:\Program Files\Common Files\VST3\
   ```
3. Rescan plugins in your DAW and load **Crates → CRATEWARMER**.
   *(You can also run `CRATEWARMER.exe` directly as a standalone app.)*

### Linux (64-bit)
1. Unzip `CRATEWARMER-v0.3.0-Linux-x64.zip`.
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
