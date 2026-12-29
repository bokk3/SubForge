#pragma once

#include "theory/ScaleDefinitions.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>

namespace subforge::theory
{
enum class NoteRole : std::uint8_t
{
    outOfScale = 0,
    scaleTone,
    chordTone,
    root
};

struct KeySignature
{
    int root = 0; // 0 = C .. 11 = B
    ScaleType scale = ScaleType::naturalMinor;

    bool operator== (const KeySignature& other) const noexcept { return root == other.root && scale == other.scale; }
    bool operator!= (const KeySignature& other) const noexcept { return ! (*this == other); }
};

// Pure, deterministic music theory engine shared by Melody Generator, Arpeggiator, and UI.
class MusicTheory
{
public:
    static const ScaleDefinition& getScale (ScaleType scale) noexcept;
    static juce::StringArray allRootNames();
    static juce::StringArray allScaleNames();
    static juce::String formatKeyName (KeySignature key);
    static juce::String formatMidiNoteName (int midiNote);

    // Normalises any integer pitch into 0..11 pitch class.
    static int pitchClass (int midiNote) noexcept;

    // Classifies MIDI note (0..127) relative to key (and optional active chord pitch-class mask).
    // If chordMaskOverride != 0, bit p (0..11) marks pitch classes belonging to the currently active chord.
    static NoteRole classifyNote (int midiNote, KeySignature key, bool includeSeventh = true,
                                  std::uint16_t chordMaskOverride = 0) noexcept;

    static bool isInScale (int midiNote, KeySignature key) noexcept;
    static bool isChordTone (int midiNote, KeySignature key, bool includeSeventh = true) noexcept;

    // Snaps any MIDI note to the nearest note in the active scale (preserving octave bounds).
    static int quantizeToScale (int midiNote, KeySignature key, bool preferDown = false) noexcept;

    // Moves a MIDI note by `degreeDelta` diatonic scale steps inside `key` (supports negative and positive steps).
    static int transposeDiatonic (int midiNote, int degreeDelta, KeySignature key) noexcept;

    // Converts (octave, scaleDegree) into a clamped MIDI note (0..127).
    static int degreeToMidi (int baseOctave, int degreeIndex, KeySignature key) noexcept;

    // Returns sorted valid MIDI notes in [lowMidi, highMidi] belonging to `key` (fixed-size, zero allocation).
    static int collectScaleNotes (KeySignature key, int lowMidi, int highMidi, std::array<int, 128>& outNotes) noexcept;

    // Builds a diatonic chord (triad or 7th) on scale degree `degree0Based` (0 = I, 1 = II, ...).
    // Returns number of notes written (3 or 4).
    static int buildDiatonicChord (KeySignature key, int degree0Based, int baseOctave, bool seventh,
                                   std::array<int, 4>& outNotes) noexcept;

    // Computes a 12-bit pitch-class mask from a set of MIDI notes.
    static std::uint16_t pitchClassMaskFromNotes (const int* notes, int count) noexcept;
};
} // namespace subforge::theory
