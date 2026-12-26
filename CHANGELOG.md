# Changelog

All notable changes to **SubForge** are documented here.

## [0.2.0] - 2026-12-26

### Added — Serum 1 + Vital Full Feature Parity
- **OSC C**: Third full 16-voice band-limited wavetable oscillator with 3D wireframe preview & `ADV` popover.
- **10 Vital-style Spectral Morph modes** running simultaneously with the 14 Phase/FM/RM Warp modes on all 3 oscillators (`Formant`, `Harm Stretch`, `Odd/Even`, `Comb Spec`, `Smear`, `Spec LP/HP`, `Shepard`, `Phase Disperse`), plus Stereo Phase and Unison Detune Power.
- **Interactive Wavetable Editor (`WT EDIT` tab)**: 2D freehand drawing, 64-partial FFT additive harmonic bar editor, Serum-style recursive-descent math Formula Parser (`x`, `z`, `pi`, functions), Linear & Spectral keyframe morphing, Normalize/Remove DC/Mirror/Reverse, and live push to OSC A/B/C.
- **Sampler / Noise Oscillator**: Custom `.wav` sample import with Pitch, Keytrack, and One-Shot/Loop playback.
- **Dual 24-Mode ZDF Filters**: Added LP 6/18, Dirty Ladder, HP 6, Vital continuous `LP-BP-HP Blend`, Peak Bell, Flange +/−, Phaser 4/8, Vocal Talk, Reverb Filter, plus Filter Keytrack, Stereo Pan, and OSC C routing.
- **6 Drawable MSEG LFOs** (with Delay & Rise/Fade-in) + **2 Vital-style Random / Chaos Generators** (`Perlin`, `S&H`, `Sine Interp`, `Lorenz Attractor`) + Aftertouch & Pitch Bend mod sources.
- **64-Slot Modulation Matrix**: Added Serum-style `AUX SRC` multiplicative scaling and Vital/Serum Remap Curve.
- **Reorderable 9-Module FX Rack**: Added 10-mode Distortion with Pre/Post Filter, Hyper + Dimension expander, Stereo Flanger, 8-Stage Phaser, Tempo-Synced Stereo/Ping-Pong/Mid-Side Delay, 4-Line Hadamard FDN Reverb, and 3rd 24-mode FX Filter — all dynamically reorderable in real time.
- **Oversampling (`1x` / `2x` / `4x`)**, **1–32 Voice Polyphony**, Always-Glide, and Settings popover (`SET`).
- **40 Factory Presets** (adding `Leads & Plucks` and `Pads & Atmos`), live preset search, and `.sfpreset` User Preset Save/Load.

## [0.1.0] - 2026-12-13

- Initial release of SubForge bassline wavetable synthesizer (VST3, AU, Standalone).
