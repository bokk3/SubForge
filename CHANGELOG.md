# Changelog

All notable changes to SubForge are documented in this file.
Adheres to [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and [Semantic Versioning 2.0.0](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.1.0] - 2026-12-13

Initial flagship release of **SubForge** — a Serum / Vital-caliber wavetable synthesizer engineered for modern basslines.

### Added
- **24 Band-Limited Bass Wavetables** (64 morphable frames × 2048 samples with FFT octave mip-maps) + custom `.wav` wavetable import.
- **Dual Wavetable Oscillators (OSC A & OSC B)** with up to 16-voice stereo unison, phase-locked transients, and 12 real-time warp modes (Sync, Bend +/-, PWM, Asym, Flip, Mirror, Quantize, Wavefold, FM/RM cross-osc, FM from Sub).
- **Dedicated Phase-Locked Sub Oscillator** (6 shapes, drive, optional Direct-Out bypass past filters/FX) + **Noise/Transient Layer** (6 types incl. Sub Click).
- **Dual Zero-Delay Feedback Multi-Mode Filters** (Serial/Parallel routing, 12 bass filter modes incl. LP 12/24, Acid 18 dB, Dual Notch, Comb +/-, Formant Vowel, Allpass Phaser).
- **Modulation Engine:** 3 curved DADSR Envelopes, 4 Drawable Multi-Segment LFOs/MSEGs with tempo sync & shape presets, 4 Macros, Velocity/Modwheel/Keytrack, and a 32-slot Drag-and-Drop Modulation Matrix with live 60 FPS animated knob rings.
- **6-Slot Reorderable Bass FX Rack:** Multi-mode Distortion/Wavefolder, 3-Band Multiband OTT Compressor, Bass-Safe Hyper/Dimension Chorus, 6-Stage Phaser/Flanger, 3-Band Parametric EQ + Sub-Safe Mono Maker & Soft Limiter, and High-Passed Space Delay/Reverb.
- **28 Factory Bass Presets** across Neuro/DnB, Dubstep/Wobble, Techno/Acid, House/Garage, and Pure Subs, plus JSON user presets & Init/Randomize.
- **Obsidian & Electric Cyan / Acid Lime 2027 UI:** Interactive 3D wireframe wavetable scopes, live filter frequency-response graph, interactive Envelope & LFO/MSEG editors, real-time phase-locked Oscilloscope + FFT Spectrum Analyzer, Bass Lab macro performance view, and playable on-screen keyboard.
- **Cross-platform CI, Catch2 DSP/RT/UI tests, Windows Inno Setup & macOS Universal `.pkg` installers.**
