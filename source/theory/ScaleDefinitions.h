#pragma once

#include <array>
#include <cstdint>

namespace subforge::theory
{
inline constexpr int kSemitonesPerOctave = 12;

enum class ScaleType : std::uint8_t
{
    major = 0,
    naturalMinor,
    harmonicMinor,
    melodicMinor,
    dorian,
    phrygian,
    phrygianDominant,
    lydian,
    mixolydian,
    majorPentatonic,
    minorPentatonic,
    wholeTone,
    chromatic,
    count
};

struct ScaleDefinition
{
    ScaleType type = ScaleType::naturalMinor;
    const char* name = "Natural Minor";
    const char* shortName = "Min";
    std::uint16_t pitchClassMask = 0; // bit i set if semitone i (0..11) is in scale
    std::uint16_t chordToneMask = 0;  // bit i set for tonic triad + 7th chord tones (I, III, V, VII)
    std::uint8_t degreeCount = 7;
    std::array<std::uint8_t, kSemitonesPerOctave> intervals {};
};

constexpr std::uint16_t makeMask (std::initializer_list<int> semitones) noexcept
{
    std::uint16_t mask = 0;
    for (const int s : semitones)
        mask = static_cast<std::uint16_t> (mask | static_cast<std::uint16_t> (1u << (s % 12)));
    return mask;
}

inline constexpr std::array<const char*, kSemitonesPerOctave> kRootNames { "C",  "C#", "D",  "D#", "E",  "F",
                                                                           "F#", "G",  "G#", "A",  "A#", "B" };

// All 13 scales kept cleanly in one config header.
inline constexpr std::array<ScaleDefinition, static_cast<std::size_t> (ScaleType::count)> kScaleDefinitions {
    { { ScaleType::major,
        "Major",
        "Maj",
        makeMask ({ 0, 2, 4, 5, 7, 9, 11 }),
        makeMask ({ 0, 4, 7, 11 }),
        7,
        { 0, 2, 4, 5, 7, 9, 11, 0, 0, 0, 0, 0 } },
      { ScaleType::naturalMinor,
        "Natural Minor",
        "Min",
        makeMask ({ 0, 2, 3, 5, 7, 8, 10 }),
        makeMask ({ 0, 3, 7, 10 }),
        7,
        { 0, 2, 3, 5, 7, 8, 10, 0, 0, 0, 0, 0 } },
      { ScaleType::harmonicMinor,
        "Harmonic Minor",
        "HarmMin",
        makeMask ({ 0, 2, 3, 5, 7, 8, 11 }),
        makeMask ({ 0, 3, 7, 11 }),
        7,
        { 0, 2, 3, 5, 7, 8, 11, 0, 0, 0, 0, 0 } },
      { ScaleType::melodicMinor,
        "Melodic Minor",
        "MelMin",
        makeMask ({ 0, 2, 3, 5, 7, 9, 11 }),
        makeMask ({ 0, 3, 7, 11 }),
        7,
        { 0, 2, 3, 5, 7, 9, 11, 0, 0, 0, 0, 0 } },
      { ScaleType::dorian,
        "Dorian",
        "Dor",
        makeMask ({ 0, 2, 3, 5, 7, 9, 10 }),
        makeMask ({ 0, 3, 7, 10 }),
        7,
        { 0, 2, 3, 5, 7, 9, 10, 0, 0, 0, 0, 0 } },
      { ScaleType::phrygian,
        "Phrygian",
        "Phr",
        makeMask ({ 0, 1, 3, 5, 7, 8, 10 }),
        makeMask ({ 0, 3, 7, 10 }),
        7,
        { 0, 1, 3, 5, 7, 8, 10, 0, 0, 0, 0, 0 } },
      { ScaleType::phrygianDominant,
        "Phrygian Dominant",
        "PhrDom",
        makeMask ({ 0, 1, 4, 5, 7, 8, 10 }),
        makeMask ({ 0, 4, 7, 10 }),
        7,
        { 0, 1, 4, 5, 7, 8, 10, 0, 0, 0, 0, 0 } },
      { ScaleType::lydian,
        "Lydian",
        "Lyd",
        makeMask ({ 0, 2, 4, 6, 7, 9, 11 }),
        makeMask ({ 0, 4, 7, 11 }),
        7,
        { 0, 2, 4, 6, 7, 9, 11, 0, 0, 0, 0, 0 } },
      { ScaleType::mixolydian,
        "Mixolydian",
        "Mix",
        makeMask ({ 0, 2, 4, 5, 7, 9, 10 }),
        makeMask ({ 0, 4, 7, 10 }),
        7,
        { 0, 2, 4, 5, 7, 9, 10, 0, 0, 0, 0, 0 } },
      { ScaleType::majorPentatonic,
        "Major Pentatonic",
        "MajPent",
        makeMask ({ 0, 2, 4, 7, 9 }),
        makeMask ({ 0, 4, 7 }),
        5,
        { 0, 2, 4, 7, 9, 0, 0, 0, 0, 0, 0, 0 } },
      { ScaleType::minorPentatonic,
        "Minor Pentatonic",
        "MinPent",
        makeMask ({ 0, 3, 5, 7, 10 }),
        makeMask ({ 0, 3, 7, 10 }),
        5,
        { 0, 3, 5, 7, 10, 0, 0, 0, 0, 0, 0, 0 } },
      { ScaleType::wholeTone,
        "Whole-Tone",
        "Whole",
        makeMask ({ 0, 2, 4, 6, 8, 10 }),
        makeMask ({ 0, 4, 8 }),
        6,
        { 0, 2, 4, 6, 8, 10, 0, 0, 0, 0, 0, 0 } },
      { ScaleType::chromatic,
        "Chromatic",
        "Chrom",
        makeMask ({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }),
        makeMask ({ 0, 4, 7 }),
        12,
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } } }
};
} // namespace subforge::theory
