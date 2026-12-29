#pragma once

#include "dsp/BassFxRack.h"
#include "dsp/Filter.h"
#include "dsp/ModMatrix.h"
#include "dsp/Modulators.h"
#include "dsp/Oscillator.h"
#include "dsp/WavetableBank.h"
#include "dsp/WavetableEditor.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace subforge::dsp
{
inline constexpr int kMaxVoices = 32;
inline constexpr int kScopeSize = 1024;
inline constexpr int kNumEnvs = 3;
inline constexpr int kNumLfos = 8; // Serum 1 8-LFO parity!
inline constexpr int kNumRandoms = 2;

struct TuningTable
{
    juce::String name { "12-TET" };
    std::array<float, 128> noteHz {};

    static TuningTable make12Tet() noexcept;
    static bool parseScala (const juce::String& sclText, const juce::String& name, TuningTable& out);
    static bool parseTun (const juce::String& tunText, const juce::String& name, TuningTable& out);
    float midiNoteToHz (float midiNote) const noexcept;
};

struct SynthParams
{
    // Global voice / quality / performance
    bool monoMode = true;
    bool legatoMode = true;
    bool alwaysGlide = false;
    float glideSec = 0.045f;
    int maxVoices = 16;      // 1..32 polyphony limit
    int oversampling = 0;    // 0 = 1x, 1 = 2x, 2 = 4x (Serum/Vital Oversampling!)
    int pitchBendRange = 12; // +-12 semitones
    float masterGainDb = -3.0f;

    // 3 Full Wavetable Oscillators (Vital/Serum+)
    int oscATable = 2;
    OscParams oscA {};
    int oscBTable = 5;
    OscParams oscB {};
    int oscCTable = 0;
    OscParams oscC {};

    // Dedicated Sub
    bool subEnabled = true;
    SubShape subShape = SubShape::sine;
    int subOctave = -1;
    float subPhase = 0.0f;
    float subDrive = 0.1f;
    float subLevel = 0.65f;
    bool subDirectOut = true;

    // Sampler / Noise
    bool noiseEnabled = false;
    NoiseType noiseType = NoiseType::subClick;
    float noiseColor = 0.55f;
    float noisePitch = 0.0f;
    float noisePhase = 0.0f; // Sample start offset 0..1 (Serum Noise Phase!)
    float noisePan = 0.0f;   // -1..+1 (Serum Noise Pan!)
    bool noiseKeytrack = false;
    bool noiseOneShot = false;
    float noiseLevel = 0.25f;

    // Dual Filters + Routing
    bool filterParallel = false;
    bool oscAToF1 = true, oscBToF1 = true, oscCToF1 = true, subToF1 = false, noiseToF1 = true;
    FilterParams filter1 {};
    FilterParams filter2 {};

    // Modulators (3 Envs, 6 LFOs, 2 Randoms, 4 Macros)
    std::array<EnvelopeParams, kNumEnvs> envs {};
    std::array<LfoParams, kNumLfos> lfos {};
    std::array<RandomParams, kNumRandoms> randoms {};
    std::array<float, 4> macros { 0.0f, 0.0f, 0.0f, 0.0f };

    // 9-Slot Reorderable FX Rack
    FxParams fx {};
};

// Complete real-time safe 32-voice Serum 1 + Vital feature-parity wavetable synthesizer engine.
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
    WavetableEditorEngine& getWavetableEditor() noexcept { return wtEditor; }
    const WavetableEditorEngine& getWavetableEditor() const noexcept { return wtEditor; }
    ModMatrix& getModMatrix() noexcept { return modMatrix; }
    const ModMatrix& getModMatrix() const noexcept { return modMatrix; }
    const BassFxRack& getFxRack() const noexcept { return fxRack; }

    // Custom Noise/Sampler .wav playback
    void setNoiseSample (NoiseSamplePtr sample);
    NoiseSamplePtr getNoiseSample() const;

    // Editable LFO shapes (double-buffered for lock-free audio reads).
    void setLfoShape (int lfoIndex, const LfoShape& shape);
    LfoShape getLfoShape (int lfoIndex) const;

    // Dynamic FX Rack signal-chain order (double-buffered for lock-free audio reads).
    void setFxOrder (const std::array<FxSlotId, kNumFxSlots>& order);
    std::array<FxSlotId, kNumFxSlots> getFxOrder() const;

    // Microtuning (.scl Scala / .tun AnaMark, double-buffered for lock-free audio reads).
    bool loadScalaFile (const juce::File& file);
    bool loadScalaText (const juce::String& sclText, const juce::String& name);
    bool loadTunFile (const juce::File& file);
    bool loadTunText (const juce::String& tunText, const juce::String& name);
    void resetTuningTo12Tet();
    juce::String getTuningName() const;
    float noteToHz (float midiNote) const noexcept;

    // Serum 1 "Resample to OSC": renders an offline pass of the current synth state into a band-limited wavetable!
    WavetablePtr resampleToWavetable (const SynthParams& params, double bpm, const juce::String& name,
                                      int midiNote = 48, int numFrames = kDefaultFrames) const;

    // Live GUI telemetry
    int getActiveVoiceCount() const noexcept { return activeVoices.load (std::memory_order_relaxed); }
    float getMasterPeakL() const noexcept { return meterPeakL.load (std::memory_order_relaxed); }
    float getMasterPeakR() const noexcept { return meterPeakR.load (std::memory_order_relaxed); }
    float getCorrelation() const noexcept { return meterCorr.load (std::memory_order_relaxed); }
    float getLfoPhase (int index) const noexcept
    {
        return lfoPhases[static_cast<std::size_t> (juce::jlimit (0, kNumLfos - 1, index))].load (
            std::memory_order_relaxed);
    }

    void copyScopeSamples (std::array<float, kScopeSize>& dest) const noexcept;

private:
    struct Voice
    {
        bool active = false;
        bool held = false;
        int midiNote = 36;
        float velocity = 1.0f;
        float currentNote = 36.0f;
        float targetNote = 36.0f;
        float chaosVal = 0.5f;
        float altVal = 0.0f; // Serum Note-On Alternate (0 or 1)
        std::uint64_t age = 0;

        WavetableOscillator oscA;
        WavetableOscillator oscB;
        WavetableOscillator oscC;
        SubOscillator sub;
        NoiseOscillator noise;
        BassFilter filter1;
        BassFilter filter2;
        std::array<Envelope, kNumEnvs> envs {};
        std::array<DrawableLfo, kNumLfos> lfos {};
        std::array<RandomGenerator, kNumRandoms> randoms {};
    };

    void handleMidiEvent (const juce::MidiMessage& msg, const SynthParams& params);
    void startVoice (Voice& v, int note, float vel, bool legatoRetrigger, const SynthParams& params);
    Voice& allocateVoice (int note, const SynthParams& params);
    void prepareAtRate (double rate);
    void renderCore (float* outL, float* outR, int numSamples, const juce::MidiBuffer& midi, const SynthParams& params,
                     double bpm, int osFactor);

    double hostSampleRate = 48000.0;
    double renderSampleRate = 48000.0;
    int currentOsOrder = 0; // 0 = 1x, 1 = 2x, 2 = 4x

    WavetableBank bank;
    WavetableEditorEngine wtEditor;
    ModMatrix modMatrix;
    BassFxRack fxRack;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler2x;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler4x;
    juce::MidiBuffer scaledMidi;

    std::array<Voice, kMaxVoices> voices {};
    std::array<int, 32> heldNoteStack {};
    int heldNoteCount = 0;
    std::uint64_t voiceCounter = 0;
    std::uint32_t rng = 0x2468ace1u;
    float pitchBendNorm = 0.0f;
    float modWheel = 0.0f;
    float aftertouch = 0.0f;
    float mpeSlide = 0.0f; // CC 74 MPE Slide
    bool noteAltToggle = false;

    // Double-buffered LFO shapes, FX order, Noise sample, and Microtuning table
    std::array<std::array<LfoShape, kNumLfos>, 2> lfoShapes {};
    std::atomic<int> activeShapeBuf { 0 };
    std::array<std::array<FxSlotId, kNumFxSlots>, 2> fxOrders {};
    std::atomic<int> activeFxOrderBuf { 0 };
    std::array<NoiseSamplePtr, 2> noiseSamples {};
    std::atomic<int> activeNoiseSampleBuf { 0 };
    std::array<TuningTable, 2> tuningTables {};
    std::atomic<int> activeTuningBuf { 0 };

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
