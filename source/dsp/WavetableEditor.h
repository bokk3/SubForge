#pragma once

#include "dsp/WavetableBank.h"

#include <array>
#include <vector>

namespace subforge::dsp
{
inline constexpr int kNumHarmonics = 64;

// Serum + Vital Wavetable Synthesis Engine:
// - Direct 2D waveform editing (1..256 frames, Serum 1 parity!)
// - 64-partial FFT additive harmonic amplitude & phase editing
// - Recursive-descent math Formula Parser (variables: x in [-1, 1], z/t/y in [0, 1], q, in, pi, e)
// - Linear & Spectral keyframe morphing across up to 256 frames
// - Normalize (single/all), Remove DC (single/all), Mirror, Reverse, Crossfade Edges/Frames, Zero Phase
class WavetableEditorEngine
{
public:
    WavetableEditorEngine();

    // Load a bank wavetable into the editable workspace (preserves up to 256 frames).
    void loadFromWavetable (const Wavetable& wt);

    // Resize active workspace frame count (1..kMaxFrames = 256), resampling existing frames smoothly.
    void setNumFrames (int count);
    int getNumFrames() const noexcept { return static_cast<int> (frames.size()); }

    // Access current frame (0..getNumFrames()-1) raw 2048 samples.
    std::array<float, kTableSize>& frame (int index) noexcept;
    const std::array<float, kTableSize>& frame (int index) const noexcept;

    // Analyze / synthesize current frame via 64-partial harmonic amplitudes (0..1) and phases (-pi..pi).
    void extractHarmonics (int frameIdx, std::array<float, kNumHarmonics>& outMags,
                           std::array<float, kNumHarmonics>& outPhases) const noexcept;
    void applyHarmonics (int frameIdx, const std::array<float, kNumHarmonics>& mags,
                         const std::array<float, kNumHarmonics>& phases) noexcept;

    // Evaluates a Serum-style math formula across all frames (z in [0, 1]) or a single frame.
    // Returns error message on parse failure, empty string on success.
    juce::String applyFormula (const juce::String& expression, bool allFrames = true, int singleFrame = 0);

    // Waveform transforms (Serum 1 Process menu parity)
    void normalizeFrame (int frameIdx) noexcept;
    void normalizeAllFrames() noexcept;
    void removeDcFrame (int frameIdx) noexcept;
    void removeDcAllFrames() noexcept;
    void mirrorFrame (int frameIdx) noexcept;
    void reverseFrame (int frameIdx) noexcept;
    void crossfadeEdges (int frameIdx, int edgeSamples = 48) noexcept;
    void crossfadeFrames (int fadeFrames = 4) noexcept;
    void zeroPhaseFrame (int frameIdx) noexcept;

    // Morph smoothly between startFrame and endFrame across all frames in between (Linear or Spectral).
    void morphFrames (int startFrame, int endFrame, bool spectral) noexcept;

    // Build an immutable, 8-level FFT band-limited WavetablePtr ready for OSC A / B / C!
    WavetablePtr buildWavetable (const juce::String& name) const;

    static juce::StringArray presetFormulas();

private:
    std::vector<std::array<float, kTableSize>> frames;
};
} // namespace subforge::dsp
