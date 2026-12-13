#pragma once

#include <juce_core/juce_core.h>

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
    float curve = -0.35f; // -1..+1 exponential/logarithmic curve shaping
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
    trigger = 0, // restarts on every note-on
    envelope,    // one-shot MSEG (holds final node)
    freeRun,     // free-running
    off,
    count
};

inline juce::StringArray lfoModeNames()
{
    return { "Trigger", "Env", "Free", "Off" };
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
    float x = 0.0f;     // 0..1 time
    float y = 0.0f;     // 0..1 level
    float curve = 0.0f; // -1..+1 tension
};

inline constexpr int kMaxLfoNodes = 16;

// Mutable shape owned on message thread, snapshotted atomically / copied per block to audio thread.
struct LfoShape
{
    std::array<LfoNode, kMaxLfoNodes> nodes {};
    int numNodes = 3;

    static LfoShape makePreset (LfoShapePreset preset) noexcept;
    float evaluate (float phase01) const noexcept;
};

struct LfoParams
{
    LfoMode mode = LfoMode::trigger;
    LfoSyncRate sync = LfoSyncRate::eighth;
    float rateHz = 2.0f;
    float smooth = 0.05f;
    float phaseOffset = 0.0f;
    bool bipolar = false;
};

class DrawableLfo
{
public:
    void prepare (double newSampleRate) noexcept;
    void trigger (float phaseOffset) noexcept;
    void reset() noexcept;

    float processSample (const LfoParams& params, const LfoShape& shape, double bpm) noexcept;
    float getPhase() const noexcept { return phase; }
    float getCurrentValue() const noexcept { return currentOut; }

    static float hzForSync (LfoSyncRate sync, float freeHz, double bpm) noexcept;

private:
    double sampleRate = 48000.0;
    float phase = 0.0f;
    float smoothed = 0.0f;
    float currentOut = 0.0f;
    bool finished = false;
};
} // namespace subforge::dsp
