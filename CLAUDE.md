# SubForge: guide for coding agents

Wavetable bass synthesizer (VST3, AU, Standalone) in C++20 and JUCE. See `README.md` for features and `CHANGELOG.md` for history.

## Setup

JUCE and Catch2 are git submodules. Without them, configuring fails.

```bash
git submodule update --init --recursive
```

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSUBFORGE_LTO=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

- Windows (Visual Studio) commands are in `README.md`.
- Linux is not a release target, but the VST3 and tests build there. It needs the ALSA, FreeType, Fontconfig, OpenGL and X11 (Xext, Xi, Xrandr, Xinerama, Xcursor, Xcomposite) development packages. Run the tests under `xvfb-run` on a headless machine.
- Our own sources compile with warnings as errors.
- CI checks formatting with clang-format **21.1.8** exactly:

```bash
pipx run "clang-format==21.1.8" --dry-run --Werror $(git ls-files 'source/*.cpp' 'source/*.h' 'tests/*.cpp' 'tests/*.h')
```

## Layout

- `source/PluginProcessor.*`: audio processor, presets, saving and restoring state
- `source/dsp/`: synth engine, oscillators, filters, modulation, FX
- `source/state/`: parameter definitions and factory presets
- `source/gui/`, `source/PluginEditor.*`: interface
- `tests/`: Catch2 tests
- `packaging/`: macOS and Windows installers

## Things to know

- **Audio thread:** `renderBlock` must not lock or allocate. The GUI and message thread hand data over through double buffers (`ModMatrix`, LFO shapes, FX order).
- **On/off parameters:** `juce::AudioParameterBool` keeps the raw value a host sends (e.g. 0.59), and `APVTS::replaceState` skips the write if that already rounds to the saved value. `applyStateTree` therefore snaps bool parameters to 0 or 1 after a restore. Keep that step; a test in `tests/SynthTests.cpp` covers it.
- **Version number:** comes from the latest `vX.Y.Z` git tag (`cmake/GitVersion.cmake`), so fetch tags before building.

## CI and releases

`.github/workflows/build.yml` runs on pushes to `main`, `v*` tags, pull requests and manual dispatch. A push to another branch does not start it.

- pluginval runs at strictness level 10 on both platforms. Do not lower it to get a green build.
- **macOS must use pluginval 1.0.4 or later.** 1.0.3 starts a silent 600-second auval stress test and then hits its own 30-second timeout. Windows still uses 1.0.3, which never runs auval there.
- `auval -v` passing on its own does not cover the stress test: pluginval runs `auval -strict -stress 20 -v`.
- If the macOS job is cancelled with "The job was not acquired by Runner", GitHub had no macOS machine free. Re-run the failed job later; it is not a code problem.
- Pushing a `vX.Y.Z` tag builds the installers and publishes a GitHub release, with notes from the matching `CHANGELOG.md` section. Only do this when the owner asks. Signing and notarisation run only if the repository secrets are set.

## Handoff (2026-12-28)

- v0.2.0 is released, and the CI builds for it on `main` and the tag passed.
- The macOS CI fix and the on/off state-restore fix are merged ([pull request 1](https://github.com/bokk3/SubForge/pull/1)) and included in v0.2.0.
- No pull requests or issues were open, and no work was left unfinished.
- Optional follow-up: `ilammy/msvc-dev-cmd@v1` (no newer release yet) and `actions/download-artifact@v4` (only used by the release job) still target Node.js 20, which GitHub is phasing out.
- The v0.2.0 macOS installer is not signed or notarised: the Apple secrets were empty in that build.

Update or remove this section when it goes out of date.
