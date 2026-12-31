# CRATEWARMER — Project Instructions

## 1. PRODUCT IDENTITY

Product name: CRATEWARMER
Manufacturer: Crates
Brand styling: Always uppercase.

No tagline is currently assigned.
Do not invent, display or add a tagline
without explicit approval.

Product category:
Vintage Sampling & Analog Coloration Plugin.

Primary purpose:
Creative audio coloration for hip-hop,
sample-based music production and sound design.

## 2. PRODUCT VISION

CRATEWARMER is a professional audio effect
plugin inspired by classic hardware samplers,
analog tape machines and vintage studio
processing equipment.

It should transform clean samples, drum
breaks, drums, bass, piano, soul samples and
melodic loops into rich, characterful audio.

Its sonic range must include:

- Warm, buttery and lush coloration.
- Rich harmonic saturation.
- Tape-style compression and density.
- Vintage digital sampling artifacts.
- Punchy and gritty drum character.
- Creative distortion and degradation.
- Subtle analog imperfections.

Default personality: Balanced vintage.

Do not make the plugin exclusively lo-fi.
It must also deliver subtle, high-quality
analog warmth without obvious degradation.

## 3. PLATFORMS AND TECHNOLOGY

Primary platform: macOS.

Target architecture:
Native Apple Silicon first.
Evaluate Intel compatibility separately.

Development language: C++.
Audio framework: JUCE.
Build system: CMake.

Plugin formats:
- VST3
- Audio Unit (AU)

Primary DAW: Ableton Live.

The plugin must operate as a continuous
real-time audio effect in a DAW signal chain.

MIDI input and sample capture must not be
required for normal processing.

## 4. SAMPLER EMULATION ENGINES

Initial sampler models:

1. E-mu SP-1200
2. Akai MPC60
3. Akai S950

Each profile must have its own distinct
DSP architecture based on researched
hardware characteristics.

Do not implement these as three presets
of one generic bitcrusher.

Research and document:

- Sampling resolution and encoding.
- Sampling rates.
- Converter architecture.
- Reconstruction behavior.
- Analog filtering.
- Playback and pitch behavior.
- Aliasing and quantization artifacts.
- Frequency response and distortion.

Separate verified hardware characteristics
from creative approximations.

Never claim exact hardware emulation
without suitable measurements and testing.

## 5. PROCESSING MODULES

MODULE 01 — TAPE

Multiple selectable tape personalities.

Features:
- Tape speed.
- Input drive.
- Bias.
- Harmonic behavior.
- Low-frequency emphasis.
- High-frequency response.
- Tape compression.
- Tape mix.

Initial personalities:
- Studio Tape.
- Vintage Tape.
- Saturated Tape.

MODULE 02 — SAMPLER

Features:
- Bit-depth characteristics.
- Sample-rate reduction.
- Quantization.
- Aliasing.
- Reconstruction behavior.
- Pitch-dependent artifacts.

MODULE 03 — SATURATION

Features:
- Tube-inspired coloration.
- Transformer-inspired coloration.
- Transistor-inspired coloration.
- Console-inspired coloration.
- Drive and harmonic controls.
- Parallel blending.

MODULE 04 — TONE

Features:
- Vintage EQ.
- Low-pass and high-pass filtering.
- Low-frequency emphasis.
- High-frequency softening.
- Pre- and post-processing filters.

MODULE 05 — DYNAMICS

Features:
- Soft compression.
- Transient rounding.
- Attack and release.
- Density.
- Parallel processing.

MODULE 06 — MOVEMENT

Features:
- Wow and flutter.
- Pitch drift.
- Noise.
- Clock instability.
- Stereo variation.
- Repeatable randomization.

## 6. SIGNAL ARCHITECTURE

The audio processing engine must operate
continuously in real time.

Support:
- Mono and stereo audio.
- Dry/wet processing.
- Input and output gain.
- Smooth parameter changes.
- Configurable module routing.
- Multiple sample rates.
- DAW parameter automation.
- Preset saving and restoration.

Keep DSP modules independent.

Provide a small selection of musical
signal-routing configurations rather than
introducing an unnecessarily complicated
modular patchbay in version 1.0.

## 7. REAL-TIME AUDIO SAFETY

These requirements are mandatory:

- No memory allocation in the audio callback.
- No blocking file operations in the callback.
- No blocking locks in the real-time path.
- Avoid audio clicks when parameters change.
- Handle sample-rate and buffer-size changes.
- Avoid unintended processing latency.
- Prevent invalid audio values and instability.
- Test CPU usage and audio dropouts.

Use appropriate parameter smoothing and
real-time safe state management.

## 8. VISUAL IDENTITY

Brand name: CRATEWARMER.
Always display the product name uppercase.

No tagline.

Visual style:
- Dark charcoal and black hardware panels.
- Brushed metal detailing.
- Warm amber and ivory typography.
- Tactile hardware-inspired rotary knobs.
- Vintage LCD-style displays.
- Analog VU meters.
- Carefully spaced controls.

The product should feel like desirable
vintage studio equipment while maintaining
modern plugin usability.

Refer to the interface mockup in:
references/images/

Avoid generic modern SaaS-style interfaces.

## 9. DEVELOPMENT STANDARDS

- Work incrementally.
- Keep code modular.
- Separate DSP from GUI code.
- Use clear naming and documentation.
- Compile after meaningful changes.
- Write automated tests.
- Maintain useful Git commits.
- Review changes before merging.
- Avoid unnecessary third-party dependencies.
- Check dependency and licensing requirements.
- Preserve existing working functionality.

Never skip testing simply because code
compiles successfully.

## 10. SAFETY AND APPROVAL

Do not install software without approval.

Do not change system settings without approval.

Do not execute privileged commands without
explicit approval.

Do not delete or overwrite user reference files.

Do not modify files outside the CRATEWARMER
project without approval.

Do not make commercial licensing or
distribution decisions without review.

## 11. DEVELOPMENT PRIORITIES

PHASE 1 — FOUNDATION
- Configure JUCE and CMake.
- Build working VST3 and AU.
- Establish pass-through audio processing.
- Test in Ableton Live.

PHASE 2 — SAMPLER ENGINES
- SP-1200.
- MPC60.
- S950.

PHASE 3 — ANALOG PROCESSING
- Multiple tape personalities.
- Saturation.
- Tone shaping.
- Dynamics.
- Movement.

PHASE 4 — INTEGRATION
- Signal routing.
- Macro controls.
- Automation.
- Presets.

PHASE 5 — INTERFACE
- Hardware-inspired GUI.
- Meters and displays.
- Parameter controls.
- Preset browser.

PHASE 6 — TESTING AND RELEASE
- DSP verification.
- Audio quality testing.
- Ableton compatibility.
- CPU optimization.
- macOS packaging.

Do not attempt to build the complete
product in one task.

Each development phase must be tested
and reviewed before progressing.