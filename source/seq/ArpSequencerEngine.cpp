#include "seq/ArpSequencerEngine.h"

#include <algorithm>
#include <cmath>

namespace subforge::seq
{
namespace
{
int progressionDegreeForBar (ChordProgressionPreset preset, int barIndex) noexcept
{
    const int bar = ((barIndex % 4) + 4) % 4;
    switch (preset)
    {
        case ChordProgressionPreset::off:
        case ChordProgressionPreset::tonicDrone:
            return 0;
        case ChordProgressionPreset::darkMinor:
        {
            constexpr std::array<int, 4> degs { 0, 5, 2, 6 }; // i - VI - III - VII
            return degs[static_cast<std::size_t> (bar)];
        }
        case ChordProgressionPreset::phrygianRave:
        {
            constexpr std::array<int, 4> degs { 0, 1, 0, 6 }; // i - bII - i - bVII
            return degs[static_cast<std::size_t> (bar)];
        }
        case ChordProgressionPreset::anthemFour:
        {
            constexpr std::array<int, 4> degs { 0, 5, 3, 4 }; // i - VI - iv - V
            return degs[static_cast<std::size_t> (bar)];
        }
        case ChordProgressionPreset::count:
            break;
    }
    return 0;
}
} // namespace

ArpSequencerEngine::ArpSequencerEngine()
{
    theory::PatternSnapshot def;
    def.setAllLaneLengths (16);
    const std::array<int, 16> initNotes { 48, 48, 55, 48, 51, 55, 58, 55, 48, 51, 55, 53, 51, 50, 48, 55 };
    for (int i = 0; i < 16; ++i)
    {
        auto& st = def.steps[static_cast<std::size_t> (i)];
        st.midiNote = initNotes[static_cast<std::size_t> (i)];
        st.type = (i % 4 == 2 && i != 2) ? theory::StepType::rest : theory::StepType::active;
        st.velocity = (i % 4 == 0) ? 112 : 92;
        st.gate = 0.72f;
        st.ratchet = 1;
        st.probability = 100;
    }
    patternBuffers[0] = def;
    patternBuffers[1] = def;
}

void ArpSequencerEngine::prepare (double sampleRate, int /*maxBlockSize*/) noexcept
{
    currentSampleRate = std::max (8000.0, sampleRate);
    reset();
}

void ArpSequencerEngine::reset() noexcept
{
    heldCount = 0;
    heldOrderCounter = 0;
    for (auto& a : activeNotes)
        a.active = false;
    clearPendingEvents();
    internalPpq = 0.0;
    lastPpqEnd = -1.0;
    lastTriggeredStepAbs = -1;
    lastSoundingNote = -1;
    wasPlaying = false;
    telemetryStep.store (-1, std::memory_order_relaxed);
    telemetryPlayhead.store (0.0f, std::memory_order_relaxed);
    telemetryNotesLo.store (0, std::memory_order_relaxed);
    telemetryNotesHi.store (0, std::memory_order_relaxed);
    telemetryChordMask.store (0, std::memory_order_relaxed);
}

void ArpSequencerEngine::publishPattern (const theory::PatternSnapshot& snapshot) noexcept
{
    const int cur = activePatternIndex.load (std::memory_order_relaxed);
    const int next = 1 - cur;
    patternBuffers[static_cast<std::size_t> (next)] = snapshot;
    patternBuffers[static_cast<std::size_t> (next)].clampAll();
    activePatternIndex.store (next, std::memory_order_release);
}

theory::PatternSnapshot ArpSequencerEngine::getPatternSnapshot() const noexcept
{
    const int cur = activePatternIndex.load (std::memory_order_acquire);
    return patternBuffers[static_cast<std::size_t> (cur)];
}

void ArpSequencerEngine::requestPanicAndReset() noexcept
{
    panicCounter.fetch_add (1u, std::memory_order_release);
}

bool ArpSequencerEngine::isMidiNoteSounding (int midiNote) const noexcept
{
    if (midiNote < 0 || midiNote > 127)
        return false;
    if (midiNote < 64)
        return (telemetryNotesLo.load (std::memory_order_relaxed) & (1ull << midiNote)) != 0;
    return (telemetryNotesHi.load (std::memory_order_relaxed) & (1ull << (midiNote - 64))) != 0;
}

int ArpSequencerEngine::getActiveSoundingCount() const noexcept
{
    int cnt = 0;
    for (const auto& a : activeNotes)
        if (a.active)
            ++cnt;
    return cnt;
}

void ArpSequencerEngine::addHeldNote (int note, int velocity) noexcept
{
    for (int i = 0; i < heldCount; ++i)
    {
        if (heldNotes[static_cast<std::size_t> (i)].note == note)
        {
            heldNotes[static_cast<std::size_t> (i)].velocity = velocity;
            return;
        }
    }
    if (heldCount < kMaxHeldNotes)
    {
        heldNotes[static_cast<std::size_t> (heldCount++)] = { note, velocity, ++heldOrderCounter };
    }
    else
    {
        // Replace oldest held note
        int oldestIdx = 0;
        for (int i = 1; i < kMaxHeldNotes; ++i)
            if (heldNotes[static_cast<std::size_t> (i)].order < heldNotes[static_cast<std::size_t> (oldestIdx)].order)
                oldestIdx = i;
        heldNotes[static_cast<std::size_t> (oldestIdx)] = { note, velocity, ++heldOrderCounter };
    }
}

void ArpSequencerEngine::removeHeldNote (int note) noexcept
{
    for (int i = 0; i < heldCount; ++i)
    {
        if (heldNotes[static_cast<std::size_t> (i)].note == note)
        {
            for (int j = i; j + 1 < heldCount; ++j)
                heldNotes[static_cast<std::size_t> (j)] = heldNotes[static_cast<std::size_t> (j + 1)];
            --heldCount;
            return;
        }
    }
}

void ArpSequencerEngine::handleIncomingMidi (const juce::MidiBuffer& inMidi, juce::MidiBuffer& outMidi,
                                             bool passThroughNotes) noexcept
{
    for (const auto metadata : inMidi)
    {
        const auto msg = metadata.getMessage();
        const int pos = metadata.samplePosition;

        if (msg.isNoteOn())
        {
            addHeldNote (msg.getNoteNumber(), std::max (1, static_cast<int> (msg.getVelocity())));
            if (passThroughNotes)
                outMidi.addEvent (msg, pos);
        }
        else if (msg.isNoteOff())
        {
            removeHeldNote (msg.getNoteNumber());
            if (passThroughNotes)
                outMidi.addEvent (msg, pos);
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            heldCount = 0;
            flushAllActiveNotes (outMidi, pos);
            clearPendingEvents();
            outMidi.addEvent (msg, pos);
        }
        else
        {
            // Pass through pitch wheel, mod wheel, aftertouch, CC, etc.
            outMidi.addEvent (msg, pos);
        }
    }
}

void ArpSequencerEngine::clearPendingEvents() noexcept
{
    for (auto& ev : pendingEvents)
        ev.active = false;
}

void ArpSequencerEngine::flushAllActiveNotes (juce::MidiBuffer& outMidi, int sampleOffset) noexcept
{
    const int safeOffset = std::max (0, sampleOffset);
    for (auto& a : activeNotes)
    {
        if (a.active)
        {
            outMidi.addEvent (juce::MidiMessage::noteOff (a.channel, a.note), safeOffset);
            a.active = false;
            a.samplesRemaining = 0;
        }
    }
    lastSoundingNote = -1;
    publishNoteBitmask();
}

void ArpSequencerEngine::schedulePendingEvent (const PendingEvent& ev) noexcept
{
    for (auto& slot : pendingEvents)
    {
        if (! slot.active)
        {
            slot = ev;
            slot.active = true;
            return;
        }
    }
}

void ArpSequencerEngine::triggerNoteOn (juce::MidiBuffer& outMidi, int sampleOffset, int note, int velocity,
                                        int gateSamples, bool isSlide) noexcept
{
    const int clampedNote = std::clamp (note, 0, 127);
    const auto clampedVel = static_cast<juce::uint8> (std::clamp (velocity, 1, 127));
    const int safeGate = std::max (16, gateSamples);
    const int safePos = std::max (0, sampleOffset);

    if (isSlide && lastSoundingNote >= 0 && lastSoundingNote != clampedNote)
    {
        // Legato slide: fire new NoteOn first, shorten previous note to overlap briefly (~8 ms)
        const int overlapSamples = std::max (32, static_cast<int> (currentSampleRate * 0.008));
        for (auto& a : activeNotes)
            if (a.active && a.note == lastSoundingNote)
                a.samplesRemaining = std::min (a.samplesRemaining, safePos + overlapSamples);
    }
    else
    {
        // Retriggering the same pitch? Send clean NoteOff first to avoid stuck voice
        for (auto& a : activeNotes)
        {
            if (a.active && a.note == clampedNote)
            {
                outMidi.addEvent (juce::MidiMessage::noteOff (a.channel, a.note), safePos);
                a.active = false;
                a.samplesRemaining = 0;
            }
        }
    }

    outMidi.addEvent (juce::MidiMessage::noteOn (1, clampedNote, clampedVel), safePos);
    lastSoundingNote = clampedNote;

    // Record in fixed-size active tracker (total countdown from block start = safePos + safeGate)
    int slotIdx = -1;
    for (int i = 0; i < kMaxActiveNotes; ++i)
    {
        if (! activeNotes[static_cast<std::size_t> (i)].active)
        {
            slotIdx = i;
            break;
        }
    }
    if (slotIdx < 0)
    {
        // Steal note with least remaining time
        slotIdx = 0;
        for (int i = 1; i < kMaxActiveNotes; ++i)
            if (activeNotes[static_cast<std::size_t> (i)].samplesRemaining <
                activeNotes[static_cast<std::size_t> (slotIdx)].samplesRemaining)
                slotIdx = i;
        auto& stolen = activeNotes[static_cast<std::size_t> (slotIdx)];
        outMidi.addEvent (juce::MidiMessage::noteOff (stolen.channel, stolen.note), safePos);
    }

    activeNotes[static_cast<std::size_t> (slotIdx)] = { true, clampedNote, 1, safePos + safeGate };
    publishNoteBitmask();
}

void ArpSequencerEngine::extendSoundingNote (int extraSamples) noexcept
{
    if (lastSoundingNote < 0 || extraSamples <= 0)
        return;
    for (auto& a : activeNotes)
        if (a.active && a.note == lastSoundingNote)
            a.samplesRemaining = std::max (a.samplesRemaining, extraSamples);
}

void ArpSequencerEngine::advanceActiveNotes (juce::MidiBuffer& outMidi, int numSamples) noexcept
{
    bool changed = false;
    for (auto& a : activeNotes)
    {
        if (! a.active)
            continue;
        if (a.samplesRemaining < numSamples)
        {
            const int offPos = std::clamp (a.samplesRemaining, 0, std::max (0, numSamples - 1));
            outMidi.addEvent (juce::MidiMessage::noteOff (a.channel, a.note), offPos);
            if (a.note == lastSoundingNote)
                lastSoundingNote = -1;
            a.active = false;
            a.samplesRemaining = 0;
            changed = true;
        }
        else
        {
            a.samplesRemaining -= numSamples;
        }
    }
    if (changed)
        publishNoteBitmask();
}

void ArpSequencerEngine::advancePendingEvents (juce::MidiBuffer& outMidi, int numSamples) noexcept
{
    for (auto& ev : pendingEvents)
    {
        if (! ev.active)
            continue;
        if (ev.samplesUntilFire < numSamples)
        {
            const int pos = std::clamp (ev.samplesUntilFire, 0, std::max (0, numSamples - 1));
            if (ev.isNoteOn)
                triggerNoteOn (outMidi, pos, ev.note, ev.velocity, ev.gateSamples, ev.isSlide);
            else
                outMidi.addEvent (juce::MidiMessage::noteOff (ev.channel, ev.note), pos);
            ev.active = false;
        }
        else
        {
            ev.samplesUntilFire -= numSamples;
        }
    }
}

int ArpSequencerEngine::buildArpNotePool (const ArpSeqParams& params, int barIndex,
                                          std::array<int, 64>& outPool) const noexcept
{
    std::array<int, kMaxHeldNotes> baseNotes {};
    int baseCount = 0;

    if (heldCount > 0)
    {
        for (int i = 0; i < heldCount; ++i)
            baseNotes[static_cast<std::size_t> (baseCount++)] = heldNotes[static_cast<std::size_t> (i)].note;
    }
    else if (params.chordProgression != ChordProgressionPreset::off)
    {
        std::array<int, 4> chord {};
        const int deg = progressionDegreeForBar (params.chordProgression, barIndex);
        const int cnt = theory::MusicTheory::buildDiatonicChord (params.key, deg, 3, true, chord);
        for (int i = 0; i < cnt; ++i)
            baseNotes[static_cast<std::size_t> (baseCount++)] = chord[static_cast<std::size_t> (i)];
    }

    if (baseCount == 0)
        return 0;

    // Sort ascending for all directions except OrderPlayed
    if (params.arpDirection != ArpDirection::orderPlayed)
        std::sort (baseNotes.begin(), baseNotes.begin() + baseCount);

    const int octaves = std::clamp (params.octaveRange, 1, 4);
    int poolCount = 0;
    for (int oct = 0; oct < octaves; ++oct)
    {
        for (int i = 0; i < baseCount && poolCount < 64; ++i)
        {
            const int n = baseNotes[static_cast<std::size_t> (i)] + oct * 12;
            if (n >= 0 && n <= 127)
                outPool[static_cast<std::size_t> (poolCount++)] = n;
        }
    }
    return poolCount;
}

int ArpSequencerEngine::selectArpNote (const std::array<int, 64>& pool, int poolCount, int stepIndex,
                                       const theory::PatternSnapshot& pat, const ArpSeqParams& params) const noexcept
{
    if (poolCount <= 0)
        return 48;
    if (poolCount == 1)
        return pool[0];

    const int s = std::max (0, stepIndex);
    switch (params.arpDirection)
    {
        case ArpDirection::up:
        case ArpDirection::orderPlayed:
            return pool[static_cast<std::size_t> (s % poolCount)];

        case ArpDirection::down:
            return pool[static_cast<std::size_t> ((poolCount - 1) - (s % poolCount))];

        case ArpDirection::upDown:
        {
            const int span = std::max (1, poolCount * 2 - 2);
            const int pos = s % span;
            const int idx = pos < poolCount ? pos : (span - pos);
            return pool[static_cast<std::size_t> (std::clamp (idx, 0, poolCount - 1))];
        }

        case ArpDirection::converge:
        {
            const int pos = s % poolCount;
            const int idx = (pos % 2 == 0) ? (pos / 2) : (poolCount - 1 - pos / 2);
            return pool[static_cast<std::size_t> (std::clamp (idx, 0, poolCount - 1))];
        }

        case ArpDirection::diverge:
        {
            const int pos = s % poolCount;
            const int mid = poolCount / 2;
            const int offset = (pos + 1) / 2;
            const int idx = (pos % 2 == 0) ? (mid - offset) : (mid + offset - (poolCount % 2 == 0 ? 1 : 0));
            return pool[static_cast<std::size_t> (std::clamp (idx, 0, poolCount - 1))];
        }

        case ArpDirection::pedalRoot:
        {
            // Alternates pedal/thumb root note (pool[0]) with upper notes 1..poolCount-1
            const int upperCount = poolCount - 1;
            if (s % 2 == 0)
                return pool[0];
            const int upperIdx = 1 + ((s / 2) % upperCount);
            return pool[static_cast<std::size_t> (upperIdx)];
        }

        case ArpDirection::customPattern:
        {
            // Map pattern's polymetric pitch lane into pool index
            const int rawPitch = pat.pitchAt (s);
            const int idx = ((rawPitch - 48) % poolCount + poolCount) % poolCount;
            return pool[static_cast<std::size_t> (idx)];
        }

        case ArpDirection::count:
            break;
    }
    return pool[0];
}

void ArpSequencerEngine::triggerStep (const theory::PatternSnapshot& pat, const ArpSeqParams& params, int stepIndex,
                                      int cycleIndex, int barIndex, int baseSampleOffset, int stepDurationSamples,
                                      int blockSamples, juce::MidiBuffer& outMidi) noexcept
{
    const auto type = pat.stepTypeAt (stepIndex);
    if (type == theory::StepType::rest)
        return;

    const float gateFrac = std::clamp (pat.gateAt (stepIndex) * params.gateScale, 0.05f, 0.99f);

    if (type == theory::StepType::tie)
    {
        extendSoundingNote (baseSampleOffset + static_cast<int> (static_cast<float> (stepDurationSamples) * gateFrac));
        return;
    }

    const int prob = pat.probabilityAt (stepIndex);
    if (prob < 100)
    {
        const float roll =
            (params.deterministicProb
                 ? theory::DeterministicRng::hashToFloat (pat.seed, static_cast<std::uint32_t> (stepIndex),
                                                          static_cast<std::uint32_t> (cycleIndex))
                 : liveRng.nextFloat()) *
            100.0f;
        if (roll >= static_cast<float> (prob))
            return;
    }

    int targetNote = 48;
    if (params.mode == ArpSeqMode::arpeggiator)
    {
        std::array<int, 64> pool {};
        const int poolCount = buildArpNotePool (params, barIndex, pool);
        if (poolCount <= 0)
            return;
        telemetryChordMask.store (theory::MusicTheory::pitchClassMaskFromNotes (pool.data(), std::min (poolCount, 8)),
                                  std::memory_order_relaxed);
        targetNote = selectArpNote (pool, poolCount, stepIndex, pat, params);
    }
    else
    {
        targetNote = pat.pitchAt (stepIndex);
        // Optional root transposition if user holds a key on MIDI keyboard in Sequencer mode
        if (heldCount > 0)
        {
            const int heldRoot = heldNotes[0].note;
            const int keyCenter = 48 + theory::MusicTheory::pitchClass (params.key.root);
            const int delta = heldRoot - keyCenter;
            targetNote = theory::MusicTheory::quantizeToScale (targetNote + delta, params.key);
        }
        telemetryChordMask.store (0, std::memory_order_relaxed);
    }

    const int octOffset = pat.octaveOffsetAt (stepIndex);
    targetNote = std::clamp (targetNote + octOffset * 12, 0, 127);

    const int velocity = pat.velocityAt (stepIndex);
    const int ratchets = std::clamp (pat.ratchetAt (stepIndex), 1, 4);
    const int microSamples =
        static_cast<int> (std::lround (pat.microTimingAt (stepIndex) * static_cast<float> (stepDurationSamples)));
    const int subStepSamples = std::max (32, stepDurationSamples / ratchets);
    const int subGateSamples = std::max (16, static_cast<int> (static_cast<float> (subStepSamples) * gateFrac));

    for (int r = 0; r < ratchets; ++r)
    {
        const int evSample = std::max (0, baseSampleOffset + microSamples + r * subStepSamples);
        const bool isSlide = (r == 0 && type == theory::StepType::slide);
        if (evSample < blockSamples)
        {
            triggerNoteOn (outMidi, evSample, targetNote, velocity, subGateSamples, isSlide);
        }
        else
        {
            PendingEvent pe;
            pe.active = true;
            pe.isNoteOn = true;
            pe.note = targetNote;
            pe.velocity = velocity;
            pe.channel = 1;
            pe.samplesUntilFire = evSample;
            pe.gateSamples = subGateSamples;
            pe.isSlide = isSlide;
            schedulePendingEvent (pe);
        }
    }
}

void ArpSequencerEngine::publishNoteBitmask() noexcept
{
    std::uint64_t lo = 0;
    std::uint64_t hi = 0;
    for (const auto& a : activeNotes)
    {
        if (! a.active)
            continue;
        if (a.note < 64)
            lo |= (1ull << a.note);
        else
            hi |= (1ull << (a.note - 64));
    }
    telemetryNotesLo.store (lo, std::memory_order_relaxed);
    telemetryNotesHi.store (hi, std::memory_order_relaxed);
}

void ArpSequencerEngine::processBlock (const juce::MidiBuffer& inMidi, juce::MidiBuffer& outMidi, int numSamples,
                                       const ArpSeqParams& params, const TransportInfo& transport) noexcept
{
    outMidi.clear();
    if (numSamples <= 0)
        return;

    // Handle external panic / reset requests atomically
    const auto curPanic = panicCounter.load (std::memory_order_acquire);
    if (curPanic != lastSeenPanic)
    {
        lastSeenPanic = curPanic;
        flushAllActiveNotes (outMidi, 0);
        clearPendingEvents();
        lastTriggeredStepAbs = -1;
        internalPpq = 0.0;
    }

    // Handle bypass transition cleanly (stuck-note safe!)
    if (! params.enabled)
    {
        if (wasEnabled)
        {
            flushAllActiveNotes (outMidi, 0);
            clearPendingEvents();
            wasEnabled = false;
            wasPlaying = false;
            telemetryStep.store (-1, std::memory_order_relaxed);
        }
        handleIncomingMidi (inMidi, outMidi, true);
        return;
    }

    // Flush active notes if key, scale, or mode changed mid-note
    if (wasEnabled && (params.key != lastKey || params.mode != lastMode))
    {
        flushAllActiveNotes (outMidi, 0);
        clearPendingEvents();
    }
    wasEnabled = true;
    lastKey = params.key;
    lastMode = params.mode;

    // Update held notes & pass through non-note MIDI (CC, pitch wheel, aftertouch)
    handleIncomingMidi (inMidi, outMidi, false);

    // Determine active clock source: Host PPQ sync vs internal standalone clock
    const bool useHostSync = params.syncToHost && transport.hasPpq;
    const bool running = useHostSync ? transport.isPlaying : true;

    if (! running)
    {
        if (wasPlaying)
        {
            flushAllActiveNotes (outMidi, 0);
            clearPendingEvents();
            wasPlaying = false;
            lastTriggeredStepAbs = -1;
            lastPpqEnd = -1.0;
            telemetryStep.store (-1, std::memory_order_relaxed);
        }
        return;
    }

    // Process pending cross-block ratchet triggers and active note NoteOff countdowns
    advancePendingEvents (outMidi, numSamples);

    const double safeBpm = std::clamp (transport.bpm, 20.0, 300.0);
    const double ppqPerSample = safeBpm / (60.0 * currentSampleRate);
    const double blockPpqLen = ppqPerSample * static_cast<double> (numSamples);

    double blockStartPpq = 0.0;
    if (useHostSync)
    {
        blockStartPpq = std::max (0.0, transport.ppqPosition);
        // Detect DAW loop jump or seek
        if (lastPpqEnd >= 0.0 && std::abs (blockStartPpq - lastPpqEnd) > 0.05)
        {
            flushAllActiveNotes (outMidi, 0);
            clearPendingEvents();
            lastTriggeredStepAbs = -1;
        }
        lastPpqEnd = blockStartPpq + blockPpqLen;
    }
    else
    {
        blockStartPpq = internalPpq;
        internalPpq += blockPpqLen;
    }

    wasPlaying = true;

    const auto& pat = patternBuffers[static_cast<std::size_t> (activePatternIndex.load (std::memory_order_acquire))];
    const int patLen = std::clamp (pat.patternLength, 1, theory::kMaxPatternSteps);
    const double stepPpq = theory::stepLengthQuarterNotes (params.rate);
    const double blockEndPpq = blockStartPpq + blockPpqLen;
    const double clampedSwing = static_cast<double> (std::clamp (params.swing, 0.0f, 0.75f));
    const int stepDurationSamples = std::max (64, static_cast<int> (std::lround (stepPpq / ppqPerSample)));
    const double beatsPerBar = std::max (1.0, static_cast<double> (transport.timeSigNum) *
                                                  (4.0 / std::max (1.0, static_cast<double> (transport.timeSigDen))));

    // Iterate every absolute step whose swung start falls inside [blockStartPpq, blockEndPpq)
    const int firstCandidate = std::max (0, static_cast<int> (std::floor (blockStartPpq / stepPpq)) - 1);
    const int lastCandidate = static_cast<int> (std::floor (blockEndPpq / stepPpq)) + 1;

    for (int absStep = firstCandidate; absStep <= lastCandidate; ++absStep)
    {
        if (absStep == lastTriggeredStepAbs)
            continue;

        const double swingOffsetPpq = (absStep % 2 == 1) ? (clampedSwing * 0.5 * stepPpq) : 0.0;
        const double stepStartPpq = static_cast<double> (absStep) * stepPpq + swingOffsetPpq;

        if (stepStartPpq >= blockStartPpq && stepStartPpq < blockEndPpq)
        {
            const int sampleOffset = std::clamp (
                static_cast<int> (std::llround ((stepStartPpq - blockStartPpq) / ppqPerSample)), 0, numSamples - 1);
            const int stepInPattern = absStep % patLen;
            const int cycleIndex = absStep / patLen;
            const int barIndex = static_cast<int> (std::floor (stepStartPpq / beatsPerBar));

            triggerStep (pat, params, stepInPattern, cycleIndex, barIndex, sampleOffset, stepDurationSamples,
                         numSamples, outMidi);
            lastTriggeredStepAbs = absStep;
            telemetryStep.store (stepInPattern, std::memory_order_relaxed);
        }
    }

    // Advance active NoteOff timers for this block (after newly triggered notes in this block are registered)
    advanceActiveNotes (outMidi, numSamples);

    // Publish smooth floating-point playhead position in [0, patLen)
    const double exactStep = std::fmod (blockStartPpq / stepPpq, static_cast<double> (patLen));
    telemetryPlayhead.store (static_cast<float> (exactStep < 0.0 ? exactStep + patLen : exactStep),
                             std::memory_order_relaxed);
}
} // namespace subforge::seq
