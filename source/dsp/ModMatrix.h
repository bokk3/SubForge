#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace subforge::dsp
{
inline constexpr int kMaxModSlots = 64;

enum class ModSource : std::uint8_t
{
    none = 0,
    env1,
    env2,
    env3,
    lfo1,
    lfo2,
    lfo3,
    lfo4,
    lfo5,
    lfo6,
    random1,
    random2,
    macro1,
    macro2,
    macro3,
    macro4,
    velocity,
    modWheel,
    aftertouch,
    pitchBend,
    keytrack,
    chaos,
    // --- Serum 1 Parity Extended Sources (appended to preserve indices 0..21) ---
    lfo7,
    lfo8,
    noteOnAlt,
    mpeSlide,
    count
};

enum class ModDest : std::uint8_t
{
    none = 0,
    oscAWtPos,
    oscAWarp,
    oscASpectral,
    oscADetune,
    oscALevel,
    oscAPitch,
    oscAPan,
    oscBWtPos,
    oscBWarp,
    oscBSpectral,
    oscBDetune,
    oscBLevel,
    oscBPitch,
    oscBPan,
    oscCWtPos,
    oscCWarp,
    oscCSpectral,
    oscCDetune,
    oscCLevel,
    oscCPitch,
    oscCPan,
    subLevel,
    subDrive,
    noiseLevel,
    filter1Cutoff,
    filter1Res,
    filter1Drive,
    filter1Morph,
    filter1Pan,
    filter2Cutoff,
    filter2Res,
    filter2Drive,
    filter2Morph,
    filter2Pan,
    lfo1Rate,
    lfo2Rate,
    distDrive,
    ottDepth,
    chorusMix,
    flangerMix,
    phaserMix,
    delayMix,
    reverbMix,
    fxFilterCutoff,
    globalPitch,
    masterGain,
    // --- Serum 1 Parity Extended Destinations (appended to preserve indices 0..46) ---
    oscAPhase,
    oscAWidth,
    oscABlend,
    oscBPhase,
    oscBWidth,
    oscBBlend,
    oscCPhase,
    oscCWidth,
    oscCBlend,
    subPhase,
    noisePitch,
    noiseColor,
    noisePan,
    lfo3Rate,
    lfo4Rate,
    lfo5Rate,
    lfo6Rate,
    lfo7Rate,
    lfo8Rate,
    env1Attack,
    env1Decay,
    env1Release,
    env2Attack,
    env2Decay,
    env2Release,
    env3Attack,
    env3Decay,
    env3Release,
    distTone,
    distMix,
    ottTime,
    chorusRate,
    chorusDepth,
    dimSize,
    dimMix,
    trueChorusMix,
    flangerRate,
    flangerFb,
    phaserRate,
    phaserFb,
    delayFb,
    delayFilter,
    reverbSize,
    reverbDecay,
    reverbDamp,
    eqLow,
    eqMid,
    eqHigh,
    fxFilterRes,
    fxFilterDrive,
    fxFilterMorph,
    count
};

juce::String modSourceName (ModSource s);
juce::String modDestName (ModDest d);
juce::StringArray allModSourceNames();
juce::StringArray allModDestNames();
ModDest modDestForParamId (const juce::String& paramId) noexcept;

struct ModSlot
{
    ModSource source = ModSource::none;
    ModDest dest = ModDest::none;
    float amount = 0.0f; // -1..+1
    bool bipolar = false;
    bool enabled = true;
    ModSource auxSource = ModSource::none; // Serum AUX SRC multiplicative depth scaler!
    float curve = 0.0f;                    // -1..+1 Vital/Serum remap curve
    bool stereo = false;                   // Vital stereo mod (L/R opposite modulation)
};

using ModSourceValues = std::array<float, static_cast<std::size_t> (ModSource::count)>;
using ModDestOffsets = std::array<float, static_cast<std::size_t> (ModDest::count)>;

// Lock-free double-buffered 64-slot modulation matrix with Aux Source, Curve, Stereo Mod & live GUI telemetry.
class ModMatrix
{
public:
    ModMatrix();

    // Audio-thread evaluation: zero locks, zero heap allocations.
    void evaluate (const ModSourceValues& sources, ModDestOffsets& outOffsets) const noexcept;

    // Message-thread editing API (publishes atomically to audio thread).
    void setSlot (int index, const ModSlot& slot);
    ModSlot getSlot (int index) const;
    int addOrUpdateConnection (ModSource src, ModDest dst, float amount, bool bipolar = false);
    void clearSlot (int index);
    void clearDestination (ModDest dst);
    void clearAll();

    // Serialization for presets & DAW state.
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);

    // Live UI telemetry for 60 FPS glowing knob rings and source pills.
    void publishTelemetry (const ModDestOffsets& offsets, const ModSourceValues& sources) noexcept;
    float getDestModulation (ModDest dst) const noexcept;
    float getSourceLevel (ModSource src) const noexcept;

private:
    std::array<std::array<ModSlot, kMaxModSlots>, 2> buffers {};
    std::atomic<int> activeBuffer { 0 };
    std::array<std::atomic<float>, static_cast<std::size_t> (ModDest::count)> destTelemetry {};
    std::array<std::atomic<float>, static_cast<std::size_t> (ModSource::count)> sourceTelemetry {};
};
} // namespace subforge::dsp
