#pragma once

#include "dsp/SynthEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace subforge::state
{
// Builds the complete Serum 1 + Vital feature-parity APVTS ParameterLayout for SubForge.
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

    // Global & Voice / Quality
    std::atomic<float>* mono = nullptr;
    std::atomic<float>* legato = nullptr;
    std::atomic<float>* alwaysGlide = nullptr;
    std::atomic<float>* glide = nullptr;
    std::atomic<float>* maxVoices = nullptr;
    std::atomic<float>* oversampling = nullptr;
    std::atomic<float>* bendRange = nullptr;
    std::atomic<float>* masterGain = nullptr;

    // OSC A, B & C
    struct OscPtrs
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* table = nullptr;
        std::atomic<float>* wtPos = nullptr;
        std::atomic<float>* warpMode = nullptr;
        std::atomic<float>* warp = nullptr;
        std::atomic<float>* specMode = nullptr;
        std::atomic<float>* spec = nullptr;
        std::atomic<float>* unison = nullptr;
        std::atomic<float>* detune = nullptr;
        std::atomic<float>* blend = nullptr;
        std::atomic<float>* width = nullptr;
        std::atomic<float>* power = nullptr;
        std::atomic<float>* stack = nullptr;
        std::atomic<float>* unisonMode = nullptr;
        std::atomic<float>* unisonRange = nullptr;
        std::atomic<float>* unisonWt = nullptr;
        std::atomic<float>* unisonWarp = nullptr;
        std::atomic<float>* phase = nullptr;
        std::atomic<float>* phaseRand = nullptr;
        std::atomic<float>* stereoPhase = nullptr;
        std::atomic<float>* oct = nullptr;
        std::atomic<float>* semi = nullptr;
        std::atomic<float>* fine = nullptr;
        std::atomic<float>* level = nullptr;
        std::atomic<float>* pan = nullptr;
    };
    OscPtrs oscA {}, oscB {}, oscC {};

    // Sub & Sampler/Noise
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
    std::atomic<float>* noisePitch = nullptr;
    std::atomic<float>* noisePhase = nullptr;
    std::atomic<float>* noisePan = nullptr;
    std::atomic<float>* noiseKeytrack = nullptr;
    std::atomic<float>* noiseOneShot = nullptr;
    std::atomic<float>* noiseLevel = nullptr;

    // Filters
    std::atomic<float>* fltParallel = nullptr;
    std::atomic<float>* oscAToF1 = nullptr;
    std::atomic<float>* oscBToF1 = nullptr;
    std::atomic<float>* oscCToF1 = nullptr;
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
        std::atomic<float>* keytrack = nullptr;
        std::atomic<float>* pan = nullptr;
    };
    FilterPtrs flt1 {}, flt2 {}, fxFlt {};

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

    // 6 LFOs
    struct LfoPtrs
    {
        std::atomic<float>* mode = nullptr;
        std::atomic<float>* sync = nullptr;
        std::atomic<float>* rate = nullptr;
        std::atomic<float>* smooth = nullptr;
        std::atomic<float>* phase = nullptr;
        std::atomic<float>* delay = nullptr;
        std::atomic<float>* rise = nullptr;
        std::atomic<float>* bipolar = nullptr;
        std::atomic<float>* anchor = nullptr;
    };
    std::array<LfoPtrs, dsp::kNumLfos> lfos {};

    // 2 Random / Chaos Generators
    struct RandomPtrs
    {
        std::atomic<float>* style = nullptr;
        std::atomic<float>* sync = nullptr;
        std::atomic<float>* rate = nullptr;
        std::atomic<float>* bipolar = nullptr;
        std::atomic<float>* stereo = nullptr;
    };
    std::array<RandomPtrs, dsp::kNumRandoms> randoms {};

    // Macros
    std::array<std::atomic<float>*, 4> macros {};

    // 10-Slot FX Rack
    std::atomic<float>* distOn = nullptr;
    std::atomic<float>* distMode = nullptr;
    std::atomic<float>* distDrive = nullptr;
    std::atomic<float>* distTone = nullptr;
    std::atomic<float>* distQ = nullptr;
    std::atomic<float>* distMix = nullptr;
    std::atomic<float>* distPreFilter = nullptr;

    std::atomic<float>* ottOn = nullptr;
    std::atomic<float>* compMb = nullptr;
    std::atomic<float>* compThresh = nullptr;
    std::atomic<float>* compRatio = nullptr;
    std::atomic<float>* compGain = nullptr;
    std::atomic<float>* ottDepth = nullptr;
    std::atomic<float>* ottTime = nullptr;
    std::atomic<float>* ottLow = nullptr;
    std::atomic<float>* ottMid = nullptr;
    std::atomic<float>* ottHigh = nullptr;

    std::atomic<float>* chorusOn = nullptr;
    std::atomic<float>* chorusRate = nullptr;
    std::atomic<float>* chorusDepth = nullptr;
    std::atomic<float>* chorusMix = nullptr;
    std::atomic<float>* dimSize = nullptr;
    std::atomic<float>* dimMix = nullptr;

    std::atomic<float>* trueChorusOn = nullptr;
    std::atomic<float>* trueChorusRate = nullptr;
    std::atomic<float>* trueChorusD1 = nullptr;
    std::atomic<float>* trueChorusD2 = nullptr;
    std::atomic<float>* trueChorusDepth = nullptr;
    std::atomic<float>* trueChorusFb = nullptr;
    std::atomic<float>* trueChorusLpf = nullptr;
    std::atomic<float>* trueChorusMix = nullptr;

    std::atomic<float>* flangerOn = nullptr;
    std::atomic<float>* flangerRate = nullptr;
    std::atomic<float>* flangerDepth = nullptr;
    std::atomic<float>* flangerFb = nullptr;
    std::atomic<float>* flangerPhase = nullptr;
    std::atomic<float>* flangerMix = nullptr;

    std::atomic<float>* phaserOn = nullptr;
    std::atomic<float>* phaserRate = nullptr;
    std::atomic<float>* phaserDepth = nullptr;
    std::atomic<float>* phaserFb = nullptr;
    std::atomic<float>* phaserMix = nullptr;

    std::atomic<float>* delayOn = nullptr;
    std::atomic<float>* delayMode = nullptr;
    std::atomic<float>* delaySyncL = nullptr;
    std::atomic<float>* delaySyncR = nullptr;
    std::atomic<float>* delayFb = nullptr;
    std::atomic<float>* delayFilter = nullptr;
    std::atomic<float>* delayMix = nullptr;

    std::atomic<float>* reverbOn = nullptr;
    std::atomic<float>* reverbHall = nullptr;
    std::atomic<float>* reverbSize = nullptr;
    std::atomic<float>* reverbDecay = nullptr;
    std::atomic<float>* reverbPreDelay = nullptr;
    std::atomic<float>* reverbDamp = nullptr;
    std::atomic<float>* reverbLowCut = nullptr;
    std::atomic<float>* reverbSpin = nullptr;
    std::atomic<float>* reverbSpinDepth = nullptr;
    std::atomic<float>* reverbMix = nullptr;

    std::atomic<float>* eqOn = nullptr;
    std::atomic<float>* eqLowMode = nullptr;
    std::atomic<float>* eqLowFreq = nullptr;
    std::atomic<float>* eqLow = nullptr;
    std::atomic<float>* eqMidFreq = nullptr;
    std::atomic<float>* eqMidQ = nullptr;
    std::atomic<float>* eqMid = nullptr;
    std::atomic<float>* eqHighMode = nullptr;
    std::atomic<float>* eqHighFreq = nullptr;
    std::atomic<float>* eqHigh = nullptr;
    std::atomic<float>* monoBelow = nullptr;
    std::atomic<float>* limiterOn = nullptr;
};
} // namespace subforge::state
