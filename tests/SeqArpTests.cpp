#include "PluginProcessor.h"
#include "seq/ArpSequencerEngine.h"
#include "theory/DeterministicRng.h"
#include "theory/MelodyGenerator.h"
#include "theory/MusicTheory.h"
#include "theory/PatternModel.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace subforge::theory;

TEST_CASE ("MusicTheory classifies roots, chord tones, scale tones, and out-of-scale notes accurately", "[theory]")
{
    // F# Phrygian: F#, G, A, B, C#, D, E  (root = 6 = F#, chord tones = F#, A, C#, E)
    const KeySignature key { 6, ScaleType::phrygian };
    REQUIRE (MusicTheory::formatKeyName (key) == "F# Phrygian");

    // F#3 = 54
    REQUIRE (MusicTheory::classifyNote (54, key) == NoteRole::root);
    // G3 = 55 (minor 2nd -> scale tone)
    REQUIRE (MusicTheory::classifyNote (55, key) == NoteRole::scaleTone);
    // G#3 = 56 (out of scale)
    REQUIRE (MusicTheory::classifyNote (56, key) == NoteRole::outOfScale);
    // A3 = 57 (minor 3rd -> chord tone)
    REQUIRE (MusicTheory::classifyNote (57, key) == NoteRole::chordTone);
    // C#4 = 61 (perfect 5th -> chord tone)
    REQUIRE (MusicTheory::classifyNote (61, key) == NoteRole::chordTone);
    // E4 = 64 (minor 7th -> chord tone when includeSeventh=true, scaleTone when false)
    REQUIRE (MusicTheory::classifyNote (64, key, true) == NoteRole::chordTone);
    REQUIRE (MusicTheory::classifyNote (64, key, false) == NoteRole::scaleTone);

    // Every scale definition must mark its root as NoteRole::root and have valid degreeCount.
    for (int s = 0; s < static_cast<int> (ScaleType::count); ++s)
    {
        const KeySignature k { 0, static_cast<ScaleType> (s) };
        REQUIRE (MusicTheory::classifyNote (60, k) == NoteRole::root);
        std::array<int, 128> notes {};
        const int cnt = MusicTheory::collectScaleNotes (k, 48, 59, notes);
        REQUIRE (cnt == static_cast<int> (MusicTheory::getScale (k.scale).degreeCount));
    }
}

TEST_CASE ("MusicTheory scale-lock quantization and diatonic transposition stay strictly inside scale", "[theory]")
{
    const KeySignature key { 2, ScaleType::phrygianDominant }; // D Phrygian Dominant: D, Eb, F#, G, A, Bb, C
    for (int midi = 0; midi <= 127; ++midi)
    {
        const int q = MusicTheory::quantizeToScale (midi, key);
        REQUIRE (q >= 0);
        REQUIRE (q <= 127);
        REQUIRE (MusicTheory::isInScale (q, key));
    }

    // D3 = 50 -> +1 degree = Eb3 (51), +2 degrees = F#3 (54), +7 degrees = D4 (62)
    REQUIRE (MusicTheory::transposeDiatonic (50, 1, key) == 51);
    REQUIRE (MusicTheory::transposeDiatonic (50, 2, key) == 54);
    REQUIRE (MusicTheory::transposeDiatonic (50, 7, key) == 62);
    REQUIRE (MusicTheory::transposeDiatonic (62, -7, key) == 50);

    // Diatonic chord on degree 0 (I) in C Major = C, E, G, B
    std::array<int, 4> chord {};
    REQUIRE (MusicTheory::buildDiatonicChord ({ 0, ScaleType::major }, 0, 3, true, chord) == 4);
    REQUIRE (chord[0] == 48);
    REQUIRE (chord[1] == 52);
    REQUIRE (chord[2] == 55);
    REQUIRE (chord[3] == 59);
}

TEST_CASE ("DeterministicRng reproduces identical sequences for identical seeds", "[theory][rng]")
{
    DeterministicRng a (1337u);
    DeterministicRng b (1337u);
    DeterministicRng c (7331u);

    bool differs = false;
    for (int i = 0; i < 64; ++i)
    {
        const auto va = a.nextU32();
        const auto vb = b.nextU32();
        const auto vc = c.nextU32();
        REQUIRE (va == vb);
        if (va != vc)
            differs = true;
    }
    REQUIRE (differs);
}

TEST_CASE ("PatternSnapshot ValueTree round-trip and MIDI export preserve polymetric lanes, ties, and ratchets",
           "[theory][pattern]")
{
    PatternSnapshot src;
    src.seed = 424242u;
    src.patternLength = 16;
    src.pitchLength = 7;
    src.rhythmLength = 16;
    src.ratchetLength = 5;
    src.steps[0] = { 48, StepType::active, 0, 115, 0.8f, 3, 100, 0.02f, true };
    src.steps[1] = { 51, StepType::tie, 0, 90, 0.9f, 1, 100, 0.0f, false };
    src.steps[2] = { 55, StepType::slide, 1, 105, 0.85f, 1, 100, -0.02f, true };
    src.steps[3].type = StepType::rest;

    const auto vt = src.toValueTree();
    PatternSnapshot dst;
    dst.fromValueTree (vt);

    REQUIRE (dst.seed == src.seed);
    REQUIRE (dst.pitchLength == 7);
    REQUIRE (dst.ratchetLength == 5);
    REQUIRE (dst.steps[0].midiNote == 48);
    REQUIRE (dst.steps[0].ratchet == 3);
    REQUIRE (dst.steps[0].locked == true);
    REQUIRE (dst.steps[1].type == StepType::tie);
    REQUIRE (dst.steps[2].type == StepType::slide);
    REQUIRE (dst.steps[2].octaveOffset == 1);
    REQUIRE (dst.steps[3].type == StepType::rest);

    const auto midiFile = dst.exportToMidiFile (SeqRate::sixteenth, 0.25f, 1.0f, 140.0);
    REQUIRE (midiFile.getNumTracks() == 1);
    const auto* track = midiFile.getTrack (0);
    REQUIRE (track != nullptr);
    int noteOns = 0;
    int noteOffs = 0;
    for (int i = 0; i < track->getNumEvents(); ++i)
    {
        const auto& msg = track->getEventPointer (i)->message;
        if (msg.isNoteOn())
            ++noteOns;
        else if (msg.isNoteOff())
            ++noteOffs;
    }
    REQUIRE (noteOns > 0);
    REQUIRE (noteOns == noteOffs);
}

TEST_CASE ("ArpSequencerEngine sample-accurate PPQ timing, ratchets, polymetry, and stuck-note guard", "[seq][rt]")
{
    using namespace subforge::seq;

    ArpSequencerEngine engine;
    constexpr double sr = 48000.0;
    constexpr int blockSize = 512;
    engine.prepare (sr, blockSize);

    // 120 BPM => 1 beat = 0.5s = 24000 samples => 1/16th = 0.25 beat = exactly 6000 samples!
    PatternSnapshot pat;
    pat.setAllLaneLengths (16);
    pat.pitchLength = 3; // Polymetric: 3-step pitch cycle over 16-step pattern!
    pat.steps[0] = { 48, StepType::active, 0, 110, 0.5f, 1, 100, 0.0f, false };
    pat.steps[1] = { 51, StepType::active, 0, 100, 0.5f, 3, 100, 0.0f, false }; // 3x ratchet!
    pat.steps[2] = { 55, StepType::active, 0, 95, 0.5f, 1, 100, 0.0f, false };
    pat.steps[3] = { 60, StepType::active, 0, 100, 0.5f, 1, 100, 0.0f, false };
    engine.publishPattern (pat);

    ArpSeqParams params;
    params.enabled = true;
    params.mode = ArpSeqMode::sequencer;
    params.rate = SeqRate::sixteenth;
    params.syncToHost = true;

    juce::MidiBuffer inMidi;
    juce::MidiBuffer outMidi;

    std::vector<std::pair<int, int>> noteOnLog; // (absSample, midiNote)
    int totalNoteOffs = 0;

    // Render 4 steps = 24000 samples (~47 blocks of 512)
    constexpr int totalBlocks = 48;
    const double ppqPerSample = 120.0 / (60.0 * sr);

    for (int b = 0; b < totalBlocks; ++b)
    {
        TransportInfo tr;
        tr.bpm = 120.0;
        tr.hasPpq = true;
        tr.isPlaying = true;
        tr.ppqPosition = static_cast<double> (b * blockSize) * ppqPerSample;

        engine.processBlock (inMidi, outMidi, blockSize, params, tr);
        for (const auto meta : outMidi)
        {
            const auto msg = meta.getMessage();
            if (msg.isNoteOn())
                noteOnLog.emplace_back (b * blockSize + meta.samplePosition, msg.getNoteNumber());
            else if (msg.isNoteOff())
                ++totalNoteOffs;
        }
    }

    // Step 0 (sample 0, note 48), Step 1 (sample 6000, 3x ratchet on note 51),
    // Step 2 (sample 12000, note 55), Step 3 (sample 18000, polymetric wrap -> pitch[3 % 3] == 48!)
    REQUIRE (noteOnLog.size() >= 6);
    REQUIRE (noteOnLog[0].first == 0);
    REQUIRE (noteOnLog[0].second == 48);
    REQUIRE (noteOnLog[1].first == 6000);
    REQUIRE (noteOnLog[1].second == 51);
    REQUIRE (noteOnLog[2].second == 51); // ratchet 2
    REQUIRE (noteOnLog[3].second == 51); // ratchet 3
    REQUIRE (noteOnLog[4].first == 12000);
    REQUIRE (noteOnLog[4].second == 55);
    REQUIRE (noteOnLog[5].first == 18000);
    REQUIRE (noteOnLog[5].second == 48); // polymetric wrap!

    // Stuck-note guard on transport stop
    TransportInfo stopped;
    stopped.bpm = 120.0;
    stopped.hasPpq = true;
    stopped.isPlaying = false;
    stopped.ppqPosition = static_cast<double> (totalBlocks * blockSize) * ppqPerSample;
    engine.processBlock (inMidi, outMidi, blockSize, params, stopped);
    for (const auto meta : outMidi)
        if (meta.getMessage().isNoteOff())
            ++totalNoteOffs;

    REQUIRE (engine.getActiveSoundingCount() == 0);
    REQUIRE (totalNoteOffs == static_cast<int> (noteOnLog.size()));
}

TEST_CASE ("ArpSequencerEngine supports all 8 arpeggiator modes on incoming MIDI chords", "[seq][arp]")
{
    using namespace subforge::seq;

    for (int d = 0; d < static_cast<int> (ArpDirection::count); ++d)
    {
        ArpSequencerEngine engine;
        engine.prepare (48000.0, 512);

        PatternSnapshot pat;
        pat.setAllLaneLengths (16);
        for (int i = 0; i < 16; ++i)
            pat.steps[static_cast<std::size_t> (i)] = { 48 + (i % 7), StepType::active, 0, 100, 0.5f, 1, 100, 0.0f,
                                                        false };
        engine.publishPattern (pat);

        ArpSeqParams params;
        params.enabled = true;
        params.mode = ArpSeqMode::arpeggiator;
        params.arpDirection = static_cast<ArpDirection> (d);
        params.octaveRange = 1;
        params.rate = SeqRate::sixteenth;
        params.syncToHost = false; // standalone internal clock!

        juce::MidiBuffer inMidi;
        inMidi.addEvent (juce::MidiMessage::noteOn (1, 55, 0.9f), 0); // G3
        inMidi.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0); // C3
        inMidi.addEvent (juce::MidiMessage::noteOn (1, 51, 0.9f), 0); // D#3

        juce::MidiBuffer outMidi;
        std::vector<int> played;
        TransportInfo tr;
        tr.bpm = 120.0;

        for (int b = 0; b < 40; ++b)
        {
            engine.processBlock (b == 0 ? inMidi : juce::MidiBuffer {}, outMidi, 512, params, tr);
            for (const auto meta : outMidi)
                if (meta.getMessage().isNoteOn())
                    played.push_back (meta.getMessage().getNoteNumber());
        }

        INFO ("ArpDirection index = " << d);
        REQUIRE (played.size() >= 3);
        if (params.arpDirection == ArpDirection::up)
        {
            REQUIRE (played[0] == 48);
            REQUIRE (played[1] == 51);
            REQUIRE (played[2] == 55);
        }
        else if (params.arpDirection == ArpDirection::down)
        {
            REQUIRE (played[0] == 55);
            REQUIRE (played[1] == 51);
            REQUIRE (played[2] == 48);
        }
        else if (params.arpDirection == ArpDirection::orderPlayed)
        {
            REQUIRE (played[0] == 55);
            REQUIRE (played[1] == 48);
            REQUIRE (played[2] == 51);
        }
        else if (params.arpDirection == ArpDirection::pedalRoot)
        {
            REQUIRE (played[0] == 48);
            REQUIRE (played[1] == 51);
            REQUIRE (played[2] == 48);
            REQUIRE (played[3] == 55);
        }

        // Bypass flushes any sounding notes cleanly
        params.enabled = false;
        engine.processBlock (juce::MidiBuffer {}, outMidi, 512, params, tr);
        REQUIRE (engine.getActiveSoundingCount() == 0);
    }
}

TEST_CASE ("MelodyGenerator deterministic generation, scale-lock, Euclidean rhythm, per-step locks, and transforms",
           "[theory][generator]")
{
    std::array<bool, kMaxPatternSteps> euclid {};
    MelodyGenerator::buildEuclideanRhythm (16, 5, 0, euclid);
    int hitCount = 0;
    for (int i = 0; i < 16; ++i)
        if (euclid[static_cast<std::size_t> (i)])
            ++hitCount;
    REQUIRE (hitCount == 5);
    REQUIRE (euclid[0] == true);

    MelodyGenConfig cfg;
    cfg.seed = 20261229u;
    cfg.key = { 6, ScaleType::phrygian }; // F# Phrygian
    cfg.bars = 2;                         // 32 steps
    cfg.density = 0.7f;
    cfg.chromaticPassing = 0.0f;
    cfg.contour = MelodicContour::callAndResponse;

    PatternSnapshot patA;
    PatternSnapshot patB;
    MelodyGenerator::generate (patA, cfg);
    MelodyGenerator::generate (patB, cfg);

    REQUIRE (patA.patternLength == 32);
    for (int i = 0; i < 32; ++i)
    {
        const auto u = static_cast<std::size_t> (i);
        REQUIRE (patA.steps[u].midiNote == patB.steps[u].midiNote);
        REQUIRE (patA.steps[u].type == patB.steps[u].type);
        REQUIRE (MusicTheory::isInScale (patA.steps[u].midiNote, cfg.key));
    }

    // Lock step 0 and step 8 with custom values and verify generate/mutate/transforms NEVER overwrite locked steps
    patA.steps[0] = { 54, StepType::active, 0, 125, 0.9f, 2, 100, 0.0f, true };
    patA.steps[8] = { 61, StepType::slide, 1, 111, 0.8f, 1, 100, 0.0f, true };

    cfg.seed = 999999u;
    MelodyGenerator::generate (patA, cfg);
    REQUIRE (patA.steps[0].midiNote == 54);
    REQUIRE (patA.steps[0].ratchet == 2);
    REQUIRE (patA.steps[0].locked == true);
    REQUIRE (patA.steps[8].midiNote == 61);
    REQUIRE (patA.steps[8].type == StepType::slide);
    REQUIRE (patA.steps[8].locked == true);

    MelodyGenerator::mutate (patA, cfg, 0.85f, 555u);
    REQUIRE (patA.steps[0].midiNote == 54);
    REQUIRE (patA.steps[8].midiNote == 61);

    for (int t = 0; t < static_cast<int> (PatternTransform::count); ++t)
    {
        MelodyGenerator::applyTransform (patA, static_cast<PatternTransform> (t), cfg,
                                         777u + static_cast<std::uint32_t> (t));
        REQUIRE (patA.steps[0].midiNote == 54);
        REQUIRE (patA.steps[0].locked == true);
        REQUIRE (patA.steps[8].midiNote == 61);
        REQUIRE (patA.steps[8].locked == true);
        for (int i = 0; i < patA.patternLength; ++i)
        {
            const auto& st = patA.steps[static_cast<std::size_t> (i)];
            REQUIRE (MusicTheory::isInScale (st.midiNote, cfg.key));
            REQUIRE (st.microTimingNorm >= -0.15f);
            REQUIRE (st.microTimingNorm <= 0.15f);
        }
    }
}

TEST_CASE ("SubForgeProcessor integrates ArpSequencerEngine with live audio and full state persistence", "[seq][state]")
{
    subforge::SubForgeProcessor src;
    src.prepareToPlay (48000.0, 512);

    // Enable sequencer in standalone free-run mode and customize pattern + polymetric lengths
    if (auto* p = src.getParametersState().getParameter ("seq_on"))
        p->setValueNotifyingHost (1.0f);
    if (auto* p = src.getParametersState().getParameter ("seq_syncHost"))
        p->setValueNotifyingHost (0.0f);
    if (auto* p = src.getParametersState().getParameter ("seq_root"))
        p->setValueNotifyingHost (p->convertTo0to1 (6.0f)); // F#

    PatternSnapshot custom;
    MelodyGenConfig cfg;
    cfg.seed = 987654u;
    cfg.key = { 6, ScaleType::phrygian };
    cfg.bars = 2;
    MelodyGenerator::generate (custom, cfg);
    custom.pitchLength = 7;
    custom.ratchetLength = 5;
    custom.steps[0].locked = true;
    src.getArpSequencer().publishPattern (custom);

    // Render audio with zero external MIDI input: sequencer must drive SynthEngine cleanly
    juce::AudioBuffer<float> audio (2, 512);
    juce::MidiBuffer midi;
    float peak = 0.0f;
    for (int b = 0; b < 16; ++b)
    {
        audio.clear();
        midi.clear();
        src.processBlock (audio, midi);
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* ptr = audio.getReadPointer (ch);
            for (int i = 0; i < 512; ++i)
            {
                REQUIRE (std::isfinite (ptr[i]));
                peak = std::max (peak, std::abs (ptr[i]));
            }
        }
    }
    REQUIRE (peak > 0.01f);

    // Full DAW state round-trip must preserve pattern, polymetric lengths, seed, and locks
    juce::MemoryBlock stateBlob;
    src.getStateInformation (stateBlob);

    subforge::SubForgeProcessor dst;
    dst.prepareToPlay (48000.0, 512);
    dst.setStateInformation (stateBlob.getData(), static_cast<int> (stateBlob.getSize()));

    const auto restored = dst.getArpSequencer().getPatternSnapshot();
    REQUIRE (restored.seed == custom.seed);
    REQUIRE (restored.pitchLength == 7);
    REQUIRE (restored.ratchetLength == 5);
    REQUIRE (restored.steps[0].locked == true);
    REQUIRE (restored.steps[0].midiNote == custom.steps[0].midiNote);
}
