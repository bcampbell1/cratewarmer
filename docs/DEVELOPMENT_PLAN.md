# CRATEWARMER — Development Plan

> **Status:** Planning Document (Phase 0 Complete — Awaiting Approval for Phase 1)
> **Rule:** Never attempt to build the full product in one task. Every phase requires build, automated testing, manual review, and sign-off before advancing.

---

## Phase 0 — Environment, Research & Specification (Current — Complete)

- [x] Read permanent project instructions (`AGENTS.md`).
- [x] Inspect workspace directory and UI reference image.
- [x] Audit Mac hardware, macOS version, SDKs, compilers, build tools, DAWs, and disk space.
- [x] Research JUCE 8 architecture, CMake 4 compatibility, licensing shifts, and vintage sampler hardware.
- [x] Create `docs/PROJECT_SPEC.md`, `docs/DSP_SPEC.md`, `docs/DEVELOPMENT_PLAN.md`, `docs/RESEARCH.md`.
- [ ] **User Gate:** Resolve disk-space constraint, approve dependency installation, review specs and open questions.

---

## Pre-Phase 1 Prerequisites (Require Explicit User Approval)

Do **not** install software or change system settings until approved:

1. ~~**Free Disk Space:**~~ **Done** — `34 GiB` free on `/System/Volumes/Data` after Xcode 16.2 install.
2. ~~**Update Compiler / Xcode Toolchain:**~~ **Done** — Xcode `16.2` (`16C5032a`), Apple clang `16.0.0`, and `MacOSX15.2.sdk` active.
3. **Install / Vendor Dependencies:**
   - **JUCE 8** (pinned release tag via Git submodule or `external/JUCE` — kept inside `CRATEWARMER` directory).
   - **Catch2 v3** (pinned release tag for unit tests, via CMake `FetchContent` or vendored submodule).
   - **pluginval** (Tracktion's pre-built universal macOS validator, placed in tools dir or approved location).
   - Optional: **`ccache`** (speeds up C++ rebuilds dramatically).
4. **Git Hygiene:** Add `.gitignore` (ignoring `builds/`, `.DS_Store`, `*.user`, build caches) and commit Phase 0 docs as the initial repository baseline commit.

---

## Phase 1 — Foundation

**Goal:** Minimal, rock-solid JUCE 8 + CMake pass-through plugin compiling natively for Apple Silicon (`arm64`), validated in `auval`, `pluginval`, and **Ableton Live 12 Suite**.

### Tasks
- Create root `CMakeLists.txt` (`cmake_minimum_required(VERSION 3.22...3.31)`, `C++20`, `CMAKE_OSX_ARCHITECTURES "arm64"`, `CMAKE_POLICY_VERSION_MINIMUM` guard if needed for deps under CMake 4.5.2).
- Configure `CRATEWARMER` plugin target (`FORMATS VST3 AU Standalone`, `IS_SYNTH FALSE`, `NEEDS_MIDI_INPUT FALSE`).
- Implement clean separation: `src/dsp/` static library, `src/plugin/` JUCE processor & minimal APVTS (`inputGain`, `outputGain`, `mix`, `bypass`), `src/ui/` barebones functional test editor (just labeled `CRATEWARMER`, no tagline).
- Implement real-time safe pass-through with smoothed gain, dry/wet mix, denormal/NaN guards.
- Add `tests/unit/` (Catch2 v3 smoke + gain/mix/NaN/smoothing tests) and `tests/integration/` (processor lifecycle, SR/buffer switching, state serialization).

### Exit Criteria
- Clean `cmake` + `ninja` Release & Debug builds with zero warnings from project code.
- All unit & integration tests pass.
- Passes `auval -v aufx <CODE> <MANU>`.
- Passes `pluginval --strictness-level 5` for VST3 & AU.
- Loads, processes audio cleanly (no clicks, null-tests against dry at unity), automates, saves/recalls state in **Ableton Live 12 Suite** (`arm64`).
- Code review & Git commit.

---

## Phase 2 — Sampler Engines (Module 02)

**Goal:** Build and verify the three distinct vintage sampler DSP architectures in isolation before wiring them into the full chain.

### Tasks
- Build shared sampler utilities in `src/dsp/core/` (fractional clock accumulator, ZOH helper, TPT/ZDF 1-pole/SVF/4-pole filters, quantization modes, PRNG).
- Implement **`SP1200Engine`** (`26.04 kHz`, 12-bit linear, ZOH pitch/alias, SSM2044 dynamic TPT 4-pole LPF, fixed LPF bank, unfiltered bypass).
- Implement **`MPC60Engine`** (`40 kHz`, pluggable 12-bit non-linear companding curve interface, ~18 kHz LC-inspired pre/post filters).
- Implement **`S950Engine`** (variable `7.5–48 kHz`, 12-bit linear, tracking 6th-order Butterworth TPT pre/post filters, hot-input soft clipping).
- Build `SamplerModule` wrapper handling click-free model switching (10 ms crossfade) and clock-jitter injection hook.
- Create Python/Catch2 DSP measurement tests in `tests/audio/` (step response, THD, aliasing foldback spectra, frequency response plots verifying Butterworth -36 dB/oct, SSM2044 -24 dB/oct, MPC60 low-level SNR advantage vs linear 12-bit).
- Audition on real drum breaks, kicks, snares, bass, and melodic loops in `references/audio/dry/`.

### Exit Criteria
- Distinct spectral/THD/aliasing fingerprints verified mathematically for all three engines.
- Zero clicks during model switching and parameter automation across `44.1–192 kHz`.
- Audio quality review approved by user in Ableton Live 12.

---

## Phase 3 — Analog Processing Modules

**Goal:** Implement the remaining five independent DSP modules cleanly and incrementally (one module built, tested, and reviewed at a time).

### Sequence
1. **3A — Tone (Module 04):** TPT/ZDF HPF/LPF, vintage Low/Mid/High EQ, Pre/Post/Split placement.
2. **3B — Saturation (Module 03):** Tube, Transformer, Transistor, Console models, Even/Odd controls, DC blocking, optional oversampling wrapper (`1×` / `2×` / `4×`).
3. **3C — Tape (Module 01):** Pre/de-emphasis, speed-dependent head bump & gap loss, Jiles-Atherton-inspired hysteresis core (benchmark CPU on M2 Pro!), bias, tape compression, 3 personalities (`Studio`, `Vintage`, `Saturated`).
4. **3D — Dynamics (Module 05):** Soft glue compressor, transient rounding, sidechain HPF, parallel Mix, lock-free GR tap.
5. **3E — Movement (Module 06):** Cubic-interpolated modulated delay (Wow/Flutter/Drift), Movement→Sampler clock jitter bus, tasteful noise floor, stereo width, repeatable deterministic PRNG seed.

### Exit Criteria (Per Sub-Phase)
- Catch2 unit tests for frequency/harmonic/envelope behavior, NaN/Inf resilience, mono/stereo behavior, smoothing, and zero-allocation check.
- CPU profiling snapshot per module at `48 kHz / 128` samples (Debug & Release).
- Musical audition verifying both **subtle Balanced Vintage warmth** and **aggressive coloration**.

---

## Phase 4 — Engine Integration, Routing, Macros & Presets

**Goal:** Assemble all 6 modules into `CratewarmerEngine` with curated routing, macros, metering, A/B comparison, and preset management.

### Tasks
- Wire `CratewarmerEngine` with 6 curated click-free crossfaded routings.
- Implement latency-compensated global Dry/Wet mix (dynamically updated on oversampling toggle).
- Define full APVTS parameter tree with clean, stable parameter IDs (lock IDs before preset authoring to avoid breaking automation/sessions!).
- Tune macro mappings (`TEXTURE`, `WARMTH`, `CRUNCH`, `WEIGHT`, `MOVEMENT`, `TONE`) for Balanced Vintage default.
- Implement A/B state slots and preset save/load/duplicate/category filtering (XML/JSON).
- Author initial curated factory preset library covering all 8 categories (`Butter`, `Soul`, `Tape`, `SP Character`, `Dust`, `Boom Bap`, `Destroy`, `Clean Color`).
- Lock-free metering FIFOs for L/R VU meters (proper VU ballistics), peak LED bars, and GR meter.

### Exit Criteria
- Integration tests verifying routing crossfades, macro bounds, preset round-trips, session save/restore, and `pluginval --strictness-level 8`.
- End-to-end gain staging & loudness-neutrality checks across factory presets.

---

## Phase 5 — Hardware-Inspired Interface

**Goal:** Build the custom `CRATEWARMER` hardware GUI faithfully inspired by [chonkbox-interface-reference.png.png](file:///Users/bcampbellcraven/Development/CHONKBOX/references/images/chonkbox-interface-reference.png.png) while strictly honoring `AGENTS.md`.

### Tasks
- Ensure header displays **`CRATEWARMER`** uppercase with **NO tagline**.
- Build custom `CratewarmerLookAndFeel` (brushed charcoal/black chassis, amber arcs, ivory typography, tactile hardware rotary knobs, fasteners).
- Implement responsive/resizable window with crisp HiDPI/Retina rendering (vector paths and/or `@2x` cached panel textures for low CPU overhead).
- Implement custom micro-displays (Tape reels, Sampler amber LCD + waveform, Saturation tube glow, Tone EQ curve, Dynamics GR arc meter, Movement LFO display).
- Implement dual analog VU meters + vertical stereo LED meters driven by lock-free audio-thread taps at 30–60 Hz.
- Implement Preset Browser (prev/next, save, duplicate, category filter pills), A/B toggle, Routing selector, and Settings popover (Oversampling, UI scale, Seed lock).
- Audit GPU/CPU UI overhead in Ableton Live (must not starve audio thread).

### Exit Criteria
- Visual side-by-side review against mockup (confirming uppercase `CRATEWARMER`, no tagline, legible typography at all supported sizes).
- Parameter automation reflects smoothly in UI; dragging knobs produces zero audio clicks.
- UI open/close stress test passes under `pluginval` and Ableton Live 12.

---

## Phase 6 — Verification, Optimization & macOS Packaging

**Goal:** Release-readiness verification on Apple Silicon macOS.

### Tasks
- Full DSP measurement report comparing audio exports (`tests/audio/`).
- `auval` + `pluginval --strictness-level 10` on Release VST3 & AU.
- AddressSanitizer / UndefinedBehaviorSanitizer stress run on headless test suite.
- Instruments profiling (CPU, memory allocations inside audio callback = 0, dropouts under low buffer `32/64` samples in Ableton Live 12).
- Ableton Live 12 compatibility matrix (insert, send, master bus, freezing, flattening, offline bounce, project reload, multi-instance stress test).
- Evaluate Intel (`x86_64`) / Universal Binary compatibility, code signing, notarization, and commercial licensing decisions **only after explicit owner review**.

---

## Technical Risks & Mitigations

| Risk | Severity | Impact | Mitigation |
| --- | --- | --- | --- |
| Disk space (`34 GiB` free) | **LOW** | Adequate headroom now; still keep old build dirs pruned | Monitor `builds/` size periodically |
| ~~Apple clang 14.0.3 / no Xcode~~ | **RESOLVED** | Upgraded to Xcode `16.2` / Apple clang `16.0.0` / `MacOSX15.2.sdk` | Completed pre-Phase 1 |
| **CMake 4.5.2** breaking legacy `< 3.5` scripts | **MEDIUM** | Configure errors in older dependencies | Use `3.22...3.31+` ranges and test `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` only if third-party deps require it |
| **MPC60 exact companding curve unverified** | **MEDIUM** | Cannot guarantee bit-identical MPC60 quantization | Use transparent, documented segmented exponent/mantissa model behind `IMPC60CompanderCurve`; never claim exactness |
| **SP-1200 Ch 3–6 exact RC filter cutoffs unverified** | **MEDIUM** | Fixed filter voicings may differ slightly from physical units | Confirm against service manual PDF schematics in Phase 2; label provisional values clearly |
| **Tape hysteresis CPU cost** | **MEDIUM** | High CPU load on `4×` oversampling across multiple instances | Benchmark NR4/RK4 vs. optimized approximations on M2 Pro; offer quality toggle |
| **JUCE 8 commercial vs GPLv3 licensing** | **HIGH (Legal)** | Copyleft obligation if distributing closed-source | Defer distribution decision to project owner; do not publish binaries until resolved |
| **Dry/wet phase combing with oversampling** | **LOW–MEDIUM** | Hollow tone in parallel blends | Exact matched integer delay on dry path + accurate `setLatencySamples()` |
| **Clicks during live model/routing switches** | **MEDIUM** | Poor UX during auditioning/automation | Pre-allocated dual buffers + 10 ms equal-power crossfades |
| **Mockup branding mismatch** | **LOW** | Shipping wrong title or forbidden tagline | Enforce `CRATEWARMER` uppercase / zero tagline in Phase 1 & Phase 5 reviews |
