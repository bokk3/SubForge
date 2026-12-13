#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>
#include <vector>

namespace subforge::dsp
{
enum class FilterType : std::uint8_t
{
    lp12 = 0,
    lp24,
    acid18,
    hp12,
    hp24,
    bp12,
    bp24,
    notch,
    dualNotch,
    combPlus,
    combMinus,
    formantVowel,
    allpassPhaser,
    count
};

inline juce::StringArray filterTypeNames()
{
    return { "LP 12 dB", "LP 24 dB",   "Acid 18 dB", "HP 12 dB", "HP 24 dB", "BP 12 dB",     "BP 24 dB",
             "Notch",    "Dual Notch", "Comb +",     "Comb -",   "Formant",  "Allpass Phase" };
}

struct FilterParams
{
    bool enabled = true;
    FilterType type = FilterType::lp24;
    float cutoffHz = 2400.0f; // 20..20000 Hz
    float resonance = 0.25f;  // 0..1
    float drive = 0.1f;       // 0..1
    float morph = 0.5f;       // 0..1 (vowel morph / dual notch spread / comb damp)
    float mix = 1.0f;         // 0..1
};

// Zero-Delay Feedback multi-mode bass filter (stereo, real-time safe, zero heap allocation).
class BassFilter
{
public:
    BassFilter();

    void prepare (double newSampleRate) noexcept;
    void reset() noexcept;

    void processSample (const FilterParams& params, float& left, float& right) noexcept;

    // Approximate magnitude response (dB) at freqHz for the interactive GUI FilterView graph.
    static float responseDb (const FilterParams& params, float freqHz) noexcept;

private:
    struct SvfStage
    {
        float ic1 = 0.0f, ic2 = 0.0f;
        void reset() noexcept { ic1 = ic2 = 0.0f; }
        void process (float in, float g, float k, float& lp, float& bp, float& hp) noexcept;
    };

    static constexpr int kCombBufSize = 4096; // supports comb down to ~12 Hz at 48 kHz
    static constexpr int kCombMask = kCombBufSize - 1;

    float processChannel (int ch, const FilterParams& p, float x) noexcept;

    double sampleRate = 48000.0;
    std::array<SvfStage, 2> stage1 {};
    std::array<SvfStage, 2> stage2 {};
    std::array<SvfStage, 2> stage3 {};
    std::vector<float> combBuf; // pre-allocated 2 * kCombBufSize in constructor (keeps Voice stack tiny!)
    std::array<int, 2> combWrite { 0, 0 };
    std::array<float, 2> combDamp { 0.0f, 0.0f };
};
} // namespace subforge::dsp
