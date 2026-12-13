# SubForge

**SubForge** is a Serum & Vital-caliber wavetable synthesizer built specifically for modern bassline sound design (Neurofunk, DnB, Dubstep, Techno, Acid, UK Garage, and clean sub foundations), crafted in C++20 and JUCE 9 with an Obsidian & Electric Cyan / Acid Lime studio interface.

## Highlights

- **Dual Band-Limited Wavetable Oscillators (OSC A & OSC B)**
  - 24 curated 64-frame × 2048-sample bass wavetables with 8-level FFT octave mip-maps + `.wav` wavetable import
  - Up to **16-voice stereo unison** per oscillator (Classic, Center, Octave, Fifth stacking) with phase-locked bass attack
  - **14 real-time Warp modes**: Bend +/−, PWM, Asym, Sync, Window Sync, Quantize, Mirror, Sine Fold, FM from B/A/Sub, RM from B/A
  - 3D isometric perspective wireframe visualizer (drag vertically to scrub WT Pos, horizontally to sculpt Warp)
- **Dedicated Phase-Locked Sub Oscillator & Noise/Sub-Click Layer**
  - 6 sub shapes with harmonic saturation and **Direct Out** bypass (routes clean mono sub past filters & FX for club-ready low end)
  - 6 noise/transient generators including a punchy **Sub Click** transient layer
- **Dual Zero-Delay Feedback (ZDF) Bass Filters**
  - 13 filter modes: LP 12/24 dB, Acid 18 dB, HP 12/24 dB, BP 12/24 dB, Notch, Dual Notch, Comb +/−, Formant Vowel, Allpass Phaser
  - Serial or Parallel routing, per-oscillator routing toggles (`A` / `B` / `SUB` / `N`), and interactive log-frequency response curve
- **Modulation Engine**
  - 3 curved DADSR Envelopes + 4 interactive **Drawable Multi-Segment LFOs / MSEGs** with live playhead & tempo sync (`4/1` to `1/32`)
  - 32-slot lock-free double-buffered **Modulation Matrix** with drag-and-drop source badges and live glowing knob modulation rings
  - 4 Performance Macros + Velocity, Mod Wheel, Keytrack, and Chaos sources
- **6-Slot Bass FX Rack**
  - 6-mode Distortion, 3-band upward/downward **Multiband OTT** (with live 3-band meters), High-Passed Hyper Chorus, 6-Stage Phaser, 3-Band Bass EQ + **Sub-Safe Mono Maker** (`<120 Hz` L/R collapse) + Soft Limiter, and High-Passed Space
- **28 Factory Bass Presets** across Neuro & DnB, Dubstep, Techno & Acid, House & Garage, and Clean Subs + instant *Randomize Bass* generator
- **Live Analyzer**: Phase-locked Oscilloscope, 1024-pt real-time FFT Spectrum Analyzer (highlighting `<120 Hz SUB`), and Stereo Phase Correlation meter

## Building from Source

```bash
# Configure (Windows / Visual Studio)
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DSUBFORGE_LTO=OFF
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

```bash
# Configure (macOS Universal arm64 + x86_64)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Built artifacts are placed in `build/SubForge_artefacts/Release/`:
- `VST3/SubForge.vst3` (copy to `C:\Program Files\Common Files\VST3\` on Windows or `~/Library/Audio/Plug-Ins/VST3/` on macOS)
- `AU/SubForge.component` (macOS)
- `Standalone/SubForge.exe` / `SubForge.app`

## License & Third-Party Notices

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [CHANGELOG.md](CHANGELOG.md).
