# SubForge

**SubForge** is a Serum 1 + Vital feature-parity wavetable synthesizer (VST3 / AU / Standalone) engineered in C++20 and JUCE 9 with an Obsidian & Electric Cyan / Acid Lime studio interface.

![SubForge Synth View](docs/screenshots/synth.png)

## Full Serum 1 + Vital Feature Suite

- **Triple Band-Limited Wavetable Oscillators (`OSC A`, `OSC B`, `OSC C`)**
  - 24 curated 64-frame × 2048-sample wavetables with 8-level FFT octave mip-maps + `.wav` wavetable import
  - Up to **16-voice stereo unison** per oscillator (`Classic`, `Center`, `Octave`, `Fifth` stack + Unison Blend, Width & Detune Power + Stereo Phase)
  - **14 real-time Phase/FM/RM Warp modes** (`Sync`, `Bend +/-`, `PWM`, `Asym`, `Flip`, `Mirror`, `Quantize`, `Wavefold`, cross-osc/sub FM & RM)
  - **10 simultaneous Vital-style Spectral Morph modes** (`Formant`, `Harm Stretch`, `Odd/Even`, `Comb Spec`, `Smear`, `Spec LP/HP`, `Shepard`, `Phase Disperse`)
  - Interactive 3D perspective wireframe visualizer on every oscillator (drag vertically for WT Pos, horizontally for Warp) + `ADV` popover
- **Interactive Wavetable Editor (`WT EDIT` tab)**
  - Freehand 2D waveform brush, **64-partial FFT Additive Harmonic bar editor**, **Serum-style Math Formula Parser** (`x`, `z`, `pi`, `sin`, `tanh`, `saw`, `sqr`, `tri`, etc.), Linear & Spectral keyframe morphing, Normalize / Remove DC / Mirror / Reverse, and one-click send to `OSC A` / `B` / `C`
- **Dedicated Phase-Locked Sub Oscillator & Sampler / Noise Layer**
  - 6 sub shapes + harmonic saturation + **Direct Out** bypass (pure mono sub past filters & FX)
  - 6 noise/transient generators (incl. `Sub Click`) + **User `.wav` Sample Import** with Pitch, Keytrack, and One-Shot/Loop modes
- **Dual 24-Mode Zero-Delay Feedback (ZDF) Filters**
  - LP 6/12/18/24, Dirty Ladder, Acid 303, HP 6/12/24, BP 12/24, continuous **LP-BP-HP Blend**, Peak Bell, Notch, Dual Notch, Comb +/−, Flange +/−, Phaser 4/8, Formant, Vocal Talk, Reverb Filter
  - Serial/Parallel routing, per-source toggles (`A`/`B`/`C`/`SUB`/`N`), **Keytrack**, **Stereo Pan**, and interactive log-frequency magnitude graph
- **Modulation Engine (64-Slot Matrix)**
  - 3 curved DADSR Envelopes + **6 Drawable Multi-Segment LFOs / MSEGs** (with Delay, Rise/Fade-in, Smooth, live playhead & tempo sync `4/1`..`1/32`)
  - **2 Dedicated Vital-style Random / Chaos Generators** (`Perlin`, `S&H`, `Sine Interp`, `Lorenz Attractor`)
  - **64-slot lock-free Modulation Matrix** with **Aux Source** multiplicative scaling, **Remap Curve**, Bipolar, drag-and-drop source pills, Aftertouch, Pitch Bend, Velocity, Mod Wheel, Keytrack, and live glowing knob modulation rings
- **Reorderable 9-Module FX Rack (`FX RACK` tab)**
  - **Distortion** (10 modes + Pre/Post Filter), **Multiband OTT** (with live 3-band meters), **Hyper / Dimension**, **Stereo Flanger**, **8-Stage Phaser**, **Tempo-Synced Stereo Delay** (Stereo / Ping-Pong / Mid-Side), **4-Line Hadamard FDN Reverb**, **3-Band Bass EQ + 2-Pole Sub-Safe Mono Maker (`<120 Hz`) + Soft Limiter**, and **FX Filter** (3rd 24-mode filter!)
  - Reorder any module in the real-time signal chain with `<` / `>` controls
- **Studio Engine & Preset Bank (`BASS LAB` tab)**
  - **1x / 2x / 4x Oversampling**, **1–32 Voice Polyphony**, Mono / Legato / Always-Glide, live Phase-Locked Oscilloscope + 1024-pt FFT Spectrum (`SUB <120Hz`) + Stereo Phase Correlation
  - **116 Curated Factory Presets** across 15 categories (Neuro & DnB, Dubstep, Techno & Acid, House & Garage, Clean Subs, Leads & Plucks, Pads & Atmos, Trap, Hardcore, Hard Bass, Tek, Hardstyle, Bunker, Forest, Rave & Breakbeat) + live search + **`.sfpreset` User Preset Library** (`presets/`) + instant *Randomize Bass*

| FX Rack (9 Reorderable Modules) | Wavetable Editor (Formula + 64-Partial FFT) |
|---|---|
| ![FX Rack](docs/screenshots/fx-rack.png) | ![Wavetable Editor](docs/screenshots/wt-edit.png) |

| 64-Slot Mod Matrix + Random Generators | Bass Lab & 40-Preset Browser |
|---|---|
| ![Mod Matrix](docs/screenshots/matrix.png) | ![Bass Lab](docs/screenshots/bass-lab.png) |

## Building from Source

```bash
# Windows (Visual Studio)
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DSUBFORGE_LTO=OFF
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure

# macOS (Universal arm64 + x86_64)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## License & Third-Party Notices

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [CHANGELOG.md](CHANGELOG.md).
