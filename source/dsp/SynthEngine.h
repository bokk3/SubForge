#pragma once

#include "dsp/BassFxRack.h"
#include "dsp/Filter.h"
#include "dsp/ModMatrix.h"
#include "dsp/Modulators.h"
#include "dsp/Oscillator.h"
#include "dsp/WavetableBank.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace subforge::dsp
{
inline constexpr int kMaxVoices = 16;
inline constexpr int kScopeSize = 1024;
inline constexpr int kNumEnvs = 3;
inline constexpr int kNumLfos = 4;

struct SynthParams
{
    // Global voice / bass performance
    bool monoMode = true; // Bassline default: tight mono + legato glide!
    bool legatoMode = true;
    float glideSec = 0.045f;
    int pitchBendRange = 12; // +-12 semitones (huge bass pitch dives!)
    float masterGainDb = -3.0f;

    // Oscillators
    int oscATable = 2; // Reese Dirt default
    OscParams oscA {};
    int oscBTable = 5; // FM Growl default
    OscParams oscB {};

    bool subEnabled = true;
    SubShape subShape = SubShape::sine;
    int subOctave = -1; // -2..0
    float subPhase = 0.0f;
    float subDrive = 0.1f;
    float subLevel = 0.65f;
    bool subDirectOut = true; // bypasses filter + FX for rock-solid clean mono sub!

    bool noiseEnabled = false;
    NoiseType noiseType = NoiseType::subClick;
    float noiseColor = 0.55f;
    float noiseLevel = 0.25f;

    // Dual Filters
    bool filterParallel = false; // false = serial (F1 -> F2), true = parallel
    bool oscAToF1 = true, oscBToF1 = true, subToF1 = false, noiseToF1 = true;
    FilterParams filter1 {};
    FilterParams filter2 {};

    // Modulators
    std::array<EnvelopeParams, kNumEnvs> envs {};
    std::array<LfoParams, kNumLfos> lfos {};
    std::array<float, 4> macros { 0.0f, 0.0f, 0.0f, 0.0f };

    // FX Rack
    FxParams fx {};
};

// Complete real-time safe polyphonic/mono bassline wavetable synthesizer engine.
class SynthEngine
{
public:
    SynthEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void renderBlock (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, const SynthParams& params,
                      double bpm);

    WavetableBank& getWavetableBank() noexcept { return bank; }
    const WavetableBank& getWavetableBank() const noexcept { return bank; }
    ModMatrix& getModMatrix() noexcept { return modMatrix; }
    const ModMatrix& getModMatrix() const noexcept { return modMatrix; }
    const BassFxRack& getFxRack() const noexcept { return fxRack; }

    // Editable LFO shapes (double-buffered for lock-free audio reads).
    void setLfoShape (int lfoIndex, const LfoShape& shape);
    LfoShape getLfoShape (int lfoIndex) const;

    // Live GUI telemetry (lock-free atomics + ring buffer).
    int getActiveVoiceCount() const noexcept { return activeVoices.load (std::memory_order_relaxed); }
    float getMasterPeakL() const noexcept { return meterPeakL.load (std::memory_order_relaxed); }
    float getMasterPeakR() const noexcept { return meterPeakR.load (std::memory_order_relaxed); }
    float getCorrelation() const noexcept { return meterCorr.load (std::memory_order_relaxed); }
    float getLfoPhase (int index) const noexcept
    {
        return lfoPhases[static_cast<std::size_t> (juce::jlimit (0, kNumLfos - 1, index))].load (
            std::memory_order_relaxed);
    }

    // Copies the most recent kScopeSize mono samples into `dest` for GUI Oscilloscope & FFT Spectrum.
    void copyScopeSamples (std::array<float, kScopeSize>& dest) const noexcept;

private:
    struct Voice
    {
        bool active = false;
        bool held = false;
        int midiNote = 36;
        float velocity = 1.0f;
        float currentNote = 36.0f; // smoothed for portamento glide
        float targetNote = 36.0f;
        float chaosVal = 0.5f;
        std::uint64_t age = 0;

        WavetableOscillator oscA;
        WavetableOscillator oscB;
        SubOscillator sub;
        NoiseOscillator noise;
        BassFilter filter1;
        BassFilter filter2;
        std::array<Envelope, kNumEnvs> envs {};
        std::array<DrawableLfo, kNumLfos> lfos {};
    };

    void handleMidiEvent (const juce::MidiMessage& msg, const SynthParams& params);
    void startVoice (Voice& v, int note, float vel, bool legatoRetrigger, const SynthParams& params);
    Voice& allocateVoice (int note, const SynthParams& params);

    double sampleRate = 48000.0;
    WavetableBank bank;
    ModMatrix modMatrix;
    BassFxRack fxRack;

    std::array<Voice, kMaxVoices> voices {};
    std::array<int, 16> heldNoteStack {}; // mono legato note stack
    int heldNoteCount = 0;
    std::uint64_t voiceCounter = 0;
    std::uint32_t rng = 0x2468ace1u;
    float pitchBendNorm = 0.0f; // -1..+1
    float modWheel = 0.0f;      // 0..1

    // Double-buffered LFO shapes
    std::array<std::array<LfoShape, kNumLfos>, 2> lfoShapes {};
    std::atomic<int> activeShapeBuf { 0 };

    // Lock-free telemetry
    std::atomic<int> activeVoices { 0 };
    std::atomic<float> meterPeakL { 0.0f };
    std::atomic<float> meterPeakR { 0.0f };
    std::atomic<float> meterCorr { 1.0f };
    std::array<std::atomic<float>, kNumLfos> lfoPhases {};
    std::array<std::atomic<float>, kScopeSize> scopeRing {};
    std::atomic<int> scopeWrite { 0 };
};
} // namespace subforge::dsp
