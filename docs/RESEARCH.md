# CRATEWARMER — Technical Research & Sources

> **Methodology:** Every technical claim is tagged as:
> - **[Verified]** — Confirmed in official manuals, manufacturer documentation, datasheets, service docs, or authoritative engineering papers.
> - **[Secondary / To Verify]** — Widely reported across reputable restoration/technical sites or open-source reverse-engineering docs; should be cross-checked directly against schematic PDFs before claiming exactness.
> - **[Assumption / Approximation]** — Design choice or modeling simplification where exact hardware specs/ROMs are unavailable.
>
> *Note: Web research returned Google Search redirect links for several sources; canonical domains and document titles are recorded verbatim below alongside key direct URLs verified in search results.*

---

## 1. E-mu SP-1200 (1987)

### Verified & Documented Characteristics

| Parameter | Finding | Confidence |
| --- | --- | --- |
| Master Sample Rate | **26,040 Hz** (commonly rounded to 26.04 kHz; SP-12 was ~27.5 kHz) | **[Verified]** |
| Resolution & Encoding | **12-bit linear PCM** | **[Verified]** |
| Nyquist Frequency | `~13.02 kHz` (`26,040 / 2`) | **[Verified / Derived]** |
| Analog Filter IC | **SSM2044** (4-pole, 24 dB/oct low-pass VCF designed by Dave Rossum / Solid State Micro Technology; modern reissue SSI2144) | **[Verified]** |
| Individual Output Routing | Plugging into an individual jack removes that voice from the main mix bus | **[Verified]** |
| Output 1 & 2 Filtering | Dynamic low-pass analog filtering (SSM2044) swept over time | **[Verified]** |
| Output 3–6 Filtering | Fixed/static low-pass analog filtering (progressively differing cutoffs reported across channels) | **[Verified topology; exact cutoffs To Verify]** |
| Output 7–8 Filtering | Completely **unfiltered** direct DAC/S&H outputs | **[Verified]** |
| Pitch / Tuning Mechanism | Drop-sample / repeat-sample address-increment logic (e.g., 7-bit carry adder) rather than bandlimited interpolation; lowering pitch drastically increases audible foldover aliasing | **[Verified topology / Secondary implementation detail]** |
| DAC & SAR ICs | **AD7541** (12-bit multiplying DAC), **AM2504** (12-bit successive approximation register), **LF398** sample-and-hold stages | **[Secondary / To Verify against service manual PCB schematic]** |

### Gaps / Open Verification Items
- Exact `-3 dB` cutoff frequencies of fixed filters on **Outputs 3, 4, 5, and 6** across hardware revisions (need direct inspection of the E-mu SP-1200 Service Manual schematic PDF).
- Exact dynamic envelope timing curve and resonance calibration of the SSM2044 stages on Outputs 1 & 2.
- Exact tuning table step spacing and whether aliasing artifacts differ subtly between SP-1200 original vs. reissues.

### Primary & Technical Sources
- **GitHub Hardware/BOM/Schematic Repo (Live):** https://github.com/Lytrix/EMU-SP1200 — includes KiCad schematics (`sp1200.kicad_sch`, `sp1200.kicad_pcb`, `sp1200.sch`), `BOM E-MU SP-1200.xlsx`, high-res PCB photos (`mainboards2R3599-4`, `mainboardsc3599`, `panelboards2*`), `BIN files/`, `Plan/SP1200_Signal_Definitions.md` (full bus/signal definitions including `+DAC0..11`, `+CNLSH0..7`, `+CNLO0..1`, `GAIN1/2`), and `service manuals/` (`SP12_Service_Manual.pdf`, `e-mu-sp-1200-service-manual_compressed.pdf`, `sp1200_manual.pdf`).
- **Internet Archive (Service Manual PDF):** https://archive.org/details/emu-sp-1200-service-manual-1987
- **ManualsLib:** https://www.manualslib.com/manual/1378277/E-Mu-Sp1200.html
- **SynthXL:** https://www.synthxl.com/
- Sound On Sound (`soundonsound.com`) — SP-1200 / Dave Rossum retrospective & filter routing coverage.
- Rossum Electro-Music (`rossum-electro.com`) — SSM2044 / SSI2144 historical/technical notes.
- Inphonik (`inphonik.com`, *RX1200* technical notes) — reference emulation approach (for comparative study only; do not copy).
- *Note:* `Lytrix/EMU-SP1200` README also cites `DM2503` SAR ADC, `LTC7541A`/`AD7541` 12-bit multiplying DAC, and `74HCT504` audio latch. The previously referenced `SirKrisBo/SP12---SirKrisBo` repo returned 404 via GitHub API (likely renamed/removed).

---

## 2. Akai MPC60 (1988, designed by Roger Linn)

### Verified & Documented Characteristics

| Parameter | Finding | Confidence |
| --- | --- | --- |
| Sampling Rate | **40 kHz** (fixed) | **[Verified]** |
| Frequency Response | **20 Hz – 18 kHz** | **[Verified]** |
| Storage Data Format | **Proprietary 12-bit non-linear companding format** (NOT linear 12-bit — Roger Linn explicitly confirms this in official docs!) | **[Verified]** |
| Conversion Hardware | **16-bit** A/D (`Burr-Brown PCM77P`) and **16-bit** D/A (`Burr-Brown PCM54HP`) | **[Verified via Service Docs / Polynominal]** |
| Reconstruction / Anti-Alias Filters | Custom LC low-pass filter modules (`258BLR-5326N`, 18 kHz) on Voice/DAC board | **[Verified via Service Docs]** |
| Qualitative Advantage | Non-linear companding gives quiet passages lower quantization noise than standard linear 12-bit while preserving punchy 12-bit dynamic texture on loud signals | **[Verified]** |

### Conflicting Claims Flagged
- **Important Contradiction Caught:** Some third-party blogs and plugin reviews incorrectly describe the MPC60 as "true 12-bit linear." Official **Roger Linn Design** documentation and the **Akai MPC60 Operator's Manual** directly contradict this and state **proprietary 12-bit non-linear format** at 40 kHz using 16-bit conversion stages. CRATEWARMER follows the primary documentation.

### Gaps / Open Verification Items
- **Exact bit-level companding law** (exact exponent/mantissa bit split, thresholds, and rounding/expansion table) is proprietary and **not yet confirmed** from primary ROM/firmware disassembly or measured hardware sweeps. Must be modeled as a transparent, documented approximation (`IMPC60CompanderCurve`) until verified.
- Exact phase/passband ripple specification of the `258BLR-5326N` 18 kHz LC filters.
- Exact output op-amp headroom / clipping behavior and voice summing gain staging.

### Primary & Technical Sources
- **MAME Hardware Driver (`BSD-3-Clause`):**
  - https://github.com/mamedev/mame/blob/master/src/mame/akai/mpc60.cpp — documents `80186 @ 10 MHz`, `NEC uPD78C11` panel CPU, custom **`L4003`** sound DSP.
  - https://github.com/mamedev/mame/blob/master/src/devices/sound/l4003.cpp — verifies exact **`35.84 MHz / 896 = 40.0 kHz`** sample clock, `4.12` fixed-point pitch accumulator (`0x1000 = 40.0 kHz`), 10 outputs (8 individual + stereo pair), and includes a **decompile of Akai MPC3000 firmware's MPC60 playback filter** (1st-order IIR filter + scaling: state coeff `0x9e227 / 2^20 = 0.617713`, `fc_pole = 3,066.8 Hz` at 40 kHz, zero `z0 = -0.0686`, `* 19 / 16` with clamp):
    - Computed response @ 40 kHz: `20 Hz: +1.48 dB`, `1 kHz: +1.04 dB`, `2 kHz: -0.05 dB`, `4 kHz: -2.80 dB`, `8 kHz: -7.25 dB`, `12 kHz: -10.08 dB`, `18 kHz: -12.11 dB`.
    - *[Strongly Supported Inference]*: Because `fc_pole ≈ 3.07 kHz` closely matches `50 µs` (`3.18 kHz`) pre/de-emphasis while hardware specs promise flat `20 Hz–18 kHz`, pairing complementary pre-emphasis before quantization with this de-emphasis after preserves flat tonal balance while lowering high-frequency quantization noise and giving authentic HF transient crunch when pushed!
- **Community Dev Tools:** https://github.com/gzproduction95-a11y/mpc60-dev-tools
- **Internet Archive (Service Manual PDF):** https://archive.org/details/akai-mpc60-service-manual
- **Elektrotanya (Service Manual / EXM003 PDF):** https://elektrotanya.com/akai_mpc60_exm003.pdf/download.html
- **SynthXL:** https://www.synthxl.com/akai-mpc-60/
- Roger Linn Design official statement (`rogerlinndesign.com` / mirrored FAQ): *"Sounds are sampled in a proprietary 12-bit non-linear format at a sampling rate of 40kHz..."*
- Texas Instruments / Burr-Brown datasheet references (`ti.com`, PCM54 / PCM56 / PCM77 family R-2R conversion specs).
- Polynominal (`polynominal.com`, Akai MPC60 technical specifications & `PCM77P` / `PCM54HP` / `258BLR-5326N` service references).

---

## 3. Akai S950 (1988)

### Verified & Documented Characteristics

| Parameter | Finding | Confidence |
| --- | --- | --- |
| Resolution | **12-bit** audio storage with **16-bit** internal processing | **[Verified]** |
| Sampling Frequency | Variable: **7.5 kHz to 48 kHz** | **[Verified]** |
| Audio Bandwidth | Variable up to **19.2 kHz** (tracks sampling rate, ~`0.40 × Fs`, e.g., `19.2 kHz @ 48 kHz`, `3 kHz @ 7.5 kHz`) | **[Verified]** |
| Anti-Aliasing & Reconstruction Filter | **6th-order (36 dB/octave) Butterworth** switched-capacitor low-pass filter (**National Semiconductor `MF6CN-50`**, 50:1 clock-to-cutoff ratio) | **[Verified]** |
| Filter Tracking | Filter cutoff dynamically tracks the variable sample-rate clock via internal timer/divider circuitry (e.g., 8253) | **[Verified topology / Secondary timer detail]** |
| DAC IC | Reported as Burr-Brown **PCM54HP** (16-bit DAC configured in 12-bit duty) | **[Secondary / To Verify directly on schematic]** |
| ADC IC | Confirm exact part number directly on S950 service manual Voice/ADC board schematic | **[To Verify]** |
| Playback Behavior | Sample-and-hold style playback without modern bandlimited sinc interpolation | **[Secondary / To Verify]** |

### Gaps / Open Verification Items
- Confirm exact ADC chip and input preamp op-amp stage on the official `akai_s950_sm.pdf` schematic (Elektrotanya / SynthXL).
- Verify exact clock-divider ratio and edge cases of `MF6CN-50` cutoff frequency vs. displayed Bandwidth/Sample Rate values (especially behavior at lowest and highest rates).
- Quantify hardware input overload soft-clip curve (famous "hot S950 input" character).

### Primary & Technical Sources
- **MF6-50 / MF6CN-50 Verified Datasheet Specs (`digikey.com`, `alldatasheet.com`):** Maximally-flat **6th-order Butterworth** switched-capacitor LPF, exact `f_CLK : f_c = 50 : 1` (`f_c = f_CLK / 50`), `-36 dB/octave` (`-120 dB/decade`) stopband slope, `0.1 Hz – 20 kHz` cutoff range, DC gain `1 V/V`. Exact analytical pole Qs: `Q1 = 0.517638`, `Q2 = 0.707107`, `Q3 = 1.931852`.
- **MAME Hardware Driver (`BSD-3-Clause`):** https://github.com/mamedev/mame/blob/master/src/mame/akai/s900.cpp — confirms **S900/S950** architecture: `16 MHz` XTAL, **8 independent 12-bit R-2R two's-complement DACs** + `ADC12`, `2× uPD71071` DMA, **`3× PIT8254` sample-rate timers (`clk/2 = 8 MHz`)**, **`3× PIT8253` filter-clock timers (`clk/4 = 4 MHz`)**, and **`9× MF6-50`** switched-capacitor filters (1 input + 8 outputs).
- **GitHub Firmware & Tools:**
  - https://github.com/nkrypth/madlabz-os-s900-s950 (custom OS / ROM images)
  - https://github.com/dxzl/akai-s950 (RS232/MIDI WAV transfer tools)
  - https://github.com/bjornlustic/s950-web-editor (web editor)
- **Internet Archive (Owner's Manual PDF):** https://archive.org/details/synthmanual-akai-S950ownersmanual
- **ManualsLib (Service Manual):** https://www.manualslib.com/manual/910073/Akai-S950.html
- **Elektrotanya:** `https://elektrotanya.com` (`akai_s950_sm.pdf`)
- **SynthXL:** https://www.synthxl.com/
- National Semiconductor / Analog Devices switched-capacitor filter references (`MF6CN-50` 6th-order Butterworth, 50:1 clock ratio; compare `LTC1064` at `analog.com`).
- Inphonik (`inphonik.com`, *RX950* signal-path notes: pre-filter → AD → DA → 6th-order Butterworth post-filter, bandwidth/sample-rate mapping).

---

## 4. Analog DSP & Virtual Analog References

| Topic | Source | Relevance to CRATEWARMER |
| --- | --- | --- |
| **Virtual Analog Filters (TPT / ZDF)** | Vadim Zavalishin, *The Art of VA Filter Design* (Rev 2.1.2): https://www.discodsp.net/VAFilterDesign_2.1.2.pdf | Core topology for **SSM2044 4-pole**, **S950 6th-order Butterworth**, and **Tone EQ/HPF/LPF** — click-free, zero-delay feedback under modulation |
| **Companion Math Material** | Vadim Zavalishin GitHub: https://github.com/vadim-za/math-intuition-book | Supporting intuition for filter stability & bilinear/TPT transforms |
| **Analog Tape Hysteresis** | Jatin Chowdhury, *"Real-Time Physical Modelling for Analog Tape Machines"*, **DAFx-19** (Birmingham, UK; Stanford CCRMA / CHOWTapeModel) | Basis for **Module 01 (Tape)** Jiles-Atherton hysteresis loop, RK2/RK4/NR4/NR8 solvers, bias & speed interaction |
| **Hardware-Style Companding / Jitter** | TAL-Sampler / TAL-DAC design notes (`tal-software.com`) | Comparative reference for clock jitter, hiss, and non-linear DAC modeling concepts |

---

## 5. Framework, Build System, Formats & Licensing

### JUCE 8
- **Minimum CMake:** `3.22` (verified via official JUCE 8 GitHub repo).
- **Minimum C++ Standard:** `C++17` (CRATEWARMER targets **`C++20`**).
- **Minimum Xcode Toolchain:** `Xcode 12.4` officially listed by JUCE 8; this machine now has **Xcode `16.2` (Apple clang `16.0.0`, `MacOSX15.2.sdk`)** active.
- **macOS Architecture:** Native `arm64` Apple Silicon and Universal Binary (`arm64;x86_64`) fully supported via `CMAKE_OSX_ARCHITECTURES`.
- **Linker Caveat (Xcode 15+):** If targeting older macOS deployment targets (e.g., `10.13`), `-Wl,-ld_classic` may be required; for Apple Silicon-first macOS 12+/13+ targets this is typically unnecessary.
- **JUCE 8 Licensing:** Dual-licensed (**GPLv3** or paid **Commercial License** tiered by revenue/funding). **Do not ship closed-source commercial builds under GPLv3.** Final decision deferred to project owner.

### CMake 4.x Compatibility
- **Installed Version:** `CMake 4.5.2`.
- **Breaking Change:** CMake 4.0 completely **removed** compatibility with `cmake_minimum_required < 3.5`.
- **Mitigation:** Always write `cmake_minimum_required(VERSION 3.22...3.31)` (or higher upper bound) in project files. If any pinned third-party dependency triggers the `< 3.5` error, pass `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` at configure time or upgrade the dependency.

### VST3 SDK (Licensing Update!)
- **Steinberg VST 3.8 SDK (October 2025):** Transitioned from legacy GPLv3/proprietary dual-licensing to the permissive **MIT License** (`steinberg.net`).
- **Impact:** No Steinberg proprietary licensing agreement required to build/distribute VST3 plugins commercially; only copyright/MIT license notice retention is required. Compatible with both proprietary and GPLv3 builds (note: JUCE's own license still governs JUCE usage).

### Audio Unit (AUv2) & Ableton Live 12 Validation
- **Ableton Live 12 on Apple Silicon** runs natively as `arm64` and **requires** `arm64` or Universal Binary plugins (Intel-only plugins do not appear natively without Rosetta).
- Live 12 supports **VST3**, **AUv2**, and **AUv3** on macOS.
- **`auval`** (`/usr/bin/auval`): Built into macOS; AUv2 must pass validation to appear cleanly in AU hosts.
- **`pluginval`** (Tracktion, open-source universal macOS binary): Industry-standard validator; target `--strictness-level 5` for phase gates and `8–10` pre-release. Under the hood on macOS, `pluginval` also invokes `auval` for AU targets.
- **System Plug-In Paths:** `/Library/Audio/Plug-Ins/VST3/` and `/Library/Audio/Plug-Ins/Components/` (or user-level equivalents). Hold `Option` + click **Rescan** in Live 12 Settings → Plug-Ins to force full cache rebuild after updates.

---

## 6. Research Action Items Before Phase 2

1. Obtain and place local PDF copies (user-provided, do not commit copyrighted PDFs) in `references/manuals/` for:
   - E-mu SP-1200 Service Manual (verify fixed filter cutoffs on Outputs 3–6 and DAC/SAR part numbers).
   - Akai MPC60 Service Manual (verify Voice board `258BLR-5326N` circuit and DAC/compander hardware interface).
   - Akai S950 Service Manual (verify ADC IC, PCM54HP DAC confirmation, and `MF6CN-50` clock-divider ratio).
2. Decide if real hardware reference recordings will be added to `references/audio/hardware/` for objective A/B THD, aliasing, and frequency-response comparison.
