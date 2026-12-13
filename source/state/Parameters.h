#pragma once

#include "dsp/SynthEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace subforge::state
{
// Builds the complete APVTS ParameterLayout for SubForge (all oscs, sub, noise, dual filters, 3 envs, 4 LFOs,
// 4 macros, 6-slot bass FX rack, and global mono/legato/glide).
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Pre-resolved raw atomic parameter pointers so processBlock reads all parameters in O(1) with zero locks/allocs.
struct ParameterCache
{
    void bind (juce::AudioProcessorValueTreeState& apvts);
    dsp::SynthParams snapshot() const noexcept;

private:
    float get (const std::atomic<float>* p, float fallback = 0.0f) const noexcept
    {
        return p != nullptr ? p->load (std::memory_order_relaxed) : fallback;
    }

    // Global
    std::atomic<float>* mono = nullptr;
    std::atomic<float>* legato = nullptr;
    std::atomic<float>* glide = nullptr;
    std::atomic<float>* bendRange = nullptr;
    std::atomic<float>* masterGain = nullptr;

    // OSC A & B
    struct OscPtrs
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* table = nullptr;
        std::atomic<float>* wtPos = nullptr;
        std::atomic<float>* warpMode = nullptr;
        std::atomic<float>* warp = nullptr;
        std::atomic<float>* unison = nullptr;
        std::atomic<float>* detune = nullptr;
        std::atomic<float>* blend = nullptr;
        std::atomic<float>* width = nullptr;
        std::atomic<float>* stack = nullptr;
        std::atomic<float>* phase = nullptr;
        std::atomic<float>* phaseRand = nullptr;
        std::atomic<float>* oct = nullptr;
        std::atomic<float>* semi = nullptr;
        std::atomic<float>* fine = nullptr;
        std::atomic<float>* level = nullptr;
        std::atomic<float>* pan = nullptr;
    };
    OscPtrs oscA {}, oscB {};

    // Sub & Noise
    std::atomic<float>* subOn = nullptr;
    std::atomic<float>* subShape = nullptr;
    std::atomic<float>* subOct = nullptr;
    std::atomic<float>* subPhase = nullptr;
    std::atomic<float>* subDrive = nullptr;
    std::atomic<float>* subLevel = nullptr;
    std::atomic<float>* subDirect = nullptr;

    std::atomic<float>* noiseOn = nullptr;
    std::atomic<float>* noiseType = nullptr;
    std::atomic<float>* noiseColor = nullptr;
    std::atomic<float>* noiseLevel = nullptr;

    // Filters
    std::atomic<float>* fltParallel = nullptr;
    std::atomic<float>* oscAToF1 = nullptr;
    std::atomic<float>* oscBToF1 = nullptr;
    std::atomic<float>* subToF1 = nullptr;
    std::atomic<float>* noiseToF1 = nullptr;
    struct FilterPtrs
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* cutoff = nullptr;
        std::atomic<float>* res = nullptr;
        std::atomic<float>* drive = nullptr;
        std::atomic<float>* morph = nullptr;
        std::atomic<float>* mix = nullptr;
    };
    FilterPtrs flt1 {}, flt2 {};

    // Envelopes
    struct EnvPtrs
    {
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* hold = nullptr;
        std::atomic<float>* decay = nullptr;
        std::atomic<float>* sustain = nullptr;
        std::atomic<float>* release = nullptr;
        std::atomic<float>* curve = nullptr;
    };
    std::array<EnvPtrs, dsp::kNumEnvs> envs {};

    // LFOs
    struct LfoPtrs
    {
        std::atomic<float>* mode = nullptr;
        std::atomic<float>* sync = nullptr;
        std::atomic<float>* rate = nullptr;
        std::atomic<float>* smooth = nullptr;
        std::atomic<float>* phase = nullptr;
        std::atomic<float>* bipolar = nullptr;
    };
    std::array<LfoPtrs, dsp::kNumLfos> lfos {};

    // Macros
    std::array<std::atomic<float>*, 4> macros {};

    // FX Rack
    std::atomic<float>* distOn = nullptr;
    std::atomic<float>* distMode = nullptr;
    std::atomic<float>* distDrive = nullptr;
    std::atomic<float>* distTone = nullptr;
    std::atomic<float>* distMix = nullptr;

    std::atomic<float>* ottOn = nullptr;
    std::atomic<float>* ottDepth = nullptr;
    std::atomic<float>* ottTime = nullptr;
    std::atomic<float>* ottLow = nullptr;
    std::atomic<float>* ottMid = nullptr;
    std::atomic<float>* ottHigh = nullptr;

    std::atomic<float>* chorusOn = nullptr;
    std::atomic<float>* chorusRate = nullptr;
    std::atomic<float>* chorusDepth = nullptr;
    std::atomic<float>* chorusMix = nullptr;

    std::atomic<float>* phaserOn = nullptr;
    std::atomic<float>* phaserRate = nullptr;
    std::atomic<float>* phaserDepth = nullptr;
    std::atomic<float>* phaserFb = nullptr;
    std::atomic<float>* phaserMix = nullptr;

    std::atomic<float>* eqOn = nullptr;
    std::atomic<float>* eqLow = nullptr;
    std::atomic<float>* eqMidFreq = nullptr;
    std::atomic<float>* eqMid = nullptr;
    std::atomic<float>* eqHigh = nullptr;
    std::atomic<float>* monoBelow = nullptr;

    std::atomic<float>* spaceOn = nullptr;
    std::atomic<float>* spaceSize = nullptr;
    std::atomic<float>* spaceDecay = nullptr;
    std::atomic<float>* spaceMix = nullptr;

    std::atomic<float>* limiterOn = nullptr;
};
} // namespace subforge::state
