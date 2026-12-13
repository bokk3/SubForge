#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace subforge::dsp
{
inline constexpr int kMaxModSlots = 32;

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
    macro1,
    macro2,
    macro3,
    macro4,
    velocity,
    modWheel,
    keytrack,
    chaos,
    count
};

enum class ModDest : std::uint8_t
{
    none = 0,
    oscAWtPos,
    oscAWarp,
    oscADetune,
    oscALevel,
    oscAPitch,
    oscAPan,
    oscBWtPos,
    oscBWarp,
    oscBDetune,
    oscBLevel,
    oscBPitch,
    oscBPan,
    subLevel,
    subDrive,
    noiseLevel,
    filter1Cutoff,
    filter1Res,
    filter1Drive,
    filter1Morph,
    filter2Cutoff,
    filter2Res,
    filter2Drive,
    filter2Morph,
    distDrive,
    ottDepth,
    chorusMix,
    phaserMix,
    spaceMix,
    masterGain,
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
};

using ModSourceValues = std::array<float, static_cast<std::size_t> (ModSource::count)>;
using ModDestOffsets = std::array<float, static_cast<std::size_t> (ModDest::count)>;

// Lock-free double-buffered modulation routing matrix + live GUI telemetry.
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

    // Live UI feedback: audio thread stores latest voice modulation offsets for glowing knob rings!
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
