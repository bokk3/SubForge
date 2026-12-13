#pragma once

#include "dsp/WavetableBank.h"

#include <array>
#include <cstdint>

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
    float warpAmount = 0.0f;    // 0..1
    int unisonVoices = 1;       // 1..16
    float unisonDetune = 0.15f; // 0..1 (maps up to 1.5 semitones spread)
    float unisonBlend = 0.75f;  // 0..1 (outer voice relative level)
    float unisonWidth = 1.0f;   // 0..1 stereo pan spread
    UnisonStack stack = UnisonStack::classic;
    float phaseOffset = 0.0f; // 0..1
    float phaseRandom = 0.0f; // 0..1 (0 = bass-locked!)
    float level = 0.8f;       // 0..1
    float pan = 0.0f;         // -1..+1
    float pitchSemi = 0.0f;   // total pitch offset in semitones (oct*12 + semi + fine/100 + mod)
};

// Serum/Vital-caliber band-limited wavetable oscillator with 16-voice unison and 14 warp modes.
class WavetableOscillator
{
public:
    void prepare (double newSampleRate) noexcept;
    void reset (float phaseOffset, float phaseRandom, std::uint32_t& rngState) noexcept;

    // Generates a stereo sample pair + returns center-voice mono output (for cross-osc FM/RM!).
    void processSample (const Wavetable& table, const OscParams& params, float baseHz, float fmCrossIn, float fmSubIn,
                        float& outL, float& outR, float& outCenter) noexcept;

    // Stateless warp function shared with WavetableView so the 3D visualizer displays live warped shapes!
    static float applyPhaseWarp (float phase01, WarpMode mode, float amount) noexcept;
    static float applyAmpWarp (float sample, float phase01, WarpMode mode, float amount) noexcept;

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

// Dedicated bassline phase-locked Sub Oscillator with Direct-Out bypass option.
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

enum class NoiseType : std::uint8_t
{
    white = 0,
    pink,
    brown,
    airBright,
    metallicGrit,
    subClick,
    count
};

inline juce::StringArray noiseTypeNames()
{
    return { "White", "Pink", "Brown", "Bright Air", "Metallic", "Sub Click" };
}

class NoiseOscillator
{
public:
    void prepare (double newSampleRate) noexcept;
    void trigger() noexcept;
    void processSample (NoiseType type, float color, float& outL, float& outR) noexcept;

private:
    float nextWhite() noexcept;
    double sampleRate = 48000.0;
    std::uint32_t rng = 0x51a7c3d9u;
    float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f, lp = 0.0f, hpPrev = 0.0f;
    float clickEnv = 0.0f;
    float clickPhase = 0.0f;
};
} // namespace subforge::dsp
