#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>
#include <vector>

namespace subforge::dsp
{
// 24 Serum 1 + Vital Multi-Mode Bass & Synth Filters!
enum class FilterType : std::uint8_t
{
    lp6 = 0,
    lp12,
    lp18,
    lp24,
    dirtyLadder,
    acid18,
    hp6,
    hp12,
    hp24,
    bp12,
    bp24,
    lpBpHpBlend, // Vital continuous LP <-> BP <-> HP morph!
    peakBell,
    notch,
    dualNotch,
    combPlus,
    combMinus,
    flangePlus,
    flangeMinus,
    phaser4,
    phaser8,
    formantVowel,
    vocalTalk,
    reverbFilter,
    count
};

inline juce::StringArray filterTypeNames()
{
    return { "LP 6 dB",   "LP 12 dB", "LP 18 dB",   "LP 24 dB", "Dirty Ladder", "Acid 303",
             "HP 6 dB",   "HP 12 dB", "HP 24 dB",   "BP 12 dB", "BP 24 dB",     "LP-BP-HP Blend",
             "Peak Bell", "Notch",    "Dual Notch", "Comb +",   "Comb -",       "Flange +",
             "Flange -",  "Phaser 4", "Phaser 8",   "Formant",  "Vocal Talk",   "Reverb Flt" };
}

struct FilterParams
{
    bool enabled = true;
    FilterType type = FilterType::lp24;
    float cutoffHz = 2400.0f; // 20..20000 Hz
    float resonance = 0.25f;  // 0..0.98
    float drive = 0.1f;       // 0..1
    float morph = 0.5f;       // 0..1 (LP-BP-HP blend / vowel / dual-notch spread / comb damp)
    float mix = 1.0f;         // 0..1
    float keytrack = 0.0f;    // -1..+1 (Serum/Vital filter keytracking!)
    float pan = 0.0f;         // -1..+1 (Serum filter stereo pan / cutoff offset)
};

// Zero-Delay Feedback 24-mode filter (stereo, real-time safe, zero heap allocation in processSample).
class BassFilter
{
public:
    BassFilter();

    void prepare (double newSampleRate) noexcept;
    void reset() noexcept;

    void processSample (const FilterParams& params, float& left, float& right) noexcept;

    // Approximate magnitude response (dB) at freqHz for interactive GUI FilterView graph.
    static float responseDb (const FilterParams& params, float freqHz) noexcept;

private:
    struct SvfStage
    {
        float ic1 = 0.0f, ic2 = 0.0f;
        void reset() noexcept { ic1 = ic2 = 0.0f; }
        void process (float in, float g, float k, float& lp, float& bp, float& hp) noexcept;
    };

    static constexpr int kCombBufSize = 4096;
    static constexpr int kCombMask = kCombBufSize - 1;

    float processChannel (int ch, const FilterParams& p, float x, float fcOverride) noexcept;

    double sampleRate = 48000.0;
    std::array<SvfStage, 2> stage1 {};
    std::array<SvfStage, 2> stage2 {};
    std::array<SvfStage, 2> stage3 {};
    std::array<SvfStage, 2> stage4 {};
    std::array<float, 2> onePoleState { 0.0f, 0.0f };
    std::vector<float> combBuf; // pre-allocated 2 * kCombBufSize in constructor
    std::array<int, 2> combWrite { 0, 0 };
    std::array<float, 2> combDamp { 0.0f, 0.0f };
};
} // namespace subforge::dsp
