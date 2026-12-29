#pragma once

#include "theory/DeterministicRng.h"
#include "theory/MusicTheory.h"
#include "theory/PatternModel.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace subforge::seq
{
enum class ArpSeqMode : std::uint8_t
{
    sequencer = 0,
    arpeggiator,
    count
};

inline juce::StringArray arpSeqModeNames()
{
    return { "Melody Seq", "Arpeggiator" };
}

enum class ArpDirection : std::uint8_t
{
    up = 0,
    down,
    upDown,
    converge,
    diverge,
    pedalRoot,
    orderPlayed,
    customPattern,
    count
};

inline juce::StringArray arpDirectionNames()
{
    return { "Up", "Down", "Up-Down", "Converge", "Diverge", "Pedal/Thumb", "Order Played", "Custom Pattern" };
}

enum class ChordProgressionPreset : std::uint8_t
{
    off = 0,      // use incoming MIDI notes only (in Arp mode)
    tonicDrone,   // I - I - I - I
    darkMinor,    // i - VI - III - VII
    phrygianRave, // i - bII - i - bVII
    anthemFour,   // i - VI - iv - V
    count
};

inline juce::StringArray chordProgressionNames()
{
    return { "MIDI Input", "Tonic (I)", "Dark (i-VI-III-VII)", "Phrygian (i-bII-i-bVII)", "Anthem (i-VI-iv-V)" };
}

struct ArpSeqParams
{
    bool enabled = false;
    ArpSeqMode mode = ArpSeqMode::sequencer;
    theory::KeySignature key { 0, theory::ScaleType::naturalMinor };
    ArpDirection arpDirection = ArpDirection::up;
    theory::SeqRate rate = theory::SeqRate::sixteenth;
    float swing = 0.0f;     // 0..0.75
    float gateScale = 1.0f; // 0.1..1.5
    int octaveRange = 2;    // 1..4
    bool syncToHost = true; // false = internal standalone free-run clock
    bool deterministicProb = true;
    ChordProgressionPreset chordProgression = ChordProgressionPreset::darkMinor;
};

struct TransportInfo
{
    double bpm = 128.0;
    double ppqPosition = 0.0;
    bool hasPpq = false;
    bool isPlaying = false;
    int timeSigNum = 4;
    int timeSigDen = 4;
};

// Lock-free, zero-allocation real-time Sequencer & Arpeggiator engine.
// Message thread publishes immutable PatternSnapshots via double buffering; audio thread reads atomically.
class ArpSequencerEngine
{
public:
    ArpSequencerEngine();

    void prepare (double sampleRate, int maxBlockSize) noexcept;
    void reset() noexcept;

    // Message-thread API (lock-free atomic publication to audio thread)
    void publishPattern (const theory::PatternSnapshot& snapshot) noexcept;
    theory::PatternSnapshot getPatternSnapshot() const noexcept;
    void requestPanicAndReset() noexcept;

    // Audio-thread API (strictly real-time safe: zero allocations, zero locks)
    // Reads incoming MIDI (updating held chord state & passing through CC/pitchbend/aftertouch),
    // and writes sample-accurate generated NoteOn/NoteOff events into `outMidi`.
    void processBlock (const juce::MidiBuffer& inMidi, juce::MidiBuffer& outMidi, int numSamples,
                       const ArpSeqParams& params, const TransportInfo& transport) noexcept;

    // Lock-free UI telemetry (polled at 30-60 Hz on message thread)
    int getCurrentStep() const noexcept { return telemetryStep.load (std::memory_order_relaxed); }
    float getPlayheadStepFloat() const noexcept { return telemetryPlayhead.load (std::memory_order_relaxed); }
    bool isMidiNoteSounding (int midiNote) const noexcept;
    std::uint16_t getActiveChordMask() const noexcept { return telemetryChordMask.load (std::memory_order_relaxed); }
    int getActiveSoundingCount() const noexcept;

private:
    static constexpr int kMaxHeldNotes = 32;
    static constexpr int kMaxActiveNotes = 32;
    static constexpr int kMaxScheduledEvents = 64;

    struct HeldNote
    {
        int note = 0;
        int velocity = 100;
        std::uint64_t order = 0;
    };

    struct ActiveNote
    {
        bool active = false;
        int note = 0;
        int channel = 1;
        int samplesRemaining = 0;
    };

    struct PendingEvent
    {
        bool active = false;
        bool isNoteOn = false;
        int note = 0;
        int velocity = 100;
        int channel = 1;
        int samplesUntilFire = 0;
        int gateSamples = 0;
        bool isSlide = false;
    };

    void handleIncomingMidi (const juce::MidiBuffer& inMidi, juce::MidiBuffer& outMidi, bool passThroughNotes) noexcept;
    void addHeldNote (int note, int velocity) noexcept;
    void removeHeldNote (int note) noexcept;
    void flushAllActiveNotes (juce::MidiBuffer& outMidi, int sampleOffset) noexcept;
    void clearPendingEvents() noexcept;

    void triggerNoteOn (juce::MidiBuffer& outMidi, int sampleOffset, int note, int velocity, int gateSamples,
                        bool isSlide) noexcept;
    void extendSoundingNote (int extraSamples) noexcept;
    void advanceActiveNotes (juce::MidiBuffer& outMidi, int numSamples) noexcept;
    void advancePendingEvents (juce::MidiBuffer& outMidi, int numSamples) noexcept;
    void schedulePendingEvent (const PendingEvent& ev) noexcept;

    int buildArpNotePool (const ArpSeqParams& params, int barIndex, std::array<int, 64>& outPool) const noexcept;
    int selectArpNote (const std::array<int, 64>& pool, int poolCount, int stepIndex,
                       const theory::PatternSnapshot& pat, const ArpSeqParams& params) const noexcept;
    void triggerStep (const theory::PatternSnapshot& pat, const ArpSeqParams& params, int stepIndex, int cycleIndex,
                      int barIndex, int baseSampleOffset, int stepDurationSamples, int blockSamples,
                      juce::MidiBuffer& outMidi) noexcept;
    void publishNoteBitmask() noexcept;

    double currentSampleRate = 48000.0;

    // Double-buffered immutable pattern snapshot
    std::array<theory::PatternSnapshot, 2> patternBuffers {};
    std::atomic<int> activePatternIndex { 0 };
    std::atomic<std::uint32_t> panicCounter { 0 };
    std::uint32_t lastSeenPanic = 0;

    // Audio-thread playback state
    bool wasEnabled = false;
    bool wasPlaying = false;
    theory::KeySignature lastKey { 0, theory::ScaleType::naturalMinor };
    ArpSeqMode lastMode = ArpSeqMode::sequencer;

    double internalPpq = 0.0;
    double lastPpqEnd = -1.0;
    int lastTriggeredStepAbs = -1;
    int lastSoundingNote = -1;

    std::array<HeldNote, kMaxHeldNotes> heldNotes {};
    int heldCount = 0;
    std::uint64_t heldOrderCounter = 0;

    std::array<ActiveNote, kMaxActiveNotes> activeNotes {};
    std::array<PendingEvent, kMaxScheduledEvents> pendingEvents {};

    theory::DeterministicRng liveRng { 0x9e3779b9u };

    // Lock-free telemetry atomics
    std::atomic<int> telemetryStep { -1 };
    std::atomic<float> telemetryPlayhead { 0.0f };
    std::atomic<std::uint64_t> telemetryNotesLo { 0 };
    std::atomic<std::uint64_t> telemetryNotesHi { 0 };
    std::atomic<std::uint16_t> telemetryChordMask { 0 };
};
} // namespace subforge::seq
