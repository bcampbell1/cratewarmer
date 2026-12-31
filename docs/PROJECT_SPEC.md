# CHONKBOX — Project Specification

> **Status:** Planning & Specification (Phase 0 — Pre-Implementation)
> **Brand Name:** CHONKBOX (always uppercase; no tagline assigned)
> **Primary Platform:** macOS (Apple Silicon `arm64` first; Intel `x86_64` evaluated separately)
> **Formats:** VST3, Audio Unit (AUv2)
> **Primary DAW:** Ableton Live (Live 12 Suite installed: `12.4.17`)

---

## 1. Product Identity & Vision

- **Product Name:** `CHONKBOX` (always styled uppercase).
- **Tagline:** None. Do **not** invent, display, or add a tagline without explicit approval.
- **Category:** Vintage Sampling & Analog Coloration Audio Effect Plugin.
- **Primary Purpose:** Continuous real-time creative audio coloration for hip-hop, sample-based music production, and sound design.
- **Target Source Material:** Clean samples, drum breaks, drums, bass, piano, soul samples, and melodic loops.
- **Default Personality:** **Balanced Vintage** — capable of subtle, high-quality analog warmth and lush density without obvious degradation, as well as gritty, crunchy, aggressive sampler textures. Not exclusively lo-fi.
- **Operating Mode:** Continuous real-time insert/bus audio effect. MIDI input and sample capture are **not** required for normal processing.

---

## 2. Target Platform & Environment Baseline

Snapshot captured during initial environment inspection (2026-12-30):

| Item | Observed Value | Status / Notes |
| --- | --- | --- |
| Operating System | macOS 15.1.1 (Build `24B91`) | Current Apple Silicon macOS |
| CPU / Architecture | Apple M2 Pro (`arm64`), 10 cores | Native Apple Silicon primary target |
| Memory | 32 GB (`34,359,738,368` bytes) | Ample for C++/DSP builds and DAW testing |
| Disk Space (`/System/Volumes/Data`) | 926 GiB total, 862 GiB used, **34 GiB free (97%)** | Sufficient for JUCE 8 + Debug/Release builds (updated post-Xcode 16.2 install) |
| Active Developer Dir | `/Applications/Xcode.app/Contents/Developer` | Full `Xcode.app` (`16.2`, Build `16C5032a`) active |
| Compiler | Apple clang `16.0.0` (`clang-1600.0.26.6`) | Current C++20/Apple Silicon toolchain |
| Installed macOS SDKs | `MacOSX15.2.sdk` (SDK `15.2`) | Matches macOS 15 target |
| CMake | `4.5.2` (Homebrew) | Modern CMake 4.x; removed compatibility `< 3.5` |
| Ninja | `1.13.2` (Homebrew) | Ready for fast CLI builds |
| Git | `2.98.0` (Homebrew) | Repo initialized (`main`, no commits yet) |
| Homebrew | `7.0.24` | Installed |
| Python | `3.15.3` (Homebrew) | Available for DSP analysis/test scripts |
| Audio Validation | `/usr/bin/auval` present | Available for AU validation |
| Installed DAWs | Ableton Live 12 Suite (`12.4.17`), Ableton Live 10 Suite, Pro Tools, GarageBand | Primary test target: Ableton Live 12 Suite |
| Missing Dependencies | JUCE 8, Catch2 v3, `pluginval`, `pkg-config`, `ccache` | Requires user approval before installing |
| System Plug-In Folders | `/Library/Audio/Plug-Ins/VST3` and `/Components` present | `~/Library/Audio/Plug-Ins/VST3` absent; `Components` blocked in sandbox |

---

## 3. Functional Scope (v1.0)

### 3.1 Core Global Controls

- **Input Gain** & **Output Gain** (smooth, click-free, calibrated dB readout).
- **Global Dry/Wet Mix** (`0%–100%`, phase-aligned when latency is non-zero).
- **Macros** (mapped smoothly to underlying module parameters; exact curves tuned during Phase 4):
  - **Texture** (hero macro: `WARM` ↔ `VINTAGE` ↔ `GRIT`, default centered on Balanced Vintage).
  - **Warmth**, **Crunch**, **Weight**, **Movement**, **Tone**.
- **Channel Support:** Mono-to-mono, mono-to-stereo (where applicable / stereo variation), and stereo-to-stereo.
- **Metering:** Dual analog-style stereo VU meters (ballistics modeled per standard VU integration), stereo peak/bar LED meters, and Dynamics Gain Reduction (`GR`) meter.
- **A/B Comparison:** Two independent state slots for instant auditioning.
- **Preset Management:** Save, load, duplicate, delete user presets; curated factory presets across categories (`All`, `Butter`, `Soul`, `Tape`, `SP Character`, `Dust`, `Boom Bap`, `Destroy`, `Clean Color`).
- **Automation & State:** Full DAW parameter automation via JUCE `AudioProcessorValueTreeState` (APVTS), sample-rate/buffer-size change resilience, full session state save/restore.
- **Signal Routing:** A small, curated set of musical module-ordering presets (e.g., Tape-first, Sampler-first, Dynamics-first, Parallel Color) rather than a free-form modular patchbay in v1.0.

### 3.2 Six Independent Processing Modules

Each module has its own independent DSP class (no cross-module hidden state), per-module bypass toggle (click-free crossfade), and clearly typed parameters:

1. **MODULE 01 — TAPE:** Three initial personalities (`Studio Tape`, `Vintage Tape`, `Saturated Tape`). Controls: Speed (`7.5`, `15`, `30` ips), Input Drive, Bias, Harmonics, Low Emphasis, High Emphasis, Tape Compression, Tape Mix.
2. **MODULE 02 — SAMPLER:** Three distinct hardware-inspired architectures (`E-mu SP-1200`, `Akai MPC60`, `Akai S950`). Controls: Model selector, Bit Depth characteristics, Sample Rate / Bandwidth (respecting model architecture), Quantization mode, Reconstruction (`RECON`), Aliasing / Pitch-dependent artifacts (`ALIAS`).
3. **MODULE 03 — SATURATION:** Four coloration topologies (`Tube`, `Transformer`, `Transistor`, `Console`). Controls: Drive, Character, Even Harmonics, Odd Harmonics, Mix.
4. **MODULE 04 — TONE:** Vintage EQ & filtering. Controls: Low / Mid / High (`±12 dB` musical vintage curves), HPF, LPF, Low-frequency emphasis, High-frequency softening, Pre/Post filter placement.
5. **MODULE 05 — DYNAMICS:** Soft glue compression & transient rounding. Controls: Comp, Attack, Release, Density, Mix (parallel compression).
6. **MODULE 06 — MOVEMENT:** Analog instability & width. Controls: Wow, Flutter, Pitch Drift, Noise, Clock Instability, Stereo Width, Repeatable Randomization Seed.

---

## 4. Visual Identity & Reference Alignment

Reference asset: [chonkbox-interface-reference.png.png](file:///Users/bcampbellcraven/Development/CHONKBOX/references/images/chonkbox-interface-reference.png.png)

### Visual Principles (Confirmed)
- Dark charcoal and black hardware chassis panels with brushed metal detailing and corner hardware fasteners.
- Warm amber LED/LCD illumination and ivory typography.
- Tactile hardware-inspired rotary knobs with illuminated amber arc indicators.
- Vintage LCD/CRT-style per-module micro-displays (reel graphic, amber sampler waveform, glowing tube graphic, EQ curve, GR meter, wow/flutter waveform).
- Dual warm-backlit analog VU meters plus vertical stereo LED meters.
- Clear visual hierarchy: top utility/preset bar → macro & output/VU strip → 6-module bay → bottom routing & preset category bar.
- Avoid generic modern SaaS aesthetics.

### Discrepancies Between Mockup & `AGENTS.md` (Resolved in Favor of `AGENTS.md`)

| Element | Mockup Image | Required by `AGENTS.md` / Spec |
| --- | --- | --- |
| Brand Name | `VINTAGE SAMPLER` | **`CHONKBOX`** (always uppercase) |
| Tagline | `SAMPLING • TAPE • SATURATION • CHARACTER` | **None** — omit tagline completely |
| Tape Controls | Speed, Bias, Drive, Low Emph, High Emph, Harmonics | Also include **Tape Compression** and **Tape Mix** (accessible in panel or compact row/sub-control) |
| Tone Placement | HPF, LPF, Low, Mid, High | Also expose **Pre/Post** filter placement |
| Movement Controls | Wow, Flutter, Drift, Noise, Width | Also include **Clock Instability** & **Repeatable Seed** |
| Bottom Routing | Shows 4-module example (`Tape → Sampler → Saturation → Tone`) | Represent full 6-module curated routing order |
| Settings / Advanced | Gear icon in top-right | Houses Oversampling quality, UI scaling, seed lock, and diagnostics (avoid cluttering main face) |

---

## 5. Proposed Software Architecture

Strict separation between **pure C++ DSP** (zero GUI dependencies, testable headless), **plugin/parameter layer** (JUCE audio processor & APVTS), and **GUI layer** (JUCE components & custom hardware LookAndFeel).

### 5.1 Repository Layout (Planned)

```text
CHONKBOX/
├── CMakeLists.txt                  # Root build (CMake 3.22...3.31+, C++20)
├── cmake/                          # Compiler flags, sanitizer options, helpers
├── external/                       # Pinned deps (e.g., JUCE 8 submodule or FetchContent cache)
├── docs/                           # PROJECT_SPEC, DSP_SPEC, DEVELOPMENT_PLAN, RESEARCH
├── presets/                        # Factory preset XML/JSON assets (embedded via BinaryData)
├── references/                     # User reference manuals, images, audio (READ-ONLY)
├── src/
│   ├── dsp/                        # Pure C++20 DSP library (no GUI / minimal JUCE dep)
│   │   ├── core/                   # Smoothing, Oversampling, RingBuffer, Denormals, PRNG
│   │   ├── modules/
│   │   │   ├── tape/               # TapeModule + personalities
│   │   │   ├── sampler/            # SamplerModule + SP1200Engine, MPC60Engine, S950Engine
│   │   │   ├── saturation/         # SaturationModule + 4 circuit topologies
│   │   │   ├── tone/               # ToneModule (pre/post HPF/LPF + vintage EQ)
│   │   │   ├── dynamics/           # DynamicsModule (soft comp + transient rounding)
│   │   │   └── movement/           # MovementModule (wow, flutter, drift, noise, jitter)
│   │   └── engine/                 # ChonkboxEngine (routing, macros, dry/wet, bypass xfade)
│   ├── plugin/                     # JUCE AudioProcessor, APVTS, Presets, A/B, Metering FIFO
│   └── ui/                         # Custom LookAndFeel, Panels, Knobs, Meters, LCD views
├── tests/
│   ├── unit/                       # Catch2 DSP unit tests (headless, no DAW)
│   ├── integration/                # Plugin processor, state, RT-safety, buffer/SR tests
│   └── audio/                      # Offline render regression, THD/aliasing/null tests
└── builds/                         # Out-of-source CMake build directories (gitignored)
```

### 5.2 Real-Time Threading & State Contract

- **Audio Thread (`processBlock`):** Zero heap allocations, zero mutex locks, zero file I/O, zero logging, zero exception throwing. Uses pre-allocated scratch buffers sized in `prepareToPlay`. Denormals flushed (`juce::ScopedNoDenormals`). Non-finite outputs (`NaN`/`Inf`) guarded at module boundaries and master output.
- **Parameter Delivery:** Atomic float reads from APVTS into DSP target values, converted to per-sample smoothed values (`SmoothedValue` or one-pole exponential smoother) inside each module.
- **Metering / Visualization Data:** Lock-free single-producer/single-consumer (SPSC) atomic values or FIFO from audio thread to UI timer thread (e.g., 30–60 Hz polling). UI never touches DSP internal state directly.
- **Preset / Routing Changes:** Routing switches and module bypasses apply short equal-power crossfades (e.g., 5–15 ms) to eliminate clicks. Non-RT preset parsing occurs on the message thread.

### 5.3 JUCE 8 Architecture & Licensing Notes

- **CMake Integration:** Use `juce_add_plugin(CHONKBOX ...)` with `FORMATS VST3 AU` (plus optional `Standalone` for rapid development debugging). Set `IS_SYNTH FALSE`, `NEEDS_MIDI_INPUT FALSE`, `NEEDS_MIDI_OUTPUT FALSE`, `IS_MIDI_EFFECT FALSE`, `COPY_PLUGIN_AFTER_BUILD FALSE` (explicit install script/option so builds stay inside the project unless installing for Ableton testing).
- **C++ Standard:** C++20 (`CMAKE_CXX_STANDARD 20`, required for clean modern DSP utilities; JUCE 8 minimum is C++17).
- **JUCE Licensing Decision:** Personal use and non-commercial sharing with friends (proceeding under **JUCE 8 GPLv3**; if distributing binaries, keep corresponding source available per GPLv3). Any future commercial distribution requires separate owner review and licensing.
- **Plugin Identifiers:** Manufacturer Code `Chnk`, Plugin Code `Chbx`, Bundle ID `com.chonkbox.audio.chonkbox`, `CMAKE_OSX_DEPLOYMENT_TARGET "13.0"`, Universal Binary (`arm64;x86_64`) for native Apple Silicon, Rosetta hosts, and Intel Macs.
- **VST3 SDK Licensing:** Note that Steinberg transitioned VST 3.8 SDK (October 2025) to the permissive **MIT License**, eliminating previous VST3 proprietary signing/copyleft friction (see [RESEARCH.md](file:///Users/bcampbellcraven/Development/CHONKBOX/docs/RESEARCH.md)).
- **Dependencies Policy:** Keep third-party dependencies minimal — JUCE 8 (core/audio/gui/dsp) and Catch2 v3 (tests only). Avoid bundling external DSP libraries unless license-reviewed and approved.

---

## 6. Non-Functional Requirements

- **Latency:** Target **0 samples** in standard mode (`LOW LATENCY` / `1×` internal rate). When optional oversampling is enabled for Tape/Saturation, report exact latency accurately via `setLatencySamples()` so Ableton Live Delay Compensation keeps dry/wet and parallel tracks phase-aligned.
- **Sample Rates:** Support `44.1 kHz`, `48 kHz`, `88.2 kHz`, `96 kHz`, and `192 kHz` seamlessly, including mid-session switches.
- **Buffer Sizes:** Handle arbitrary block sizes from `32` to `4096` samples, including odd/non-power-of-two blocks and sudden block-size changes (Ableton automation/rendering edge cases).
- **CPU Budget:** Target comfortable multi-instance usage on Apple M2 Pro (specific benchmark target to be locked in Phase 2/3, e.g., `< 2–3%` single-core load per active instance at `48 kHz / 128` samples in standard mode).
- **Safety & Stability:** Pass `auval`, `pluginval` (strictness level 5 baseline, level 8–10 for release), and Ableton Live 12 real-time + offline bounce tests.

---

## 7. Verification & Testing Strategy Overview

1. **Automated Unit Tests (`Catch2 v3`):** Headless DSP tests covering each module in isolation (quantization step accuracy, filter -3 dB corner/slope, aliasing signatures, hysteresis convergence, gain staging, NaN/Inf resilience, mono/stereo invariance, parameter smoothing monotonicity, zero-allocation assertions where feasible).
2. **Integration Tests:** Instantiate `AudioProcessor` headlessly; test `prepareToPlay` across all sample rates/buffer sizes, rapid automation sweeps, bypass crossfades, routing switches, state save/restore round-trips, and preset recall.
3. **Host Validation:**
   - Apple `auval -v aufx <CODE> <MANU>` for AUv2.
   - `pluginval --strictness-level 5` (CI/phase gate) and `8–10` (pre-release) for VST3 & AU.
   - Real-world testing in **Ableton Live 12 Suite** (`arm64` native): live playback, heavy automation, MIDI-free audio track & drum bus inserts, freezing/flattening, offline export, and project reload.
4. **Audio Quality & Measurement Tests (`tests/audio/`):** Python/CLI offline rendering of test signals (sine sweeps, multi-tone IMD, impulses, silence, -60 dBFS tails, real drum breaks/soul loops) comparing THD, aliasing foldback, noise floor, frequency response, and phase behavior against documented hardware expectations.
5. **Real-Time & CPU Profiling:** Instruments (Time Profiler / Allocations) on M2 Pro; AddressSanitizer / UBSan builds in CI/dev (`Debug` / `Sanitize` CMake preset).

---

## 8. Out of Scope (v1.0)

- Sample recording / RAM capture / pad triggering / MIDI sequencer workflows.
- Full modular drag-and-drop patchbay.
- Windows / Linux builds (keep DSP portable C++20, but ship/validate macOS first).
- Intel (`x86_64`) optimization & notarized public installer distribution (evaluate separately after native `arm64` milestone).
- AUv3 or AAX formats (evaluate post-v1.0).
- Exact hardware clone marketing claims without measured side-by-side hardware verification.
