#include "theory/PatternModel.h"

#include "theory/DeterministicRng.h"

#include <algorithm>
#include <cmath>

namespace subforge::theory
{
namespace
{
int wrapIdx (int index, int length) noexcept
{
    const int safeLen = std::clamp (length, 1, kMaxPatternSteps);
    const int m = index % safeLen;
    return m < 0 ? m + safeLen : m;
}
} // namespace

void PatternSnapshot::setAllLaneLengths (int len) noexcept
{
    const int c = std::clamp (len, 1, kMaxPatternSteps);
    patternLength = c;
    pitchLength = c;
    rhythmLength = c;
    velocityLength = c;
    gateLength = c;
    octaveLength = c;
    ratchetLength = c;
    probabilityLength = c;
}

void PatternSnapshot::clampAll() noexcept
{
    patternLength = std::clamp (patternLength, 1, kMaxPatternSteps);
    pitchLength = std::clamp (pitchLength, 1, kMaxPatternSteps);
    rhythmLength = std::clamp (rhythmLength, 1, kMaxPatternSteps);
    velocityLength = std::clamp (velocityLength, 1, kMaxPatternSteps);
    gateLength = std::clamp (gateLength, 1, kMaxPatternSteps);
    octaveLength = std::clamp (octaveLength, 1, kMaxPatternSteps);
    ratchetLength = std::clamp (ratchetLength, 1, kMaxPatternSteps);
    probabilityLength = std::clamp (probabilityLength, 1, kMaxPatternSteps);

    for (auto& st : steps)
    {
        st.midiNote = std::clamp (st.midiNote, 0, 127);
        st.type =
            static_cast<StepType> (std::clamp (static_cast<int> (st.type), 0, static_cast<int> (StepType::count) - 1));
        st.octaveOffset = std::clamp (st.octaveOffset, -2, 2);
        st.velocity = std::clamp (st.velocity, 1, 127);
        st.gate = std::clamp (st.gate, 0.05f, 1.0f);
        st.ratchet = std::clamp (st.ratchet, 1, 4);
        st.probability = std::clamp (st.probability, 0, 100);
        st.microTimingNorm = std::clamp (st.microTimingNorm, -0.15f, 0.15f);
    }
}

void PatternSnapshot::quantizeAllToScale (KeySignature key) noexcept
{
    for (auto& st : steps)
        st.midiNote = MusicTheory::quantizeToScale (st.midiNote, key);
}

int PatternSnapshot::pitchAt (int stepIndex) const noexcept
{
    return steps[static_cast<std::size_t> (wrapIdx (stepIndex, pitchLength))].midiNote;
}

StepType PatternSnapshot::stepTypeAt (int stepIndex) const noexcept
{
    return steps[static_cast<std::size_t> (wrapIdx (stepIndex, rhythmLength))].type;
}

int PatternSnapshot::velocityAt (int stepIndex) const noexcept
{
    return steps[static_cast<std::size_t> (wrapIdx (stepIndex, velocityLength))].velocity;
}

float PatternSnapshot::gateAt (int stepIndex) const noexcept
{
    return steps[static_cast<std::size_t> (wrapIdx (stepIndex, gateLength))].gate;
}

int PatternSnapshot::octaveOffsetAt (int stepIndex) const noexcept
{
    return steps[static_cast<std::size_t> (wrapIdx (stepIndex, octaveLength))].octaveOffset;
}

int PatternSnapshot::ratchetAt (int stepIndex) const noexcept
{
    return steps[static_cast<std::size_t> (wrapIdx (stepIndex, ratchetLength))].ratchet;
}

int PatternSnapshot::probabilityAt (int stepIndex) const noexcept
{
    return steps[static_cast<std::size_t> (wrapIdx (stepIndex, probabilityLength))].probability;
}

float PatternSnapshot::microTimingAt (int stepIndex) const noexcept
{
    return steps[static_cast<std::size_t> (wrapIdx (stepIndex, rhythmLength))].microTimingNorm;
}

juce::ValueTree PatternSnapshot::toValueTree() const
{
    juce::ValueTree tree ("ArpSeqPattern");
    tree.setProperty ("seed", static_cast<juce::int64> (seed), nullptr);
    tree.setProperty ("patternLength", patternLength, nullptr);
    tree.setProperty ("pitchLength", pitchLength, nullptr);
    tree.setProperty ("rhythmLength", rhythmLength, nullptr);
    tree.setProperty ("velocityLength", velocityLength, nullptr);
    tree.setProperty ("gateLength", gateLength, nullptr);
    tree.setProperty ("octaveLength", octaveLength, nullptr);
    tree.setProperty ("ratchetLength", ratchetLength, nullptr);
    tree.setProperty ("probabilityLength", probabilityLength, nullptr);

    for (int i = 0; i < kMaxPatternSteps; ++i)
    {
        const auto& st = steps[static_cast<std::size_t> (i)];
        juce::ValueTree node ("Step");
        node.setProperty ("i", i, nullptr);
        node.setProperty ("n", st.midiNote, nullptr);
        node.setProperty ("t", static_cast<int> (st.type), nullptr);
        node.setProperty ("o", st.octaveOffset, nullptr);
        node.setProperty ("v", st.velocity, nullptr);
        node.setProperty ("g", static_cast<double> (st.gate), nullptr);
        node.setProperty ("r", st.ratchet, nullptr);
        node.setProperty ("p", st.probability, nullptr);
        node.setProperty ("m", static_cast<double> (st.microTimingNorm), nullptr);
        node.setProperty ("l", st.locked, nullptr);
        tree.appendChild (node, nullptr);
    }

    return tree;
}

void PatternSnapshot::fromValueTree (const juce::ValueTree& tree)
{
    if (! tree.isValid() || ! tree.hasType ("ArpSeqPattern"))
        return;

    seed = static_cast<std::uint32_t> (static_cast<juce::int64> (tree.getProperty ("seed", 0x5f01b455)));
    patternLength = static_cast<int> (tree.getProperty ("patternLength", 16));
    pitchLength = static_cast<int> (tree.getProperty ("pitchLength", patternLength));
    rhythmLength = static_cast<int> (tree.getProperty ("rhythmLength", patternLength));
    velocityLength = static_cast<int> (tree.getProperty ("velocityLength", patternLength));
    gateLength = static_cast<int> (tree.getProperty ("gateLength", patternLength));
    octaveLength = static_cast<int> (tree.getProperty ("octaveLength", patternLength));
    ratchetLength = static_cast<int> (tree.getProperty ("ratchetLength", patternLength));
    probabilityLength = static_cast<int> (tree.getProperty ("probabilityLength", patternLength));

    for (int c = 0; c < tree.getNumChildren(); ++c)
    {
        const auto child = tree.getChild (c);
        if (! child.hasType ("Step"))
            continue;
        const int idx = static_cast<int> (child.getProperty ("i", -1));
        if (idx < 0 || idx >= kMaxPatternSteps)
            continue;

        auto& st = steps[static_cast<std::size_t> (idx)];
        st.midiNote = static_cast<int> (child.getProperty ("n", 48));
        st.type = static_cast<StepType> (static_cast<int> (child.getProperty ("t", 0)));
        st.octaveOffset = static_cast<int> (child.getProperty ("o", 0));
        st.velocity = static_cast<int> (child.getProperty ("v", 100));
        st.gate = static_cast<float> (static_cast<double> (child.getProperty ("g", 0.75)));
        st.ratchet = static_cast<int> (child.getProperty ("r", 1));
        st.probability = static_cast<int> (child.getProperty ("p", 100));
        st.microTimingNorm = static_cast<float> (static_cast<double> (child.getProperty ("m", 0.0)));
        st.locked = static_cast<bool> (child.getProperty ("l", false));
    }

    clampAll();
    ++revision;
}

juce::MidiFile PatternSnapshot::exportToMidiFile (SeqRate rate, float swing01, float globalGateScale, double bpm,
                                                  bool deterministicProbability) const
{
    constexpr short tpq = 960;
    juce::MidiFile file;
    file.setTicksPerQuarterNote (tpq);

    juce::MidiMessageSequence track;
    const double safeBpm = std::clamp (bpm, 20.0, 300.0);
    track.addEvent (juce::MidiMessage::tempoMetaEvent (static_cast<int> (std::llround (60000000.0 / safeBpm))), 0.0);

    const double stepQ = stepLengthQuarterNotes (rate);
    const double stepTicks = stepQ * static_cast<double> (tpq);
    const double clampedSwing = static_cast<double> (std::clamp (swing01, 0.0f, 0.75f));
    const double gateMul = static_cast<double> (std::clamp (globalGateScale, 0.05f, 1.5f));
    const int totalSteps = std::clamp (patternLength, 1, kMaxPatternSteps);

    int activeNote = -1;
    double activeNoteOffTick = -1.0;

    auto flushActive = [&] (double offTick)
    {
        if (activeNote >= 0)
        {
            const double safeOff = std::max (0.0, offTick);
            track.addEvent (juce::MidiMessage::noteOff (1, activeNote), safeOff);
            activeNote = -1;
            activeNoteOffTick = -1.0;
        }
    };

    for (int s = 0; s < totalSteps; ++s)
    {
        const double swingOffset = (s % 2 == 1) ? (clampedSwing * 0.5 * stepTicks) : 0.0;
        const double microOffset = static_cast<double> (microTimingAt (s)) * stepTicks;
        const double stepStart = std::max (0.0, static_cast<double> (s) * stepTicks + swingOffset + microOffset);
        const double nextStepStart = static_cast<double> (s + 1) * stepTicks;

        const auto type = stepTypeAt (s);
        if (type == StepType::rest)
        {
            if (activeNote >= 0 && activeNoteOffTick <= stepStart)
                flushActive (activeNoteOffTick);
            continue;
        }

        if (type == StepType::tie)
        {
            if (activeNote >= 0)
            {
                const double extGate = std::clamp (static_cast<double> (gateAt (s)) * gateMul, 0.05, 0.99);
                activeNoteOffTick = std::max (activeNoteOffTick, stepStart + extGate * stepTicks);
            }
            continue;
        }

        const int prob = probabilityAt (s);
        if (deterministicProbability && prob < 100)
        {
            const float roll = DeterministicRng::hashToFloat (seed, static_cast<std::uint32_t> (s), 0u) * 100.0f;
            if (roll >= static_cast<float> (prob))
            {
                if (activeNote >= 0 && activeNoteOffTick <= stepStart)
                    flushActive (activeNoteOffTick);
                continue;
            }
        }

        const int note = std::clamp (pitchAt (s) + octaveOffsetAt (s) * 12, 0, 127);
        const auto vel = static_cast<juce::uint8> (std::clamp (velocityAt (s), 1, 127));
        const int ratchets = std::clamp (ratchetAt (s), 1, 4);
        const double subStepTicks = stepTicks / static_cast<double> (ratchets);
        const double gateFrac = std::clamp (static_cast<double> (gateAt (s)) * gateMul, 0.05, 0.99);

        if (activeNote >= 0)
        {
            if (type == StepType::slide)
            {
                // Legato overlap: new NoteOn fires first, previous NoteOff fires shortly after.
                const double overlapEnd = std::min (nextStepStart - 1.0, stepStart + std::max (8.0, stepTicks * 0.08));
                track.addEvent (juce::MidiMessage::noteOn (1, note, vel), stepStart);
                track.addEvent (juce::MidiMessage::noteOff (1, activeNote), overlapEnd);
                activeNote = note;
                activeNoteOffTick = stepStart + gateFrac * stepTicks;
                continue;
            }
            flushActive (std::min (activeNoteOffTick, std::max (0.0, stepStart - 1.0)));
        }

        for (int r = 0; r < ratchets; ++r)
        {
            const double subStart = stepStart + static_cast<double> (r) * subStepTicks;
            const double subDur = std::max (4.0, subStepTicks * gateFrac);
            const double subEnd = subStart + subDur;

            track.addEvent (juce::MidiMessage::noteOn (1, note, vel), subStart);
            if (r + 1 < ratchets)
            {
                track.addEvent (juce::MidiMessage::noteOff (1, note), subEnd);
            }
            else
            {
                activeNote = note;
                activeNoteOffTick = subEnd;
            }
        }
    }

    flushActive (activeNoteOffTick > 0.0 ? activeNoteOffTick : static_cast<double> (totalSteps) * stepTicks);
    track.sort();
    track.updateMatchedPairs();
    file.addTrack (track);
    return file;
}
} // namespace subforge::theory
