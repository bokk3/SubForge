#pragma once

#include "dsp/SynthEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <optional>
#include <vector>

namespace subforge::state
{
struct BassPreset
{
    juce::String name;
    juce::String category;
    std::vector<std::pair<juce::String, float>> params; // denormalised values
    std::vector<dsp::ModSlot> mods;
    std::array<dsp::LfoShapePreset, dsp::kNumLfos> lfoShapes {
        dsp::LfoShapePreset::wobble,    dsp::LfoShapePreset::sawDown, dsp::LfoShapePreset::pluck,
        dsp::LfoShapePreset::neuroGate, dsp::LfoShapePreset::sine,    dsp::LfoShapePreset::stepBass
    };
    std::vector<std::pair<int, std::vector<dsp::LfoNode>>> customLfos {};
    std::optional<std::array<dsp::FxSlotId, dsp::kNumFxSlots>> fxOrder {};
};

// 116 curated studio factory presets (Bass, Leads, Plucks, Pads, Trap, Hardcore, Hard Bass, Tek, Techno, Hardstyle,
// Bunker, Forest, DnB, Rave).
const std::vector<BassPreset>& factoryPresets();
const juce::StringArray& factoryPresetCategories();
void appendGenrePresets (std::vector<BassPreset>& list);

void applyPreset (const BassPreset& preset, juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine);
void resetToInit (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine);
void randomizeBassPatch (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine, juce::Random& rng);
} // namespace subforge::state
