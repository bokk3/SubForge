#pragma once

#include "theory/MusicTheory.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <cstdint>

namespace subforge::theory
{
inline constexpr int kMaxPatternSteps = 128; // up to 8 bars of 16th notes

enum class StepType : std::uint8_t
{
    active = 0,
    rest,
    tie,   // extends previous sounding note without retriggering
    slide, // legato glide: overlaps next NoteOn slightly before previous NoteOff
    count
};

inline juce::StringArray stepTypeNames()
{
    return { "Active", "Rest", "Tie", "Slide" };
}

enum class SeqRate : std::uint8_t
{
    quarter = 0,
    quarterDot,
    quarterTrip,
    eighth,
    eighthDot,
    eighthTrip,
    sixteenth,
    sixteenthDot,
    sixteenthTrip,
    thirtySecond,
    count
};

inline juce::StringArray seqRateNames()
{
    return { "1/4", "1/4D", "1/4T", "1/8", "1/8D", "1/8T", "1/16", "1/16D", "1/16T", "1/32" };
}

inline double stepLengthQuarterNotes (SeqRate rate) noexcept
{
    switch (rate)
    {
        case SeqRate::quarter:
            return 1.0;
        case SeqRate::quarterDot:
            return 1.5;
        case SeqRate::quarterTrip:
            return 2.0 / 3.0;
        case SeqRate::eighth:
            return 0.5;
        case SeqRate::eighthDot:
            return 0.75;
        case SeqRate::eighthTrip:
            return 1.0 / 3.0;
        case SeqRate::sixteenth:
            return 0.25;
        case SeqRate::sixteenthDot:
            return 0.375;
        case SeqRate::sixteenthTrip:
            return 1.0 / 6.0;
        case SeqRate::thirtySecond:
            return 0.125;
        case SeqRate::count:
            break;
    }
    return 0.25;
}

struct StepData
{
    int midiNote = 48; // 0..127 (C3 default)
    StepType type = StepType::active;
    int octaveOffset = 0;         // -2..+2
    int velocity = 100;           // 1..127
    float gate = 0.75f;           // 0.05..1.0
    int ratchet = 1;              // 1..4 subdivisions per step
    int probability = 100;        // 0..100%
    float microTimingNorm = 0.0f; // -0.15..+0.15 of a step duration
    bool locked = false;          // protected from regeneration / mutation
};

// Fixed-size, trivially-copyable immutable snapshot shared lock-free with the audio thread.
struct PatternSnapshot
{
    std::uint32_t seed = 0x5f01b455u;
    std::uint32_t revision = 1u;
    int patternLength = 16; // 16, 32, 64, or 128

    // Independent polymetric lane lengths (each clamped 1..kMaxPatternSteps)
    int pitchLength = 16;
    int rhythmLength = 16;
    int velocityLength = 16;
    int gateLength = 16;
    int octaveLength = 16;
    int ratchetLength = 16;
    int probabilityLength = 16;

    std::array<StepData, kMaxPatternSteps> steps {};

    void setAllLaneLengths (int len) noexcept;
    void clampAll() noexcept;
    void quantizeAllToScale (KeySignature key) noexcept;

    // Access individual lane value with polymetric wrapping.
    int pitchAt (int stepIndex) const noexcept;
    StepType stepTypeAt (int stepIndex) const noexcept;
    int velocityAt (int stepIndex) const noexcept;
    float gateAt (int stepIndex) const noexcept;
    int octaveOffsetAt (int stepIndex) const noexcept;
    int ratchetAt (int stepIndex) const noexcept;
    int probabilityAt (int stepIndex) const noexcept;
    float microTimingAt (int stepIndex) const noexcept;

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);

    // Export complete pattern (with ratchets, ties, slides, swing, gate, velocity, micro-timing) to Standard MIDI File.
    juce::MidiFile exportToMidiFile (SeqRate rate, float swing01, float globalGateScale, double bpm,
                                     bool deterministicProbability = true) const;
};
} // namespace subforge::theory
