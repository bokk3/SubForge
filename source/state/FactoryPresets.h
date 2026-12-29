#pragma once

#include "dsp/SynthEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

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
        dsp::LfoShapePreset::neuroGate, dsp::LfoShapePreset::sine,    dsp::LfoShapePreset::stepBass,
        dsp::LfoShapePreset::triangle,  dsp::LfoShapePreset::sawUp
    };
};

// 40 curated Serum 1 + Vital studio factory presets (Bass, Leads, Plucks, Pads).
const std::vector<BassPreset>& factoryPresets();

void applyPreset (const BassPreset& preset, juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine);
void resetToInit (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine);
void randomizeBassPatch (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine, juce::Random& rng);
} // namespace subforge::state
