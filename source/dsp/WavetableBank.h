#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

namespace subforge::dsp
{
inline constexpr int kTableOrder = 11;
inline constexpr int kTableSize = 1 << kTableOrder; // 2048 samples per frame (Serum / Vital standard)
inline constexpr int kTableMask = kTableSize - 1;
inline constexpr int kDefaultFrames = 64;
inline constexpr int kMaxFrames = 256;  // Serum 1 256-frame wavetable parity
inline constexpr int kNumMipLevels = 8; // Band-limited octave mip-maps: 1024, 512, 256, 128, 64, 32, 16, 8 harmonics

enum class WavetableImportMode : std::uint8_t
{
    standard2048 = 0, // 2048 samples per frame (Serum standard)
    fixedFrameSize,   // Custom cycle length in samples (e.g. 256, 512, 1024, 2048)
    fftPitchTracked,  // Auto-detect fundamental pitch via autocorrelation and slice cycles
    crossfade256,     // Spread audio evenly across up to 256 frames with Hann crossfaded edges
    count
};

inline juce::StringArray wavetableImportModeNames()
{
    return { "Standard (2048)", "Fixed Frame (512)", "FFT Pitch-Tracked", "Crossfade 256" };
}

// One band-limited multi-frame wavetable. Immutable once built; shared safely via std::shared_ptr.
struct Wavetable
{
    juce::String name;
    juce::String category;
    int numFrames = kDefaultFrames;

    // mipFrames[mip][frame * (kTableSize + 1) + sample] (extra +1 guard sample wraps index 0 for branchless interp).
    std::array<std::vector<float>, kNumMipLevels> mipFrames;

    // Full-bandwidth preview samples (mip 0) for the 3D wavetable visualizer.
    float sample (int mip, int frame, float phase01) const noexcept
    {
        const auto m = juce::jlimit (0, kNumMipLevels - 1, mip);
        const auto f = juce::jlimit (0, numFrames - 1, frame);
        const auto wrapped = phase01 - std::floor (phase01);
        const auto pos = wrapped * static_cast<float> (kTableSize);
        const auto idx = static_cast<int> (pos);
        const auto frac = pos - static_cast<float> (idx);
        const auto* row = mipFrames[static_cast<std::size_t> (m)].data() +
                          static_cast<std::size_t> (f) * static_cast<std::size_t> (kTableSize + 1);
        const auto a = row[idx];
        const auto b = row[idx + 1];
        return a + frac * (b - a);
    }

    float sampleMorphed (int mip, float framePos01, float phase01) const noexcept
    {
        if (numFrames <= 1)
            return sample (mip, 0, phase01);
        const auto fPos = juce::jlimit (0.0f, 1.0f, framePos01) * static_cast<float> (numFrames - 1);
        const auto f0 = static_cast<int> (fPos);
        const auto f1 = std::min (numFrames - 1, f0 + 1);
        const auto frac = fPos - static_cast<float> (f0);
        const auto s0 = sample (mip, f0, phase01);
        if (f0 == f1)
            return s0;
        const auto s1 = sample (mip, f1, phase01);
        return s0 + frac * (s1 - s0);
    }

    // Choose mip level from phase increment per sample (cycles/sample) so highest harmonic stays below Nyquist.
    static int mipForIncrement (float phaseInc) noexcept
    {
        const auto maxHarmonics = 0.46f / std::max (1.0e-6f, phaseInc);
        if (maxHarmonics >= 512.0f)
            return 0;
        if (maxHarmonics >= 256.0f)
            return 1;
        if (maxHarmonics >= 128.0f)
            return 2;
        if (maxHarmonics >= 64.0f)
            return 3;
        if (maxHarmonics >= 32.0f)
            return 4;
        if (maxHarmonics >= 16.0f)
            return 5;
        if (maxHarmonics >= 8.0f)
            return 6;
        return 7;
    }
};

using WavetablePtr = std::shared_ptr<const Wavetable>;

// Factory bank of 24 curated bassline wavetables + custom .wav importer.
class WavetableBank
{
public:
    WavetableBank();

    int getNumTables() const noexcept;
    WavetablePtr getTable (int index) const noexcept;
    juce::StringArray getTableNames() const;

    // Imports a Serum/Vital-compatible .wav (up to 256 frames) with selectable import mode and appends it to the bank.
    juce::Result importWavFile (const juce::File& file, int& outIndex,
                                WavetableImportMode mode = WavetableImportMode::standard2048,
                                int fixedFrameSize = kTableSize);

    // Imports a PNG/JPEG image as a spectral/waveform wavetable (Serum PNG import parity, up to 256 frames).
    juce::Result importImageFile (const juce::File& file, int& outIndex);

    // Adds or updates a custom user/edited wavetable by name (returns its bank index).
    int addOrReplaceCustomTable (WavetablePtr table);

    // Builds band-limited mip-map pyramid from raw [numFrames][kTableSize] float data.
    static WavetablePtr buildFromFrames (const juce::String& name, const juce::String& category,
                                         const std::vector<std::array<float, kTableSize>>& frames);

private:
    mutable juce::SpinLock tablesLock;
    std::vector<WavetablePtr> tables;
};
} // namespace subforge::dsp
