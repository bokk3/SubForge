#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <cstdint>

namespace subforge::dsp
{
struct EnvelopeParams
{
    float delaySec = 0.0f;
    float attackSec = 0.004f;
    float holdSec = 0.0f;
    float decaySec = 0.35f;
    float sustain = 0.75f;
    float releaseSec = 0.08f;
    float curve = -0.35f;
};

class Envelope
{
public:
    enum class Stage : std::uint8_t
    {
        idle = 0,
        delay,
        attack,
        hold,
        decay,
        sustain,
        release
    };

    void prepare (double newSampleRate) noexcept;
    void noteOn (const EnvelopeParams& params, bool resetToZero = false) noexcept;
    void noteOff() noexcept;
    void reset() noexcept;

    float processSample (const EnvelopeParams& params) noexcept;
    bool isActive() const noexcept { return stage != Stage::idle; }
    float getCurrentValue() const noexcept { return value; }
    Stage getStage() const noexcept { return stage; }

private:
    static float applyCurve (float t01, float curve) noexcept;

    double sampleRate = 48000.0;
    Stage stage = Stage::idle;
    float value = 0.0f;
    float stageStartValue = 0.0f;
    float stageProgress = 0.0f;
};

// ---------------------------------------------------------------------------------------------------------------------
enum class LfoMode : std::uint8_t
{
    trigger = 0,
    envelope,
    freeRun,
    off,
    loopHold, // Serum Trigger + Sustain Loop Point!
    count
};

inline juce::StringArray lfoModeNames()
{
    return { "Trigger", "Env", "Free", "Off", "Loop Hold" };
}

enum class LfoSyncRate : std::uint8_t
{
    freeHz = 0,
    bar4,
    bar2,
    bar1,
    halfDot,
    half,
    quarterDot,
    quarter,
    quarterTrip,
    eighthDot,
    eighth,
    eighthTrip,
    sixteenth,
    sixteenthTrip,
    thirtySecond,
    count
};

inline juce::StringArray lfoSyncNames()
{
    return { "Hz",   "4/1",  "2/1", "1/1",  "1/2D", "1/2",   "1/4D", "1/4",
             "1/4T", "1/8D", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
}

enum class LfoShapePreset : std::uint8_t
{
    sine = 0,
    triangle,
    sawDown,
    sawUp,
    wobble,
    pluck,
    neuroGate,
    stepBass,
    count
};

inline juce::StringArray lfoShapePresetNames()
{
    return { "Sine", "Triangle", "Saw Down", "Saw Up", "Wobble", "Pluck", "Neuro Gate", "Step Bass" };
}

struct LfoNode
{
    float x = 0.0f;
    float y = 0.0f;
    float curve = 0.0f;
};

inline constexpr int kMaxLfoNodes = 64;

struct LfoShape
{
    std::array<LfoNode, kMaxLfoNodes> nodes {};
    int numNodes = 3;
    int loopNode = -1; // -1 = no loop point; otherwise loops back to nodes[loopNode].x (Serum LFO Loop Point!)

    static LfoShape makePreset (LfoShapePreset preset) noexcept;
    float evaluate (float phase01) const noexcept;

    juce::ValueTree toValueTree() const;
    static LfoShape fromValueTree (const juce::ValueTree& tree);
    bool saveToFile (const juce::File& file) const;
    static bool loadFromFile (const juce::File& file, LfoShape& outShape);
};

struct LfoParams
{
    LfoMode mode = LfoMode::trigger;
    LfoSyncRate sync = LfoSyncRate::eighth;
    float rateHz = 2.0f;
    float smooth = 0.05f;
    float phaseOffset = 0.0f;
    float delaySec = 0.0f; // Serum/Vital LFO Delay before start (0..2 s)
    float riseSec = 0.0f;  // Serum/Vital LFO Rise / Fade-in (0..2 s)
    bool bipolar = false;
    bool anchor = false; // Serum BPM Anchor mode (locks phase to song/running beat clock)
};

class DrawableLfo
{
public:
    void prepare (double newSampleRate) noexcept;
    void trigger (float phaseOffset) noexcept;
    void reset() noexcept;

    float processSample (const LfoParams& params, const LfoShape& shape, double bpm, float rateMul = 1.0f) noexcept;
    float getPhase() const noexcept { return phase; }
    float getCurrentValue() const noexcept { return currentOut; }

    static float hzForSync (LfoSyncRate sync, float freeHz, double bpm) noexcept;

private:
    double sampleRate = 48000.0;
    float phase = 0.0f;
    float smoothed = 0.0f;
    float currentOut = 0.0f;
    float elapsedSec = 0.0f;
    bool finished = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Vital-style Dedicated Random / Chaos LFO Generator (Perlin, Sample & Hold, Sine Interpolate, Lorenz Attractor).
enum class RandomStyle : std::uint8_t
{
    perlin = 0,
    sampleHold,
    sineInterp,
    lorenz,
    count
};

inline juce::StringArray randomStyleNames()
{
    return { "Perlin", "S&H", "Sine Interp", "Lorenz" };
}

struct RandomParams
{
    RandomStyle style = RandomStyle::perlin;
    LfoSyncRate sync = LfoSyncRate::quarter;
    float rateHz = 1.5f;
    bool bipolar = true;
    bool stereo = false;
};

class RandomGenerator
{
public:
    void prepare (double newSampleRate) noexcept;
    void reset (std::uint32_t seed) noexcept;
    float processSample (const RandomParams& params, double bpm) noexcept;
    float getCurrentValue() const noexcept { return currentOut; }

private:
    float nextRand01() noexcept;

    double sampleRate = 48000.0;
    std::uint32_t rng = 0x71c3a925u;
    float phase = 0.0f;
    float prevVal = 0.5f;
    float targetVal = 0.5f;
    float currentOut = 0.0f;
    // Lorenz attractor state
    float lx = 0.1f, ly = 0.0f, lz = 0.0f;
};
} // namespace subforge::dsp
