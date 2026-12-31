# CHONKBOX — DSP Specification

> **Status:** Architecture & Research-Backed Design Spec (Phase 0)
> **Principle:** Separate **verified hardware facts** from **design assumptions** and **creative approximations**. Never claim exact hardware emulation without measured hardware validation.

---

## 1. Signal Flow & Engine Architecture

### 1.1 Global Topology

```text
Input (Mono / Stereo)
  → Input Gain (smoothed)
  → [Pre-Processing Safety: Denormal Guard, Optional Input DC Block]
  → Curated 6-Module Chain (crossfaded order, per-module click-free bypass):
        Default ("Balanced Vintage"):
          TAPE → SAMPLER → SATURATION → TONE → DYNAMICS → MOVEMENT
  → Global Dry/Wet Mix (latency-compensated dry buffer)
  → Output Gain (smoothed)
  → [Post-Processing Safety: NaN/Inf Clamp, Soft Safety Guard optional/off by default]
  → Metering Tap (lock-free VU + Peak LEDs + GR)
  → Output (Mono / Stereo)
```

### 1.2 Curated Routing Configurations (v1.0)

Rather than a complex modular patchbay, v1.0 exposes a small curated set of musical routings (crossfaded smoothly on switch):

1. **Classic Console (Default — Balanced Vintage):** `Tape → Sampler → Saturation → Tone → Dynamics → Movement`
2. **Sampler First (Dirty Track-to-Tape):** `Sampler → Tape → Saturation → Tone → Dynamics → Movement`
3. **Warm Bus Glue:** `Tone → Dynamics → Tape → Saturation → Sampler → Movement`
4. **Analog Punch:** `Saturation → Dynamics → Tone → Tape → Sampler → Movement`
5. **Lo-Fi Tape Print:** `Sampler → Movement → Tape → Tone → Dynamics → Saturation`
6. **Clean Color (No Crunch):** `Tone → Tape → Saturation → Dynamics → Movement → Sampler` (typically with Sampler bypassed or subtle)

### 1.3 Real-Time Safety & Numerical Standards

- **Precision:** `double` internal state where precision matters (filters, phase accumulators, hysteresis ODEs, dynamics sidechain, biquads/TPT integrators); `float` audio buffer I/O.
- **No Allocations in `processBlock`:** All delay lines, oversampling buffers, scratch stereo buffers, and dry delay-compensation buffers pre-allocated in `prepareToPlay(sampleRate, maxBlockSize)`.
- **Parameter Smoothing:**
  - Gains / Mix / Drive / Bias / Filter Cutoffs: exponential one-pole or `juce::SmoothedValue` (5–20 ms ramp, or 25–50 ms for delay/pitch-sensitive parameters like Wow/Flutter/Sample Rate).
  - Discrete mode switches (`Sampler Model`, `Tape Personality`, `Saturation Type`, `Routing`): short equal-power crossfade (10 ms) between old/new outputs or quick fade-dip where state resets are unavoidable.
- **Latency Management:**
  - Base mode (`1×` oversampling): **0 samples latency**.
  - Optional `2×` / `4×` minimum-phase or linear-phase oversampling (user-selectable in Settings): dry path runs through a matching fixed integer delay line so Global Dry/Wet never combs, and exact latency is reported to the host via `setLatencySamples()`.
- **Oversampling Scope:** Apply oversampling primarily around nonlinear continuous modules (**Tape** hysteresis and **Saturation** waveshaping). **Do not** oversample the **Sampler** engine in a way that removes its intentional zero-order-hold / aliasing character! (An optional high-rate carrier for anti-aliased ZOH reconstruction or analog filter stability can run internally *around* the discrete sampler clock without destroying deliberate foldover.)
- **Stability:** `NaN`/`Inf` guard per module output (`if (!std::isfinite(x)) x = 0.0f;`), feedback state clamping, and `ScopedNoDenormals` at `processBlock` entry.

---

## 2. Module 02 — SAMPLER (Three Distinct Architectures)

> **Hard Requirement (`AGENTS.md` §4):** Each sampler engine MUST be implemented as its own distinct DSP class based on researched hardware characteristics — **never** as three presets of one generic bitcrusher.

| Characteristic | Engine A: E-mu SP-1200 | Engine B: Akai MPC60 | Engine C: Akai S950 |
| --- | --- | --- | --- |
| **Native Rate** | `26.04 kHz` fixed (26,040 Hz) *[Verified]* | `40.0 kHz` fixed *[Verified]* | Variable `7.5 kHz – 48.0 kHz` *[Verified]* |
| **Nominal Bandwidth** | ~`13.02 kHz` Nyquist (no steep anti-alias brickwall on unfiltered outs) *[Verified/Derived]* | `20 Hz – 18 kHz` *[Verified]* | Up to `19.2 kHz` (scales with Fs) *[Verified]* |
| **Storage Encoding** | **12-bit linear PCM** *[Verified]* | **12-bit non-linear companding** (from 16-bit A/D) *[Verified]* | **12-bit linear** (16-bit internal processing) *[Verified]* |
| **Converter ICs** | `DM2503`/`AM2504` SAR ADC, `LTC7541A`/`AD7541` 12-bit multiplying DAC, `LF398` S/H, `TL084` buffers/filters *[Verified via `Lytrix/EMU-SP1200` KiCad/BOM]* | Burr-Brown `PCM77P` (16-bit ADC) / `PCM54HP` (16-bit DAC) + custom **`L4003`** DSP (`35.84 MHz / 896 = 40.0 kHz`) *[Verified via Service Docs & MAME]* | `ADC12` + **8× independent 12-bit R-2R two's-complement DACs** *[Verified via MAME `s900.cpp`]*; confirm exact IC PN on schematic |
| **Filter Architecture** | Output-dependent: Ch 1–2 dynamic `SSM2044` (4-pole 24 dB/oct, ~5 ms attack/decay env), Ch 3–6 static `TL084` active LPFs, Ch 7–8 unfiltered *[Verified topology]* | Steep fixed ~18 kHz LC filters (`258BLR-5326N`) + `L4003`-style 1st-order de-emphasis (`fc ≈ 3.07 kHz`, paired with pre-emphasis for flat `20 Hz–18 kHz`) *[MAME + Inference]* | **9× `MF6-50`** (`fc = fCLK / 50`) clock-tracking **6th-order (36 dB/oct) Butterworth** switched-capacitor LPFs (1 input + 8 outputs) driven by `3× PIT8253` *[Verified via MAME & MF6 Datasheet]* |
| **Pitch / Clock Behavior** | Drop-sample / repeat-word address increment (severe raw aliasing on pitch-down) *[Verified]* | Fixed-clock 40 kHz architecture; controlled pitch resampling artifacts *[Verified/Partial]* | Variable sample-rate clock; sample-and-hold playback without modern sinc interpolation *[Verified/Secondary]* |
| **Sonic Signature** | Punchy, gritty, raw upper-mid aliasing, warm SSM2044 low-pass roll-off | Clean low-level noise floor vs linear 12-bit, punchy compressed transient weight, 18 kHz sheen | Tight, clean-to-dark variable bandwidth; steep buttery Butterworth roll-off that tames harshness |

### 2.1 Engine A: `SP1200Engine`

**Verified Hardware Anchors:**
- 26,040 Hz fixed master clock, 12-bit linear PCM (`[-2048, 2047]`).
- SSM2044 4-pole (24 dB/oct) resonant low-pass VCF on Outputs 1–2 (dynamic envelope-modulated); static low-pass filtering on Outputs 3–6; completely unfiltered raw sample-and-hold output on Outputs 7–8.
- Address-skip / word-repeat pitch behavior (no bandlimited interpolation) producing pronounced foldover aliasing.

**DSP Pipeline:**
1. **Input Pre-Conditioning (`[Approximation]`):** Subtle input op-amp headroom saturation (soft knee tied to input level/drive) + gentle DC block.
2. **Optional Pre-Filter (`[Approximation]`):** Light input anti-aliasing control (scalable via `ALIAS` — open by default for authentic raw crunch, or stricter for subtle Balanced Vintage).
3. **26.04 kHz Asynchronous Sample-and-Hold + Pitch/Clock Accumulator:**
   - Phase accumulator clocked at `26040 Hz * pitchFactor` (where `pitchFactor` is mapped from continuous `SAMPLE RATE` / `ALIAS` control or snapped to nominal 26.04 kHz).
   - Zero-order hold (ZOH) output between clock ticks to preserve stepped transient energy.
   - Optional **clock jitter** injected from Movement module if enabled.
4. **12-bit Linear Quantizer:**
   - Symmetric mid-tread / mid-rise selectable (`Classic`: truncation/mid-tread behavior; `Ragged`: rounding + subtle LSB bias/INL approximation for AD7541 ladder character `[Creative Approximation]`).
   - Hard clip rails at ±1.0 FS (emulating fixed-point 12-bit integer wrap/clamp — clamping by default for musicality, optional subtle rail saturation).
5. **Output Reconstruction Bank (Selectable Voice Filter Mode):**
   - **Out 1–2 (Dynamic SSM2044):** TPT/ZDF 4-pole (24 dB/oct) low-pass filter (per Zavalishin's Topology-Preserving Transform) with mild internal OTA tanh saturation between stages `[Approximation]`, modulated by a fast envelope follower so transients open the filter and tails darken naturally.
   - **Out 3–6 (Static LPF):** 4-pole or 2-pole fixed low-pass stages with graduated cutoffs (`[Assumption — exact R/C component cutoffs to be verified from service schematic PDF]`). Placeholder musical voicing targets: ~3.5 kHz, 5.5 kHz, 7.5 kHz, 10 kHz — **marked provisional pending schematic verification**.
   - **Out 7–8 (Unfiltered):** Bypasses reconstruction LPF; keeps raw ZOH step artifacts and aliasing intact (optional >18 kHz safety roll-off only to prevent supersonic garbage).
6. **`RECON` Control:** Blends between raw ZOH / unfiltered edge and smoothed analog reconstruction filter response.

### 2.2 Engine B: `MPC60Engine`

**Verified Hardware Anchors:**
- 40 kHz fixed sampling rate, `20 Hz – 18 kHz` frequency response.
- **12-bit non-linear companding format** (Roger Linn / Akai proprietary scheme) interfacing with 16-bit A/D (`PCM77P`) and 16-bit D/A (`PCM54HP`) converters.
- Steep ~18 kHz LC anti-aliasing and reconstruction filters (`258BLR-5326N`).

**Critical Verification Note:**
The **exact bit-for-bit lookup/companding table** used in the MPC60 firmware/hardware ROM is **not verified** in public primary sources obtained so far (see [RESEARCH.md](file:///Users/bcampbellcraven/Development/CHONKBOX/docs/RESEARCH.md) §2.2). We MUST NOT claim exact bit-identical Akai companding without either schematic/ROM verification or measured hardware transfer sweeps.

**DSP Pipeline:**
1. **Input Pre-Filter (`18 kHz` LC Model):** High-order elliptic/Chebyshev-inspired passive LC anti-alias roll-off (gentle passband ripple < 0.2 dB optional, steep stopband > 18 kHz; `[Approximation of 258BLR-5326N]` pending measured response).
2. **Pre-Emphasis Stage (`[Verified Pole / Inferred Complement]`):** Complementary 1st-order high-frequency pre-emphasis (~`3.07 kHz` corner, inverse of the `L4003` pole observed in MAME's MPC3000 firmware decompile: `a = 0x9e227 / 2^20`, `z0 = -0.0686`) so clean signals stay flat `20 Hz–18 kHz` while high-frequency transients excite the quantizer like vintage pre-emphasized hardware. Adjustable via `RECON` (allows full flat-compensated mode, pure vintage warmth, or dry).
3. **Input Headroom & Soft Saturation (`[Approximation]`):** Subtle Burr-Brown input stage clipping behavior when driven hot.
4. **40 kHz Sample Clock Engine:** Phase-accumulator sampler running at `40000 Hz` default (`35.84 MHz / 896`, variable via `SAMPLE RATE` / `ALIAS` for creative stretch).
5. **12-Bit Non-Linear Compander (`[Transparent Approximation]`):**
   - Implement a **floating-point / segmented exponent+mantissa companding quantizer** (e.g., 3-bit exponent/range + 8-bit signed mantissa + sign = 12 bits, modeled cleanly to map 16-bit input dynamic range into 12-bit non-linear steps).
   - Design behavior to match verified *qualitative* hardware properties: finer quantization steps at low amplitudes (lower perceived noise floor than linear 12-bit), coarser steps at high amplitudes (punchy dynamic texture on drum transients).
   - Provide a **pluggable transfer curve interface** (`IMPC60CompanderCurve`) so if measured hardware transfer data or verified ROM mapping becomes available later, it drops in without touching engine architecture.
   - Keep `Classic` (non-linear segmented compander) as default, with alternate quantization flavors (e.g., `Linear 12`, `Dithered`, `Hard Clip`) clearly labeled.
6. **`L4003` De-Emphasis & Output Reconstruction Filter:**
   - First-order IIR de-emphasis matching MAME `l4003.cpp` pole/zero response (`fc_pole ≈ 3,066.8 Hz` at `40 kHz`; scaled appropriately across host sample rates using bilinear/TPT mapping or native 40 kHz domain processing).
   - Optional subtle `PCM54HP` zero-crossing / R-2R glitch / INL nuance `[Creative Approximation — very subtle, off or scaled with RECON/DRIVE]`.
   - Matching ~18 kHz passive LC-inspired reconstruction filter scaled cleanly by `RECON`.

### 2.3 Engine C: `S950Engine`

**Verified Hardware Anchors:**
- 12-bit linear storage with 16-bit internal processing.
- Variable sampling frequency `7.5 kHz – 48.0 kHz` (nominal max audio bandwidth `19.2 kHz`, i.e., `fc ≈ 0.40 * Fs` relationship observed across S950 architecture/documentation).
- Dedicated **6th-order (36 dB/oct) Butterworth** switched-capacitor low-pass filter (`MF6CN-50`, 50:1 clock-to-cutoff ratio) tracking the sampling rate for both anti-aliasing and reconstruction.
- Sample-and-hold playback behavior (no heavy modern sinc interpolation).

**DSP Pipeline:**
1. **Input Pre-Gain / Headroom Clip (`[Approximation]`):** Classic Akai hot-input drive behavior (smooth asymmetric soft-clip transitioning into tight clipping when pushed hard — beloved by hip-hop producers sampling loud into S950 inputs).
2. **Pre-ADC 6th-Order Butterworth Filter (Tracking):**
   - Implemented as **3 cascaded 2nd-order TPT/SVF or biquad Butterworth sections** (`Q1 = 0.517638`, `Q2 = 0.707107`, `Q3 = 1.931852` — exact analytical 6th-order Butterworth pole pairs).
   - Cutoff `fc` tracks the active sampling rate/bandwidth parameter (`fc ≈ 0.40 * Fs`, adjustable via `RECON` / `ALIAS` to allow slight under- or over-filtering for creative grit vs. clean darkness).
   - Use TPT/ZDF structure so continuous automation of `SAMPLE RATE` / bandwidth is **guaranteed stable and click-free**!
3. **Variable-Rate Sampler Clock (`7.5 kHz – 48 kHz`):**
   - Continuous sample-and-hold resampling via fractional phase accumulator.
   - `12-bit linear` quantization (symmetric mid-tread / mid-rise options, subtle optional TPDF dither at LSB for clean mode).
4. **Post-DAC 6th-Order Butterworth Filter (Tracking):**
   - Matched 3-stage TPT Butterworth LPF smoothing stepped DAC output.
   - **`[Creative Approximation]`**: Very subtle switched-capacitor clock-ratio residual / high-frequency shelf warmth only if `RECON` / `NOISE` engaged — never harsh whine by default.
   - Note: Verify sample-rate Nyquist safety when `fc` approaches `0.49 * hostSampleRate` (clamp `fc <= 0.45 * hostSampleRate` to prevent filter instability at low host rates like 44.1 kHz).

---

## 3. Module 01 — TAPE

**Design Basis:** Informed by Jatin Chowdhury's *Real-Time Physical Modelling for Analog Tape Machines* (DAFx-19, Jiles-Atherton hysteresis model) and classical analog tape physics (gap loss, spacing loss, head bump, bias linearization, magnetic saturation).

### Architecture
1. **Pre-Emphasis EQ:** Gentle speed-dependent HF boost / LF contour (`NAB` / `CCIR`-inspired `[Approximation]`) feeding into the tape nonlinearity.
2. **Head Bump (Low Emphasis):** Smooth resonant low-frequency peak (~40–100 Hz, shifting downward at slower speeds: `7.5 ips` lower/fuller bump, `15 ips` classic punch, `30 ips` tighter sub/extended top). Controlled by `LOW EMPH`.
3. **Magnetic Hysteresis Core (Oversampled):**
   - Stateful Jiles-Atherton-inspired hysteresis ODE (or efficient NR4/RK4 solver, evaluated for CPU cost on M2 Pro; fallback fast stateful hysteresis approximation if needed while preserving authentic loop memory and bias interaction).
   - **`BIAS`:** Scales high-frequency bias linearization (low bias = hotter odd harmonics/grit; optimal bias = smooth, warm, low distortion; high bias = gentle compression + darker HF).
   - **`DRIVE`:** Input flux drive into the hysteresis curve with auto-gain compensation option so auditioning stays loudness-neutral.
   - **`HARMONICS`:** Fine balance of asymmetry (even 2nd harmonic bias offset) and saturation knee.
4. **Tape Compression (Program-Dependent Soft Knee):** Coupled flux-saturation + subtle slow/medium opto-like envelope leveling representing natural magnetic tape dynamic density (`TAPE COMP` parameter).
5. **High-Frequency Loss & De-Emphasis:**
   - Speed-dependent head-gap / spacing HF roll-off (`7.5 ips` warm/dark, `15 ips` balanced, `30 ips` airy).
   - Complementary de-emphasis restoring overall flat tonal balance in Balanced Vintage mode; offset by `HIGH EMPH`.
6. **Parallel Tape Mix:** `TAPE MIX` (`0–100%`, phase-aligned with internal oversampling).

### Three Initial Personalities
| Personality | Voicing Goal | Default Tendency |
| --- | --- | --- |
| **Studio Tape** | Wide-band 1/2" / 2" mastering feel | Tight 15/30 ips balance, optimal bias, subtle 2nd/3rd harmonics, gentle glue |
| **Vintage Tape** | Warm 1970s 15 ips multitrack (Default Balanced Vintage) | Rich head bump, buttery HF softening, smooth hysteresis rounding |
| **Saturated Tape** | Driven cassette / over-biased hot reel | Stronger flux compression, bolder harmonic density, pronounced low-mid weight |

---

## 4. Module 03 — SATURATION

Four distinct, oversampled (when enabled) harmonic circuit models — not one shared `tanh`:

1. **Tube:** Asymmetric soft-clipping waveshaper (triode-inspired curve with gentle even 2nd-harmonic dominance + subtle dynamic bias shift / grid-conduction sag `[Approximation]`). Warm, open, lush.
2. **Transformer:** Low-frequency-dependent iron-core hysteresis/saturation model (LF saturates earlier than HF, adding weight/girth to kicks and bass without harsh fizz; odd-harmonic dominant at low frequencies).
3. **Transistor:** Harder, faster discrete solid-state / Class-A/B push-pull curve with tighter knee, crisp upper-mid edge, and punchy transient grip.
4. **Console:** Subtle vintage channel-strip summing saturation combining very gentle input transformer warmth + op-amp soft knee; excels at clean glue and harmonic lift with minimal audible distortion.

**Controls:** `DRIVE`, `CHARACTER` (shifts knee/bias/LF-sensitivity depending on model), `EVEN` (asymmetry control with DC blocker), `ODD` (symmetric drive/clip shaping), `MIX` (parallel blend). Always followed by a gentle DC-blocking filter (~5–15 Hz, 1-pole) when asymmetry is non-zero.

---

## 5. Module 04 — TONE

- **Topology:** Clean, zero-latency TPT/ZDF filters and shelves (no ringing instability under automation).
- **Pre/Post Placement:** Switchable `PRE`, `POST`, or `SPLIT` (e.g., HPF/LPF pre-coloration, EQ post-coloration — huge for sculpting what hits Tape/Sampler/Saturation).
- **HPF & LPF:** 12 dB/oct (2-pole) or gentle 6/18 dB/oct vintage slopes, `20 Hz – 20 kHz`.
- **Vintage EQ (`±12 dB`):**
  - `LOW`: Broad musical low-shelf / Pultec-inspired gentle emphasis curve (low-frequency weight without mud).
  - `MID`: Wide proportional-Q bell centered in the musical mid-range (frequency/voicing fixed or subtle tilt in v1.0).
  - `HIGH`: Smooth high-shelf with optional subtle passive-style softening roll-off (`HF Softening`).

---

## 6. Module 05 — DYNAMICS

- **Topology:** Musical VCA/Opto-hybrid glue compressor (`feed-forward` or `feedback` style blend controlled by `DENSITY`) + soft transient rounding stage.
- **Sidechain:** Stereo-linked RMS/peak blend detector with gentle internal ~80–120 Hz HPF option so sub-bass doesn't pump melodic loops awkwardly.
- **Controls:** `COMP` (threshold/ratio macro), `ATTACK` (ms), `RELEASE` (ms, with program-dependent release behavior), `DENSITY` (knee softness + gentle transient rounding / upward glue character), `MIX` (parallel New York compression blend).
- **Metering:** Real-time `GR` value (dB) sent lock-free to the amber analog-style GR arc meter.
- **Safety:** Zero-lookahead by default (0 samples latency); smooth gain-computer envelope to avoid zipper noise or pumping clicks.

---

## 7. Module 06 — MOVEMENT

- **Modulated Delay Line:** Pre-allocated fractional delay line (linear/cubic Hermite or Lagrange interpolation; cubic preferred for clean HF preservation) modulated by:
  - **Wow:** Low-rate sinusoidal + smoothed random LFO (`~0.2 – 1.5 Hz`).
  - **Flutter:** Higher-rate complex/modulated LFO (`~4 – 12 Hz`, multi-sine/band-limited random for non-robotic mechanical capstan irregularity).
  - **Drift:** Ultra-slow Brownian/perlin-like random walk (`< 0.1 Hz`) affecting pitch/speed slowly.
- **Clock Instability:** Feeds subtle jitter directly into Module 02 (Sampler clock accumulator) when active — plus mild sample-rate micro-wobble.
- **Noise:** Subtle vintage analog noise floor (pink-tilted tape hiss / subtle vinyl dust/crackle layer kept strictly tasteful and low-level, disabled at `0%`). Gate/follow option keeps noise silent or subtle when transport stops (configurable in Settings).
- **Stereo Width:** Subtle mid/side decorrelation & independent L/R modulation phase offset (scaled by `WIDTH`), maintaining strong mono compatibility.
- **Repeatable Randomization:** Deterministic `uint64_t` PRNG (`xoshiro256**` or `SplitMix64`) seeded from a user-controllable/storable integer seed, so offline renders and DAW bounces are 100% reproducible!

---

## 8. Global Macro Mapping Design (Initial Targets)

Exact curves to be tuned by ear in Phase 4, maintaining **Balanced Vintage** at default:

- **Texture (`WARM` ↔ `VINTAGE` ↔ `GRIT`):** Continuous morph interpolating tape bias/drive, sampler reconstruction/alias openness, saturation drive, and high-frequency softening.
- **Warmth:** Scales Tape Drive/Mix, Tube/Transformer low-order harmonics, and subtle HF softening.
- **Crunch:** Scales Sampler alias/quantization prominence, Transistor/Tape saturation, and drive.
- **Weight:** Scales Tape Head Bump, Transformer LF saturation, Tone Low emphasis, and Dynamics Density.
- **Movement:** Scales Wow, Flutter, Drift, and subtle Stereo Variation proportionally.
- **Tone:** Smooth tilt/voicing offset across Tone EQ & LPF.
