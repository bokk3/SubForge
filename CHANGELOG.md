# Changelog

All notable changes to **SubForge** are documented here.

## [0.3.0] - 2026-12-29

### Added — Melody Generator & Advanced Arpeggiator (`ARP / SEQ` Tab)
- **Shared Music Theory Engine (`source/theory/`)**: Root (`C`–`B`) + 13 scales (`Major`, `Natural/Harmonic/Melodic Minor`, `Dorian`, `Phrygian`, `Phrygian Dominant`, `Lydian`, `Mixolydian`, `Major/Minor Pentatonic`, `Whole-Tone`, `Chromatic`), harmonic note classification (`Root`, `ChordTone`, `ScaleTone`, `OutOfScale`), scale-lock quantization, diatonic transposition, and chord voicing.
- **Seeded Melody Generator & Variations**: Deterministic `uint32_t`-seeded motif generator with 1/2/4/8-bar lengths, Euclidean rhythms & syncopation, 5 melodic contours (`Rising`, `Falling`, `Arch`, `Wave`, `Call & Response`), step/leap balance, chord-tone bias on strong beats, optional chromatic passing tones, non-destructive **per-step locks**, **Mutate (0–100%)**, and 8 transformations (`A/B`, `A/A/A/B`, `Invert`, `Retrograde`, `Rotate L/R`, `Octave Jumps`, `Humanize`).
- **Real-Time Sample-Accurate Arpeggiator & Polymetric Sequencer (`source/seq/`)**: Lock-free, zero-allocation `processBlock()` engine with double-buffered `PatternSnapshot` handoff, sample-accurate host PPQ sync + standalone fallback clock, 8 arp modes (`Up`, `Down`, `Up-Down`, `Converge`, `Diverge`, `Pedal/Thumb`, `Order Played`, `Custom Pattern`) on incoming MIDI chords or 5 internal chord progressions, per-step lanes (`Active/Rest/Tie/Slide`, Octave `-2..+2`, Velocity, Gate `5%–100%`, sample-accurate `1x–4x` Ratchets, deterministic/live Probability `0–100%`) with independent polymetric lane lengths, synced rates (`1/4`–`1/32`, dotted & triplets), swing, and automatic stuck-note protection on stop/bypass/key/mode/preset/reset changes.
- **Colour-Coded Key UI & DAW Integration**: Dedicated `ARP / SEQ` tab with semantic scale palette (`Root`, `ChordTone`, `ScaleTone`, `OutOfScale`), key badge + interactive 12-semitone live mini-keyboard, **Scale-Fold** interactive piano-roll with 30 Hz atomic playhead & visual lock/tie/slide/ratchet/probability indicators, tabbed polymetric lane editor, 21 DAW-automatable `seq_*` APVTS parameters, full `ValueTree` state persistence, and **MIDI Drag-and-Drop** (`.mid` export via `juce::MidiFile`).

## [0.2.1] - 2026-12-29

### Added — 76 New Genre Presets & Bundled Preset Library
- **116 Curated Factory Presets (15 categories)**: Added 76 handcrafted presets across 10 new studio genre banks — **Trap**, **Hardcore**, **Hard Bass**, **Tek**, **Techno & Acid**, **Hardstyle**, **Bunker**, **Forest**, **Neuro & DnB**, and **Rave & Breakbeat** — with Macro 1–4 performance mappings, custom MSEG LFO shapes (Reverse Bass swell, Offbeat Pump, Forest Squelch, Gate Chop, Dub Siren), and custom FX chain routing (including a true Reverb → Distortion → LP24 Berghain Rumble).
- **Updated Studio Preset Browser**: Wrapped category filter pills in `BASS LAB` and synced the header preset menu so all 15 categories are immediately accessible.
- **Bundled `.sfpreset` Library (`presets/`)**: All 10 genre banks (76 `.sfpreset` files) are now tracked in the repository and automatically installed by both the Windows (`Documents\SubForge Presets`) and macOS (`/Library/Application Support/SubForgeAudio/SubForge/Presets`) installers.

### Fixed & Improved — Performance & Wine Compatibility
- **Lower Idle & Active GUI CPU Usage**: Cut GUI repaint rate from 45 Hz to 30 Hz, added dirty-checking to peak meter, status bar, `FilterView`, `EnvelopeView`, and `WavetableView`, enabled `setBufferedToImage(true)` on 3D wavetable views, and precomputed the Hann window + skipped idle 1024-pt FFT/repaints in `ScopeSpectrum` when silent (~9× lower idle GUI CPU).
- **Wine / Linux Compatibility**: Flush pending repaints on active `ComponentPeer`s when running under Wine (`juce::juce_isRunningInWine()`), fixing blank white plugin windows caused by Wine's unimplemented `dxgi_output_WaitForVBlank()` stub without requiring DXVK overrides.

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
