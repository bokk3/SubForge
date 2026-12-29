#pragma once

#include "theory/DeterministicRng.h"
#include "theory/MusicTheory.h"
#include "theory/PatternModel.h"

#include <cstdint>

namespace subforge::theory
{
enum class MelodicContour : std::uint8_t
{
    ascending = 0,
    descending,
    arch,
    wave,
    callAndResponse,
    count
};

inline juce::StringArray melodicContourNames()
{
    return { "Ascending", "Descending", "Arch", "Wave", "Call & Response" };
}

enum class PatternTransform : std::uint8_t
{
    abVariation = 0,
    aaabVariation,
    invert,
    retrograde,
    rotateRight,
    rotateLeft,
    octaveJumps,
    humanize,
    count
};

struct MelodyGenConfig
{
    std::uint32_t seed = 0x5f01b455u;
    KeySignature key { 0, ScaleType::naturalMinor };
    int bars = 1;              // 1, 2, 4, or 8 (-> 16, 32, 64, 128 steps)
    int baseOctave = 3;        // 1..5
    int octaveSpan = 2;        // 1..3
    float density = 0.68f;     // 0.1..1.0
    float syncopation = 0.35f; // 0.0..1.0
    bool useEuclidean = true;
    int euclideanRotation = 0;
    MelodicContour contour = MelodicContour::callAndResponse;
    float leapProbability = 0.25f; // 0.0 (mostly stepwise) .. 1.0 (wide leaps)
    float chordToneBias = 0.78f;   // bias towards Root/ChordTone on strong beats
    float chromaticPassing = 0.0f; // 0.0..0.35 controlled chromatic approach tones
    float tieSlideChance = 0.18f;  // musical ties & legato slides
    float ratchetChance = 0.12f;   // occasional 2x/3x/4x ratchets
    float humanizeAmount = 0.20f;  // velocity + safe micro-timing variation
};

// Pure C++, deterministic musical melody generator & non-destructive variation engine.
class MelodyGenerator
{
public:
    // Generates a Euclidean pulse mask of `pulses` hits distributed evenly across `steps` (with rotation).
    static void buildEuclideanRhythm (int steps, int pulses, int rotation,
                                      std::array<bool, kMaxPatternSteps>& outMask) noexcept;

    // Generates a fresh musical melody into `pattern`, preserving every step marked `locked == true`.
    static void generate (PatternSnapshot& pattern, const MelodyGenConfig& cfg) noexcept;

    // Non-destructive mutation (0..100%) around existing notes/rhythms, preserving `locked == true` steps.
    static void mutate (PatternSnapshot& pattern, const MelodyGenConfig& cfg, float amount01,
                        std::uint32_t mutateSeed) noexcept;

    // Structural musical transformations (all respect per-step locks and active scale).
    static void applyTransform (PatternSnapshot& pattern, PatternTransform transform, const MelodyGenConfig& cfg,
                                std::uint32_t transformSeed = 0x13572468u) noexcept;
};
} // namespace subforge::theory
