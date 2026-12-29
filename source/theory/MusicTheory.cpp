#include "theory/MusicTheory.h"

#include <algorithm>
#include <cmath>

namespace subforge::theory
{
const ScaleDefinition& MusicTheory::getScale (ScaleType scale) noexcept
{
    const auto idx =
        static_cast<std::size_t> (std::clamp (static_cast<int> (scale), 0, static_cast<int> (ScaleType::count) - 1));
    return kScaleDefinitions[idx];
}

juce::StringArray MusicTheory::allRootNames()
{
    juce::StringArray out;
    for (const auto* n : kRootNames)
        out.add (n);
    return out;
}

juce::StringArray MusicTheory::allScaleNames()
{
    juce::StringArray out;
    for (const auto& def : kScaleDefinitions)
        out.add (def.name);
    return out;
}

juce::String MusicTheory::formatKeyName (KeySignature key)
{
    const int r = pitchClass (key.root);
    return juce::String (kRootNames[static_cast<std::size_t> (r)]) + " " + getScale (key.scale).name;
}

juce::String MusicTheory::formatMidiNoteName (int midiNote)
{
    const int clamped = std::clamp (midiNote, 0, 127);
    const int pc = clamped % 12;
    const int oct = (clamped / 12) - 1;
    return juce::String (kRootNames[static_cast<std::size_t> (pc)]) + juce::String (oct);
}

int MusicTheory::pitchClass (int midiNote) noexcept
{
    const int m = midiNote % 12;
    return m < 0 ? m + 12 : m;
}

NoteRole MusicTheory::classifyNote (int midiNote, KeySignature key, bool includeSeventh,
                                    std::uint16_t chordMaskOverride) noexcept
{
    const int pc = pitchClass (midiNote);
    const int rootPc = pitchClass (key.root);
    const int rel = (pc - rootPc + 12) % 12;
    const auto bit = static_cast<std::uint16_t> (1u << rel);
    const auto& def = getScale (key.scale);

    if (rel == 0)
        return NoteRole::root;

    if (chordMaskOverride != 0)
    {
        const auto absBit = static_cast<std::uint16_t> (1u << pc);
        if ((chordMaskOverride & absBit) != 0)
            return NoteRole::chordTone;
    }

    if ((def.pitchClassMask & bit) == 0)
        return NoteRole::outOfScale;

    std::uint16_t chordMask = def.chordToneMask;
    if (! includeSeventh && def.degreeCount >= 7)
    {
        const auto seventhRel = def.intervals[6];
        chordMask = static_cast<std::uint16_t> (chordMask & ~static_cast<std::uint16_t> (1u << seventhRel));
    }

    if ((chordMask & bit) != 0)
        return NoteRole::chordTone;

    return NoteRole::scaleTone;
}

bool MusicTheory::isInScale (int midiNote, KeySignature key) noexcept
{
    return classifyNote (midiNote, key) != NoteRole::outOfScale;
}

bool MusicTheory::isChordTone (int midiNote, KeySignature key, bool includeSeventh) noexcept
{
    const auto role = classifyNote (midiNote, key, includeSeventh);
    return role == NoteRole::root || role == NoteRole::chordTone;
}

int MusicTheory::quantizeToScale (int midiNote, KeySignature key, bool preferDown) noexcept
{
    const int clamped = std::clamp (midiNote, 0, 127);
    if (isInScale (clamped, key))
        return clamped;

    for (int dist = 1; dist <= 11; ++dist)
    {
        const int first = preferDown ? (clamped - dist) : (clamped + dist);
        const int second = preferDown ? (clamped + dist) : (clamped - dist);
        if (first >= 0 && first <= 127 && isInScale (first, key))
            return first;
        if (second >= 0 && second <= 127 && isInScale (second, key))
            return second;
    }
    return clamped;
}

int MusicTheory::transposeDiatonic (int midiNote, int degreeDelta, KeySignature key) noexcept
{
    const int snapped = quantizeToScale (midiNote, key);
    if (degreeDelta == 0)
        return snapped;

    std::array<int, 128> scaleNotes {};
    const int count = collectScaleNotes (key, 0, 127, scaleNotes);
    if (count <= 0)
        return snapped;

    int pos = 0;
    int bestDist = 999;
    for (int i = 0; i < count; ++i)
    {
        const int d = std::abs (scaleNotes[static_cast<std::size_t> (i)] - snapped);
        if (d < bestDist)
        {
            bestDist = d;
            pos = i;
        }
    }

    const int target = std::clamp (pos + degreeDelta, 0, count - 1);
    return scaleNotes[static_cast<std::size_t> (target)];
}

int MusicTheory::degreeToMidi (int baseOctave, int degreeIndex, KeySignature key) noexcept
{
    const auto& def = getScale (key.scale);
    const int n = std::max (1, static_cast<int> (def.degreeCount));
    int octShift = degreeIndex / n;
    int deg = degreeIndex % n;
    if (deg < 0)
    {
        deg += n;
        --octShift;
    }

    const int rootMidi = (baseOctave + 1 + octShift) * 12 + pitchClass (key.root);
    return std::clamp (rootMidi + static_cast<int> (def.intervals[static_cast<std::size_t> (deg)]), 0, 127);
}

int MusicTheory::collectScaleNotes (KeySignature key, int lowMidi, int highMidi,
                                    std::array<int, 128>& outNotes) noexcept
{
    const int lo = std::clamp (lowMidi, 0, 127);
    const int hi = std::clamp (highMidi, lo, 127);
    int count = 0;
    for (int n = lo; n <= hi; ++n)
        if (isInScale (n, key))
            outNotes[static_cast<std::size_t> (count++)] = n;
    return count;
}

int MusicTheory::buildDiatonicChord (KeySignature key, int degree0Based, int baseOctave, bool seventh,
                                     std::array<int, 4>& outNotes) noexcept
{
    const auto& def = getScale (key.scale);
    const int count = seventh ? 4 : 3;

    if (def.degreeCount == 12)
    {
        // Chromatic scale fallback: major/minor triad by degree parity
        const int rootMidi = std::clamp ((baseOctave + 1) * 12 + pitchClass (key.root) + degree0Based, 0, 127);
        const std::array<int, 4> offsets { 0, 4, 7, 10 };
        for (int i = 0; i < count; ++i)
            outNotes[static_cast<std::size_t> (i)] =
                std::clamp (rootMidi + offsets[static_cast<std::size_t> (i)], 0, 127);
        return count;
    }

    // Stack diatonic thirds (every 2 scale degrees; for pentatonic step by 2 degrees too)
    for (int i = 0; i < count; ++i)
        outNotes[static_cast<std::size_t> (i)] = degreeToMidi (baseOctave, degree0Based + i * 2, key);
    return count;
}

std::uint16_t MusicTheory::pitchClassMaskFromNotes (const int* notes, int count) noexcept
{
    std::uint16_t mask = 0;
    if (notes == nullptr || count <= 0)
        return mask;
    for (int i = 0; i < count; ++i)
        mask = static_cast<std::uint16_t> (mask | static_cast<std::uint16_t> (1u << pitchClass (notes[i])));
    return mask;
}
} // namespace subforge::theory
