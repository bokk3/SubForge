#pragma once

#include "dsp/WavetableBank.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace subforge::dsp
{
inline constexpr int kMaxUnisonVoices = 16;

enum class WarpMode : std::uint8_t
{
    off = 0,
    sync,
    bendPlus,
    bendMinus,
    bendPlusMinus,
    pwm,
    asym,
    flip,
    mirror,
    quantize,
    wavefold,
    fmCross,
    rmCross,
    fmSub,
    count
};

inline juce::StringArray warpModeNames()
{
    return { "Off",  "Sync",   "Bend +",   "Bend -",   "Bend +/-", "PWM",      "Asym",
             "Flip", "Mirror", "Quantize", "Wavefold", "FM Cross", "RM Cross", "FM Sub" };
}

// Vital-style 2nd-stage Spectral Morph (runs simultaneously with Phase/FM/RM Warp!).
enum class SpectralMorph : std::uint8_t
{
    off = 0,
    formantShift,
    harmStretch,
    oddEven,
    spectralComb,
    smear,
    lowPass,
    highPass,
    shepard,
    phaseDisperse,
    count
};

inline juce::StringArray spectralMorphNames()
{
    return { "Off",   "Formant", "Harm Stretch", "Odd/Even", "Comb Spec",
             "Smear", "Spec LP", "Spec HP",      "Shepard",  "Disperse" };
}

enum class UnisonStack : std::uint8_t
{
    classic = 0,
    center,
    octave,
    fifth,
    count
};

struct OscParams
{
    bool enabled = true;
    float wtPos = 0.0f; // 0..1
    WarpMode warpMode = WarpMode::off;
    float warpAmount = 0.0f; // 0..1
    SpectralMorph spectralMode = SpectralMorph::off;
    float spectralAmount = 0.0f; // 0..1
    int unisonVoices = 1;        // 1..16
    float unisonDetune = 0.15f;  // 0..1
    float unisonBlend = 0.75f;   // 0..1
    float unisonWidth = 1.0f;    // 0..1
    float unisonPower = 0.0f;    // -1..+1 detune curve power (Vital/Serum)
    UnisonStack stack = UnisonStack::classic;
    float phaseOffset = 0.0f; // 0..1
    float phaseRandom = 0.0f; // 0..1 (0 = bass-locked!)
    float stereoPhase = 0.0f; // 0..1 R-channel phase offset
    float level = 0.8f;       // 0..1
    float pan = 0.0f;         // -1..+1
    float pitchSemi = 0.0f;   // total pitch offset in semitones
};

// Serum/Vital-caliber band-limited wavetable oscillator with 16-voice unison, 14 Phase/FM/RM warp modes,
// AND 10 simultaneous Spectral Morph modes.
class WavetableOscillator
{
public:
    void prepare (double newSampleRate) noexcept;
    void reset (float phaseOffset, float phaseRandom, std::uint32_t& rngState) noexcept;

    void processSample (const Wavetable& table, const OscParams& params, float baseHz, float fmCrossIn, float fmSubIn,
                        float& outL, float& outR, float& outCenter) noexcept;

    // Stateless warp + spectral preview helpers shared with 3D WavetableView.
    static float applyPhaseWarp (float phase01, WarpMode mode, float amount) noexcept;
    static float applyAmpWarp (float sample, float phase01, WarpMode mode, float amount) noexcept;
    static float sampleSpectral (const Wavetable& table, int mip, float wtPos, float phase01, SpectralMorph mode,
                                 float amount) noexcept;

private:
    double sampleRate = 48000.0;
    std::array<float, kMaxUnisonVoices> phases {};
};

enum class SubShape : std::uint8_t
{
    sine = 0,
    triangle,
    saw,
    square,
    warmHarmonic,
    saturated808,
    count
};

inline juce::StringArray subShapeNames()
{
    return { "Sine", "Triangle", "Saw", "Square", "Warm 2nd", "808 Sat" };
}

class SubOscillator
{
public:
    void prepare (double newSampleRate) noexcept;
    void reset (float phaseOffset) noexcept;
    float processSample (float freqHz, SubShape shape, float drive) noexcept;

private:
    double sampleRate = 48000.0;
    float phase = 0.0f;
};

// User-imported .wav noise/transient sample (Serum Noise Osc / Vital Sampler parity).
struct NoiseSampleData
{
    juce::String name;
    double sampleRate = 48000.0;
    std::vector<float> left;
    std::vector<float> right;
};
using NoiseSamplePtr = std::shared_ptr<const NoiseSampleData>;

enum class NoiseType : std::uint8_t
{
    white = 0,
    pink,
    brown,
    airBright,
    metallicGrit,
    subClick,
    userSample,
    count
};

inline juce::StringArray noiseTypeNames()
{
    return { "White", "Pink", "Brown", "Bright Air", "Metallic", "Sub Click", "User Sample" };
}

class NoiseOscillator
{
public:
    void prepare (double newSampleRate) noexcept;
    void trigger() noexcept;
    void processSample (NoiseType type, float color, float pitchSemi, bool keytrack, bool oneShot, float midiNote,
                        const NoiseSampleData* userSample, float& outL, float& outR) noexcept;

    static NoiseSamplePtr loadSampleFile (const juce::File& file);

private:
    float nextWhite() noexcept;
    double sampleRate = 48000.0;
    std::uint32_t rng = 0x51a7c3d9u;
    float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f, lp = 0.0f, hpPrev = 0.0f;
    float clickEnv = 0.0f;
    float clickPhase = 0.0f;
    double samplePos = 0.0;
    bool sampleFinished = false;
};
} // namespace subforge::dsp
