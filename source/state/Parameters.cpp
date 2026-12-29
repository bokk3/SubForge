#include "state/Parameters.h"

namespace subforge::state
{
namespace
{
using FParam = juce::AudioParameterFloat;
using IParam = juce::AudioParameterInt;
using BParam = juce::AudioParameterBool;
using CParam = juce::AudioParameterChoice;
using Range = juce::NormalisableRange<float>;

void addOscGroup (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const juce::String& prefix,
                  const juce::String& title, bool defaultOn, int defaultTable, int defaultUnison, float defaultDetune,
                  float defaultLevel, int defaultOct)
{
    auto group = std::make_unique<juce::AudioProcessorParameterGroup> (prefix, title, "|");
    group->addChild (std::make_unique<BParam> (juce::ParameterID (prefix + "_on", 1), title + " On", defaultOn));
    group->addChild (
        std::make_unique<IParam> (juce::ParameterID (prefix + "_table", 1), title + " Wavetable", 0, 63, defaultTable));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_wtPos", 1), title + " WT Pos",
                                               Range (0.0f, 1.0f), 0.25f));
    group->addChild (std::make_unique<CParam> (juce::ParameterID (prefix + "_warpMode", 1), title + " Warp Mode",
                                               dsp::warpModeNames(), 0));
    group->addChild (
        std::make_unique<FParam> (juce::ParameterID (prefix + "_warp", 1), title + " Warp", Range (0.0f, 1.0f), 0.0f));
    group->addChild (std::make_unique<CParam> (juce::ParameterID (prefix + "_specMode", 1), title + " Spectral Mode",
                                               dsp::spectralMorphNames(), 0));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_spec", 1), title + " Spectral",
                                               Range (0.0f, 1.0f), 0.0f));
    group->addChild (std::make_unique<IParam> (juce::ParameterID (prefix + "_unison", 1), title + " Unison", 1,
                                               dsp::kMaxUnisonVoices, defaultUnison));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_detune", 1), title + " Detune",
                                               Range (0.0f, 1.0f), defaultDetune));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_blend", 1), title + " Blend",
                                               Range (0.0f, 1.0f), 0.75f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_width", 1), title + " Width",
                                               Range (0.0f, 1.0f), 0.85f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_power", 1), title + " Unison Power",
                                               Range (-1.0f, 1.0f), 0.0f));
    group->addChild (std::make_unique<CParam> (juce::ParameterID (prefix + "_stack", 1), title + " Stack",
                                               dsp::unisonStackNames(), 0));
    group->addChild (std::make_unique<CParam> (juce::ParameterID (prefix + "_unisonMode", 1), title + " Unison Mode",
                                               dsp::unisonModeNames(), 0));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_unisonRange", 1), title + " Unison Range",
                                               Range (0.5f, 48.0f), 2.0f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_unisonWt", 1), title + " Unison WT",
                                               Range (-1.0f, 1.0f), 0.0f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_unisonWarp", 1), title + " Unison Warp",
                                               Range (-1.0f, 1.0f), 0.0f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_phase", 1), title + " Phase",
                                               Range (0.0f, 1.0f), 0.0f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_phaseRand", 1), title + " Phase Rand",
                                               Range (0.0f, 1.0f), 0.0f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_stereoPhase", 1), title + " Stereo Phase",
                                               Range (0.0f, 1.0f), 0.0f));
    group->addChild (
        std::make_unique<IParam> (juce::ParameterID (prefix + "_oct", 1), title + " Octave", -4, 4, defaultOct));
    group->addChild (std::make_unique<IParam> (juce::ParameterID (prefix + "_semi", 1), title + " Semi", -12, 12, 0));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_fine", 1), title + " Fine",
                                               Range (-100.0f, 100.0f), 0.0f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_level", 1), title + " Level",
                                               Range (0.0f, 1.0f), defaultLevel));
    group->addChild (
        std::make_unique<FParam> (juce::ParameterID (prefix + "_pan", 1), title + " Pan", Range (-1.0f, 1.0f), 0.0f));
    layout.add (std::move (group));
}

void addFilterGroup (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const juce::String& prefix,
                     const juce::String& title, bool defaultOn, int defaultType, float defaultCutoff)
{
    auto group = std::make_unique<juce::AudioProcessorParameterGroup> (prefix, title, "|");
    group->addChild (std::make_unique<BParam> (juce::ParameterID (prefix + "_on", 1), title + " On", defaultOn));
    group->addChild (std::make_unique<CParam> (juce::ParameterID (prefix + "_type", 1), title + " Type",
                                               dsp::filterTypeNames(), defaultType));
    Range cutRange (20.0f, 20000.0f);
    cutRange.setSkewForCentre (900.0f);
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_cutoff", 1), title + " Cutoff", cutRange,
                                               defaultCutoff));
    group->addChild (
        std::make_unique<FParam> (juce::ParameterID (prefix + "_res", 1), title + " Res", Range (0.0f, 0.98f), 0.28f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_drive", 1), title + " Drive",
                                               Range (0.0f, 1.0f), 0.18f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_morph", 1), title + " Morph",
                                               Range (0.0f, 1.0f), 0.45f));
    group->addChild (
        std::make_unique<FParam> (juce::ParameterID (prefix + "_mix", 1), title + " Mix", Range (0.0f, 1.0f), 1.0f));
    group->addChild (std::make_unique<FParam> (juce::ParameterID (prefix + "_keytrack", 1), title + " Keytrack",
                                               Range (-1.0f, 1.0f), 0.0f));
    group->addChild (
        std::make_unique<FParam> (juce::ParameterID (prefix + "_pan", 1), title + " Pan", Range (-1.0f, 1.0f), 0.0f));
    layout.add (std::move (group));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Global & Voice / Quality
    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("global", "Global", "|");
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("voice_mono", 1), "Mono", true));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("voice_legato", 1), "Legato", true));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("voice_alwaysGlide", 1), "Always Glide", false));
        Range glideRange (0.0f, 1.0f);
        glideRange.setSkewForCentre (0.12f);
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("voice_glide", 1), "Glide", glideRange, 0.045f));
        g->addChild (
            std::make_unique<IParam> (juce::ParameterID ("voice_max", 1), "Polyphony", 1, dsp::kMaxVoices, 16));
        g->addChild (std::make_unique<CParam> (juce::ParameterID ("quality_os", 1), "Oversampling",
                                               juce::StringArray { "1x", "2x", "4x" }, 0));
        g->addChild (std::make_unique<IParam> (juce::ParameterID ("voice_bend", 1), "Bend Range", 1, 24, 12));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("master_gain", 1), "Master Gain",
                                               Range (-24.0f, 12.0f), -3.0f));
        for (int m = 1; m <= 4; ++m)
            g->addChild (std::make_unique<FParam> (juce::ParameterID ("macro_" + juce::String (m), 1),
                                                   "Macro " + juce::String (m), Range (0.0f, 1.0f), 0.0f));
        layout.add (std::move (g));
    }

    // 3 Full Wavetable Oscillators (OSC A, OSC B, OSC C)
    addOscGroup (layout, "oscA", "OSC A", true, 2, 5, 0.22f, 0.80f, -1);
    addOscGroup (layout, "oscB", "OSC B", true, 5, 3, 0.14f, 0.55f, 0);
    addOscGroup (layout, "oscC", "OSC C", false, 0, 1, 0.12f, 0.50f, 0);

    // Sub + Sampler/Noise
    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("subnoise", "Sub & Sampler", "|");
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("sub_on", 1), "Sub On", true));
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID ("sub_shape", 1), "Sub Shape", dsp::subShapeNames(), 0));
        g->addChild (std::make_unique<IParam> (juce::ParameterID ("sub_oct", 1), "Sub Octave", -2, 0, -1));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("sub_phase", 1), "Sub Phase", Range (0.0f, 1.0f), 0.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("sub_drive", 1), "Sub Drive", Range (0.0f, 1.0f), 0.12f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("sub_level", 1), "Sub Level", Range (0.0f, 1.0f), 0.65f));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("sub_direct", 1), "Sub Direct Out", true));

        g->addChild (std::make_unique<BParam> (juce::ParameterID ("noise_on", 1), "Noise On", false));
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID ("noise_type", 1), "Noise Type", dsp::noiseTypeNames(), 5));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("noise_color", 1), "Noise Color", Range (0.0f, 1.0f), 0.55f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("noise_pitch", 1), "Noise Pitch",
                                               Range (-24.0f, 24.0f), 0.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("noise_phase", 1), "Noise Phase", Range (0.0f, 1.0f), 0.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("noise_pan", 1), "Noise Pan", Range (-1.0f, 1.0f), 0.0f));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("noise_keytrack", 1), "Noise Keytrack", false));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("noise_oneShot", 1), "Noise One-Shot", false));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("noise_level", 1), "Noise Level", Range (0.0f, 1.0f), 0.25f));
        layout.add (std::move (g));
    }

    // Filter Routing + Filter 1 & Filter 2
    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("flt_route", "Filter Routing", "|");
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("flt_parallel", 1), "Parallel Filters", false));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("flt_oscA", 1), "OSC A -> Filter", true));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("flt_oscB", 1), "OSC B -> Filter", true));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("flt_oscC", 1), "OSC C -> Filter", true));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("flt_sub", 1), "Sub -> Filter", false));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("flt_noise", 1), "Noise -> Filter", true));
        layout.add (std::move (g));
    }
    addFilterGroup (layout, "flt1", "Filter 1", true, static_cast<int> (dsp::FilterType::lp24), 1400.0f);
    addFilterGroup (layout, "flt2", "Filter 2", false, static_cast<int> (dsp::FilterType::dualNotch), 850.0f);

    // 3 Envelopes
    Range timeRange (0.001f, 6.0f);
    timeRange.setSkewForCentre (0.35f);
    for (int e = 1; e <= dsp::kNumEnvs; ++e)
    {
        const auto p = "env" + juce::String (e);
        const auto t = "ENV " + juce::String (e);
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> (p, t, "|");
        g->addChild (std::make_unique<FParam> (juce::ParameterID (p + "_att", 1), t + " Attack", timeRange,
                                               e == 1 ? 0.004f : 0.002f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID (p + "_hold", 1), t + " Hold", Range (0.0f, 1.0f), 0.0f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID (p + "_dec", 1), t + " Decay", timeRange,
                                               e == 3 ? 0.08f : 0.42f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID (p + "_sus", 1), t + " Sustain", Range (0.0f, 1.0f),
                                               e == 1 ? 0.85f : (e == 2 ? 0.25f : 0.0f)));
        g->addChild (std::make_unique<FParam> (juce::ParameterID (p + "_rel", 1), t + " Release", timeRange, 0.09f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID (p + "_curve", 1), t + " Curve", Range (-1.0f, 1.0f), -0.35f));
        layout.add (std::move (g));
    }

    // 6 Drawable MSEG LFOs
    Range rateRange (0.05f, 32.0f);
    rateRange.setSkewForCentre (2.5f);
    for (int l = 1; l <= dsp::kNumLfos; ++l)
    {
        const auto p = "lfo" + juce::String (l);
        const auto t = "LFO " + juce::String (l);
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> (p, t, "|");
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID (p + "_mode", 1), t + " Mode", dsp::lfoModeNames(), 0));
        g->addChild (std::make_unique<CParam> (juce::ParameterID (p + "_sync", 1), t + " Sync", dsp::lfoSyncNames(),
                                               l == 1 ? 7 : 10));
        g->addChild (std::make_unique<FParam> (juce::ParameterID (p + "_rate", 1), t + " Rate", rateRange, 2.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID (p + "_smooth", 1), t + " Smooth", Range (0.0f, 1.0f), 0.06f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID (p + "_phase", 1), t + " Phase", Range (0.0f, 1.0f), 0.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID (p + "_delay", 1), t + " Delay", Range (0.0f, 2.0f), 0.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID (p + "_rise", 1), t + " Rise", Range (0.0f, 2.0f), 0.0f));
        g->addChild (std::make_unique<BParam> (juce::ParameterID (p + "_bipolar", 1), t + " Bipolar", false));
        g->addChild (std::make_unique<BParam> (juce::ParameterID (p + "_anchor", 1), t + " Anchor", false));
        layout.add (std::move (g));
    }

    // 2 Dedicated Random / Chaos LFOs (Vital!)
    for (int r = 1; r <= dsp::kNumRandoms; ++r)
    {
        const auto p = "rand" + juce::String (r);
        const auto t = "RAND " + juce::String (r);
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> (p, t, "|");
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID (p + "_style", 1), t + " Style", dsp::randomStyleNames(), 0));
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID (p + "_sync", 1), t + " Sync", dsp::lfoSyncNames(), 7));
        g->addChild (std::make_unique<FParam> (juce::ParameterID (p + "_rate", 1), t + " Rate", rateRange, 1.5f));
        g->addChild (std::make_unique<BParam> (juce::ParameterID (p + "_bipolar", 1), t + " Bipolar", true));
        g->addChild (std::make_unique<BParam> (juce::ParameterID (p + "_stereo", 1), t + " Stereo", false));
        layout.add (std::move (g));
    }

    // 10-Slot Reorderable Serum 1 + Vital FX Rack
    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("fx", "FX Rack", "|");
        // 1. Distortion
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_distOn", 1), "Dist On", true));
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID ("fx_distMode", 1), "Dist Mode", dsp::distModeNames(), 0));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_distDrive", 1), "Dist Drive", Range (0.0f, 1.0f), 0.30f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_distTone", 1), "Dist Tone", Range (0.0f, 1.0f), 0.72f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_distQ", 1), "Dist Filter Q", Range (0.0f, 0.95f), 0.15f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_distMix", 1), "Dist Mix", Range (0.0f, 1.0f), 0.55f));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_distPreFlt", 1), "Dist Pre-Flt", false));

        // 2. Compressor / Multiband OTT
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_ottOn", 1), "OTT On", true));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_compMb", 1), "Comp Multiband", true));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_compThresh", 1), "Comp Thresh",
                                               Range (-40.0f, 0.0f), -14.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_compRatio", 1), "Comp Ratio", Range (1.0f, 20.0f), 4.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_compGain", 1), "Comp Gain", Range (-12.0f, 24.0f), 0.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_ottDepth", 1), "OTT Depth", Range (0.0f, 1.0f), 0.42f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_ottTime", 1), "OTT Time", Range (0.0f, 1.0f), 0.35f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_ottLow", 1), "OTT Low", Range (-12.0f, 12.0f), 1.5f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_ottMid", 1), "OTT Mid", Range (-12.0f, 12.0f), 0.5f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_ottHigh", 1), "OTT High", Range (-12.0f, 12.0f), 1.0f));

        // 3. Hyper / Dimension
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_chorusOn", 1), "Hyper On", false));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_chorusRate", 1), "Hyper Rate",
                                               Range (0.05f, 8.0f), 0.65f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_chorusDepth", 1), "Hyper Detune",
                                               Range (0.0f, 1.0f), 0.45f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_chorusMix", 1), "Hyper Mix", Range (0.0f, 1.0f), 0.30f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_dimSize", 1), "Dim Size", Range (0.0f, 1.0f), 0.35f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_dimMix", 1), "Dim Mix", Range (0.0f, 1.0f), 0.25f));

        // 4. Dedicated Serum Stereo Chorus
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_trueChorusOn", 1), "Chorus On", false));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_trueChorusRate", 1), "Chorus Rate",
                                               Range (0.05f, 8.0f), 0.55f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_trueChorusD1", 1), "Chorus Delay 1",
                                               Range (1.0f, 25.0f), 6.5f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_trueChorusD2", 1), "Chorus Delay 2",
                                               Range (1.0f, 30.0f), 11.5f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_trueChorusDepth", 1), "Chorus Depth",
                                               Range (0.0f, 1.0f), 0.45f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_trueChorusFb", 1), "Chorus Feedback",
                                               Range (0.0f, 0.85f), 0.20f));
        Range chorusLpfRange (400.0f, 18000.0f);
        chorusLpfRange.setSkewForCentre (4000.0f);
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_trueChorusLpf", 1), "Chorus LPF", chorusLpfRange,
                                               9500.0f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_trueChorusMix", 1), "Chorus Mix",
                                               Range (0.0f, 1.0f), 0.40f));

        // 5. Stereo Flanger
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_flangerOn", 1), "Flanger On", false));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_flangerRate", 1), "Flanger Rate",
                                               Range (0.05f, 8.0f), 0.45f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_flangerDepth", 1), "Flanger Depth",
                                               Range (0.0f, 1.0f), 0.55f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_flangerFb", 1), "Flanger Feedback",
                                               Range (0.0f, 0.95f), 0.55f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_flangerPhase", 1), "Flanger Phase",
                                               Range (0.0f, 1.0f), 0.25f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_flangerMix", 1), "Flanger Mix",
                                               Range (0.0f, 1.0f), 0.40f));

        // 6. 8-Stage Phaser
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_phaserOn", 1), "Phaser On", false));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_phaserRate", 1), "Phaser Rate",
                                               Range (0.05f, 8.0f), 0.38f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_phaserDepth", 1), "Phaser Depth",
                                               Range (0.0f, 1.0f), 0.60f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_phaserFb", 1), "Phaser Feedback",
                                               Range (0.0f, 0.95f), 0.55f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_phaserMix", 1), "Phaser Mix", Range (0.0f, 1.0f), 0.40f));

        // 7. Tempo-Synced Stereo Delay
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_delayOn", 1), "Delay On", false));
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID ("fx_delayMode", 1), "Delay Mode", dsp::delayModeNames(), 1));
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID ("fx_delaySyncL", 1), "Delay L", dsp::lfoSyncNames(), 9));
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID ("fx_delaySyncR", 1), "Delay R", dsp::lfoSyncNames(), 7));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_delayFb", 1), "Delay Feedback",
                                               Range (0.0f, 0.92f), 0.42f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_delayFilter", 1), "Delay Filter",
                                               Range (0.0f, 1.0f), 0.65f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_delayMix", 1), "Delay Mix", Range (0.0f, 1.0f), 0.25f));

        // 8. Studio Reverb (Plate / Hall + Spin)
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_reverbOn", 1), "Reverb On", false));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_reverbHall", 1), "Reverb Hall", false));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_reverbSize", 1), "Reverb Size",
                                               Range (0.0f, 1.0f), 0.48f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_reverbDecay", 1), "Reverb Decay",
                                               Range (0.0f, 1.0f), 0.50f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_reverbPreDelay", 1), "Reverb Pre-Delay",
                                               Range (0.0f, 0.15f), 0.02f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_reverbDamp", 1), "Reverb Damp",
                                               Range (0.0f, 1.0f), 0.45f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_reverbLowCut", 1), "Reverb Low Cut",
                                               Range (40.0f, 1200.0f), 200.0f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_reverbSpin", 1), "Reverb Spin",
                                               Range (0.0f, 1.0f), 0.35f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_reverbSpinDepth", 1), "Reverb Spin Depth",
                                               Range (0.0f, 1.0f), 0.25f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_reverbMix", 1), "Reverb Mix", Range (0.0f, 1.0f), 0.22f));

        // 9. Parametric EQ (Selectable Band Shapes) + Sub Mono Maker + Limiter
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_eqOn", 1), "EQ On", true));
        g->addChild (
            std::make_unique<CParam> (juce::ParameterID ("fx_eqLowMode", 1), "EQ Low Mode", dsp::eqLowModeNames(), 0));
        Range lowFreqRange (30.0f, 800.0f);
        lowFreqRange.setSkewForCentre (140.0f);
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_eqLowFreq", 1), "EQ Low Freq", lowFreqRange, 90.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_eqLow", 1), "EQ Low", Range (-12.0f, 12.0f), 1.5f));
        Range midFreqRange (150.0f, 4000.0f);
        midFreqRange.setSkewForCentre (700.0f);
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_eqMidFreq", 1), "EQ Mid Freq", midFreqRange, 650.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_eqMidQ", 1), "EQ Mid Q", Range (0.35f, 4.0f), 1.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_eqMid", 1), "EQ Mid", Range (-12.0f, 12.0f), 0.0f));
        g->addChild (std::make_unique<CParam> (juce::ParameterID ("fx_eqHighMode", 1), "EQ High Mode",
                                               dsp::eqHighModeNames(), 0));
        Range highFreqRange (1200.0f, 16000.0f);
        highFreqRange.setSkewForCentre (4500.0f);
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_eqHighFreq", 1), "EQ High Freq", highFreqRange, 4500.0f));
        g->addChild (
            std::make_unique<FParam> (juce::ParameterID ("fx_eqHigh", 1), "EQ High", Range (-12.0f, 12.0f), 1.0f));
        g->addChild (std::make_unique<FParam> (juce::ParameterID ("fx_monoBelow", 1), "Sub Mono Hz",
                                               Range (0.0f, 300.0f), 120.0f));
        g->addChild (std::make_unique<BParam> (juce::ParameterID ("fx_limiterOn", 1), "Limiter On", true));
        layout.add (std::move (g));
    }

    // 9. FX Filter (3rd multi-mode filter in FX rack!)
    addFilterGroup (layout, "fxFlt", "FX Filter", false, static_cast<int> (dsp::FilterType::lpBpHpBlend), 2400.0f);

    return layout;
}

void ParameterCache::bind (juce::AudioProcessorValueTreeState& apvts)
{
    auto p = [&apvts] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    mono = p ("voice_mono");
    legato = p ("voice_legato");
    alwaysGlide = p ("voice_alwaysGlide");
    glide = p ("voice_glide");
    maxVoices = p ("voice_max");
    oversampling = p ("quality_os");
    bendRange = p ("voice_bend");
    masterGain = p ("master_gain");

    auto bindOsc = [&p] (OscPtrs& o, const juce::String& pre)
    {
        o.on = p (pre + "_on");
        o.table = p (pre + "_table");
        o.wtPos = p (pre + "_wtPos");
        o.warpMode = p (pre + "_warpMode");
        o.warp = p (pre + "_warp");
        o.specMode = p (pre + "_specMode");
        o.spec = p (pre + "_spec");
        o.unison = p (pre + "_unison");
        o.detune = p (pre + "_detune");
        o.blend = p (pre + "_blend");
        o.width = p (pre + "_width");
        o.power = p (pre + "_power");
        o.stack = p (pre + "_stack");
        o.unisonMode = p (pre + "_unisonMode");
        o.unisonRange = p (pre + "_unisonRange");
        o.unisonWt = p (pre + "_unisonWt");
        o.unisonWarp = p (pre + "_unisonWarp");
        o.phase = p (pre + "_phase");
        o.phaseRand = p (pre + "_phaseRand");
        o.stereoPhase = p (pre + "_stereoPhase");
        o.oct = p (pre + "_oct");
        o.semi = p (pre + "_semi");
        o.fine = p (pre + "_fine");
        o.level = p (pre + "_level");
        o.pan = p (pre + "_pan");
    };
    bindOsc (oscA, "oscA");
    bindOsc (oscB, "oscB");
    bindOsc (oscC, "oscC");

    subOn = p ("sub_on");
    subShape = p ("sub_shape");
    subOct = p ("sub_oct");
    subPhase = p ("sub_phase");
    subDrive = p ("sub_drive");
    subLevel = p ("sub_level");
    subDirect = p ("sub_direct");

    noiseOn = p ("noise_on");
    noiseType = p ("noise_type");
    noiseColor = p ("noise_color");
    noisePitch = p ("noise_pitch");
    noisePhase = p ("noise_phase");
    noisePan = p ("noise_pan");
    noiseKeytrack = p ("noise_keytrack");
    noiseOneShot = p ("noise_oneShot");
    noiseLevel = p ("noise_level");

    fltParallel = p ("flt_parallel");
    oscAToF1 = p ("flt_oscA");
    oscBToF1 = p ("flt_oscB");
    oscCToF1 = p ("flt_oscC");
    subToF1 = p ("flt_sub");
    noiseToF1 = p ("flt_noise");

    auto bindFlt = [&p] (FilterPtrs& f, const juce::String& pre)
    {
        f.on = p (pre + "_on");
        f.type = p (pre + "_type");
        f.cutoff = p (pre + "_cutoff");
        f.res = p (pre + "_res");
        f.drive = p (pre + "_drive");
        f.morph = p (pre + "_morph");
        f.mix = p (pre + "_mix");
        f.keytrack = p (pre + "_keytrack");
        f.pan = p (pre + "_pan");
    };
    bindFlt (flt1, "flt1");
    bindFlt (flt2, "flt2");
    bindFlt (fxFlt, "fxFlt");

    for (int e = 0; e < dsp::kNumEnvs; ++e)
    {
        const auto pre = "env" + juce::String (e + 1);
        auto& ep = envs[static_cast<std::size_t> (e)];
        ep.attack = p (pre + "_att");
        ep.hold = p (pre + "_hold");
        ep.decay = p (pre + "_dec");
        ep.sustain = p (pre + "_sus");
        ep.release = p (pre + "_rel");
        ep.curve = p (pre + "_curve");
    }

    for (int l = 0; l < dsp::kNumLfos; ++l)
    {
        const auto pre = "lfo" + juce::String (l + 1);
        auto& lp = lfos[static_cast<std::size_t> (l)];
        lp.mode = p (pre + "_mode");
        lp.sync = p (pre + "_sync");
        lp.rate = p (pre + "_rate");
        lp.smooth = p (pre + "_smooth");
        lp.phase = p (pre + "_phase");
        lp.delay = p (pre + "_delay");
        lp.rise = p (pre + "_rise");
        lp.bipolar = p (pre + "_bipolar");
        lp.anchor = p (pre + "_anchor");
    }

    for (int r = 0; r < dsp::kNumRandoms; ++r)
    {
        const auto pre = "rand" + juce::String (r + 1);
        auto& rp = randoms[static_cast<std::size_t> (r)];
        rp.style = p (pre + "_style");
        rp.sync = p (pre + "_sync");
        rp.rate = p (pre + "_rate");
        rp.bipolar = p (pre + "_bipolar");
        rp.stereo = p (pre + "_stereo");
    }

    for (int m = 0; m < 4; ++m)
        macros[static_cast<std::size_t> (m)] = p ("macro_" + juce::String (m + 1));

    distOn = p ("fx_distOn");
    distMode = p ("fx_distMode");
    distDrive = p ("fx_distDrive");
    distTone = p ("fx_distTone");
    distQ = p ("fx_distQ");
    distMix = p ("fx_distMix");
    distPreFilter = p ("fx_distPreFlt");

    ottOn = p ("fx_ottOn");
    compMb = p ("fx_compMb");
    compThresh = p ("fx_compThresh");
    compRatio = p ("fx_compRatio");
    compGain = p ("fx_compGain");
    ottDepth = p ("fx_ottDepth");
    ottTime = p ("fx_ottTime");
    ottLow = p ("fx_ottLow");
    ottMid = p ("fx_ottMid");
    ottHigh = p ("fx_ottHigh");

    chorusOn = p ("fx_chorusOn");
    chorusRate = p ("fx_chorusRate");
    chorusDepth = p ("fx_chorusDepth");
    chorusMix = p ("fx_chorusMix");
    dimSize = p ("fx_dimSize");
    dimMix = p ("fx_dimMix");

    trueChorusOn = p ("fx_trueChorusOn");
    trueChorusRate = p ("fx_trueChorusRate");
    trueChorusD1 = p ("fx_trueChorusD1");
    trueChorusD2 = p ("fx_trueChorusD2");
    trueChorusDepth = p ("fx_trueChorusDepth");
    trueChorusFb = p ("fx_trueChorusFb");
    trueChorusLpf = p ("fx_trueChorusLpf");
    trueChorusMix = p ("fx_trueChorusMix");

    flangerOn = p ("fx_flangerOn");
    flangerRate = p ("fx_flangerRate");
    flangerDepth = p ("fx_flangerDepth");
    flangerFb = p ("fx_flangerFb");
    flangerPhase = p ("fx_flangerPhase");
    flangerMix = p ("fx_flangerMix");

    phaserOn = p ("fx_phaserOn");
    phaserRate = p ("fx_phaserRate");
    phaserDepth = p ("fx_phaserDepth");
    phaserFb = p ("fx_phaserFb");
    phaserMix = p ("fx_phaserMix");

    delayOn = p ("fx_delayOn");
    delayMode = p ("fx_delayMode");
    delaySyncL = p ("fx_delaySyncL");
    delaySyncR = p ("fx_delaySyncR");
    delayFb = p ("fx_delayFb");
    delayFilter = p ("fx_delayFilter");
    delayMix = p ("fx_delayMix");

    reverbOn = p ("fx_reverbOn");
    reverbHall = p ("fx_reverbHall");
    reverbSize = p ("fx_reverbSize");
    reverbDecay = p ("fx_reverbDecay");
    reverbPreDelay = p ("fx_reverbPreDelay");
    reverbDamp = p ("fx_reverbDamp");
    reverbLowCut = p ("fx_reverbLowCut");
    reverbSpin = p ("fx_reverbSpin");
    reverbSpinDepth = p ("fx_reverbSpinDepth");
    reverbMix = p ("fx_reverbMix");

    eqOn = p ("fx_eqOn");
    eqLowMode = p ("fx_eqLowMode");
    eqLowFreq = p ("fx_eqLowFreq");
    eqLow = p ("fx_eqLow");
    eqMidFreq = p ("fx_eqMidFreq");
    eqMidQ = p ("fx_eqMidQ");
    eqMid = p ("fx_eqMid");
    eqHighMode = p ("fx_eqHighMode");
    eqHighFreq = p ("fx_eqHighFreq");
    eqHigh = p ("fx_eqHigh");
    monoBelow = p ("fx_monoBelow");
    limiterOn = p ("fx_limiterOn");
}

dsp::SynthParams ParameterCache::snapshot() const noexcept
{
    dsp::SynthParams s;
    s.monoMode = get (mono, 1.0f) >= 0.5f;
    s.legatoMode = get (legato, 1.0f) >= 0.5f;
    s.alwaysGlide = get (alwaysGlide, 0.0f) >= 0.5f;
    s.glideSec = get (glide, 0.045f);
    s.maxVoices = juce::jlimit (1, dsp::kMaxVoices, juce::roundToInt (get (maxVoices, 16.0f)));
    s.oversampling = juce::jlimit (0, 2, juce::roundToInt (get (oversampling, 0.0f)));
    s.pitchBendRange = juce::roundToInt (get (bendRange, 12.0f));
    s.masterGainDb = get (masterGain, -3.0f);

    auto readOsc = [this] (const OscPtrs& o, int& outTable) -> dsp::OscParams
    {
        dsp::OscParams r;
        r.enabled = get (o.on, 1.0f) >= 0.5f;
        outTable = juce::roundToInt (get (o.table, 0.0f));
        r.wtPos = get (o.wtPos, 0.0f);
        r.warpMode = static_cast<dsp::WarpMode> (
            juce::jlimit (0, static_cast<int> (dsp::WarpMode::count) - 1, juce::roundToInt (get (o.warpMode, 0.0f))));
        r.warpAmount = get (o.warp, 0.0f);
        r.spectralMode = static_cast<dsp::SpectralMorph> (juce::jlimit (
            0, static_cast<int> (dsp::SpectralMorph::count) - 1, juce::roundToInt (get (o.specMode, 0.0f))));
        r.spectralAmount = get (o.spec, 0.0f);
        r.unisonVoices = juce::jlimit (1, dsp::kMaxUnisonVoices, juce::roundToInt (get (o.unison, 1.0f)));
        r.unisonDetune = get (o.detune, 0.15f);
        r.unisonBlend = get (o.blend, 0.75f);
        r.unisonWidth = get (o.width, 0.85f);
        r.unisonPower = get (o.power, 0.0f);
        r.stack = static_cast<dsp::UnisonStack> (
            juce::jlimit (0, static_cast<int> (dsp::UnisonStack::count) - 1, juce::roundToInt (get (o.stack, 0.0f))));
        r.unisonMode = static_cast<dsp::UnisonMode> (juce::jlimit (0, static_cast<int> (dsp::UnisonMode::count) - 1,
                                                                   juce::roundToInt (get (o.unisonMode, 0.0f))));
        r.unisonRange = get (o.unisonRange, 2.0f);
        r.unisonWtSpread = get (o.unisonWt, 0.0f);
        r.unisonWarpSpread = get (o.unisonWarp, 0.0f);
        r.phaseOffset = get (o.phase, 0.0f);
        r.phaseRandom = get (o.phaseRand, 0.0f);
        r.stereoPhase = get (o.stereoPhase, 0.0f);
        r.pitchSemi = get (o.oct, 0.0f) * 12.0f + get (o.semi, 0.0f) + get (o.fine, 0.0f) * 0.01f;
        r.level = get (o.level, 0.8f);
        r.pan = get (o.pan, 0.0f);
        return r;
    };
    s.oscA = readOsc (oscA, s.oscATable);
    s.oscB = readOsc (oscB, s.oscBTable);
    s.oscC = readOsc (oscC, s.oscCTable);

    s.subEnabled = get (subOn, 1.0f) >= 0.5f;
    s.subShape = static_cast<dsp::SubShape> (
        juce::jlimit (0, static_cast<int> (dsp::SubShape::count) - 1, juce::roundToInt (get (subShape, 0.0f))));
    s.subOctave = juce::roundToInt (get (subOct, -1.0f));
    s.subPhase = get (subPhase, 0.0f);
    s.subDrive = get (subDrive, 0.1f);
    s.subLevel = get (subLevel, 0.65f);
    s.subDirectOut = get (subDirect, 1.0f) >= 0.5f;

    s.noiseEnabled = get (noiseOn, 0.0f) >= 0.5f;
    s.noiseType = static_cast<dsp::NoiseType> (
        juce::jlimit (0, static_cast<int> (dsp::NoiseType::count) - 1, juce::roundToInt (get (noiseType, 5.0f))));
    s.noiseColor = get (noiseColor, 0.55f);
    s.noisePitch = get (noisePitch, 0.0f);
    s.noisePhase = get (noisePhase, 0.0f);
    s.noisePan = get (noisePan, 0.0f);
    s.noiseKeytrack = get (noiseKeytrack, 0.0f) >= 0.5f;
    s.noiseOneShot = get (noiseOneShot, 0.0f) >= 0.5f;
    s.noiseLevel = get (noiseLevel, 0.25f);

    s.filterParallel = get (fltParallel, 0.0f) >= 0.5f;
    s.oscAToF1 = get (oscAToF1, 1.0f) >= 0.5f;
    s.oscBToF1 = get (oscBToF1, 1.0f) >= 0.5f;
    s.oscCToF1 = get (oscCToF1, 1.0f) >= 0.5f;
    s.subToF1 = get (subToF1, 0.0f) >= 0.5f;
    s.noiseToF1 = get (noiseToF1, 1.0f) >= 0.5f;

    auto readFlt = [this] (const FilterPtrs& f) -> dsp::FilterParams
    {
        dsp::FilterParams r;
        r.enabled = get (f.on, 1.0f) >= 0.5f;
        r.type = static_cast<dsp::FilterType> (
            juce::jlimit (0, static_cast<int> (dsp::FilterType::count) - 1, juce::roundToInt (get (f.type, 3.0f))));
        r.cutoffHz = get (f.cutoff, 1400.0f);
        r.resonance = get (f.res, 0.25f);
        r.drive = get (f.drive, 0.15f);
        r.morph = get (f.morph, 0.5f);
        r.mix = get (f.mix, 1.0f);
        r.keytrack = get (f.keytrack, 0.0f);
        r.pan = get (f.pan, 0.0f);
        return r;
    };
    s.filter1 = readFlt (flt1);
    s.filter2 = readFlt (flt2);
    s.fx.fxFilter = readFlt (fxFlt);

    for (int e = 0; e < dsp::kNumEnvs; ++e)
    {
        const auto& ep = envs[static_cast<std::size_t> (e)];
        auto& dst = s.envs[static_cast<std::size_t> (e)];
        dst.attackSec = get (ep.attack, 0.004f);
        dst.holdSec = get (ep.hold, 0.0f);
        dst.decaySec = get (ep.decay, 0.35f);
        dst.sustain = get (ep.sustain, 0.75f);
        dst.releaseSec = get (ep.release, 0.08f);
        dst.curve = get (ep.curve, -0.35f);
    }

    for (int l = 0; l < dsp::kNumLfos; ++l)
    {
        const auto& lp = lfos[static_cast<std::size_t> (l)];
        auto& dst = s.lfos[static_cast<std::size_t> (l)];
        dst.mode = static_cast<dsp::LfoMode> (
            juce::jlimit (0, static_cast<int> (dsp::LfoMode::count) - 1, juce::roundToInt (get (lp.mode, 0.0f))));
        dst.sync = static_cast<dsp::LfoSyncRate> (
            juce::jlimit (0, static_cast<int> (dsp::LfoSyncRate::count) - 1, juce::roundToInt (get (lp.sync, 7.0f))));
        dst.rateHz = get (lp.rate, 2.0f);
        dst.smooth = get (lp.smooth, 0.06f);
        dst.phaseOffset = get (lp.phase, 0.0f);
        dst.delaySec = get (lp.delay, 0.0f);
        dst.riseSec = get (lp.rise, 0.0f);
        dst.bipolar = get (lp.bipolar, 0.0f) >= 0.5f;
        dst.anchor = get (lp.anchor, 0.0f) >= 0.5f;
    }

    for (int r = 0; r < dsp::kNumRandoms; ++r)
    {
        const auto& rp = randoms[static_cast<std::size_t> (r)];
        auto& dst = s.randoms[static_cast<std::size_t> (r)];
        dst.style = static_cast<dsp::RandomStyle> (
            juce::jlimit (0, static_cast<int> (dsp::RandomStyle::count) - 1, juce::roundToInt (get (rp.style, 0.0f))));
        dst.sync = static_cast<dsp::LfoSyncRate> (
            juce::jlimit (0, static_cast<int> (dsp::LfoSyncRate::count) - 1, juce::roundToInt (get (rp.sync, 7.0f))));
        dst.rateHz = get (rp.rate, 1.5f);
        dst.bipolar = get (rp.bipolar, 1.0f) >= 0.5f;
        dst.stereo = get (rp.stereo, 0.0f) >= 0.5f;
    }

    for (int m = 0; m < 4; ++m)
        s.macros[static_cast<std::size_t> (m)] = get (macros[static_cast<std::size_t> (m)], 0.0f);

    s.fx.distOn = get (distOn, 1.0f) >= 0.5f;
    s.fx.distMode = static_cast<dsp::DistMode> (
        juce::jlimit (0, static_cast<int> (dsp::DistMode::count) - 1, juce::roundToInt (get (distMode, 0.0f))));
    s.fx.distDrive = get (distDrive, 0.3f);
    s.fx.distTone = get (distTone, 0.72f);
    s.fx.distFilterQ = get (distQ, 0.15f);
    s.fx.distMix = get (distMix, 0.55f);
    s.fx.distPreFilter = get (distPreFilter, 0.0f) >= 0.5f;

    s.fx.ottOn = get (ottOn, 1.0f) >= 0.5f;
    s.fx.compMultiband = get (compMb, 1.0f) >= 0.5f;
    s.fx.compThresholdDb = get (compThresh, -14.0f);
    s.fx.compRatio = get (compRatio, 4.0f);
    s.fx.compGainDb = get (compGain, 0.0f);
    s.fx.ottDepth = get (ottDepth, 0.42f);
    s.fx.ottTime = get (ottTime, 0.35f);
    s.fx.ottLowGain = get (ottLow, 1.5f);
    s.fx.ottMidGain = get (ottMid, 0.5f);
    s.fx.ottHighGain = get (ottHigh, 1.0f);

    s.fx.chorusOn = get (chorusOn, 0.0f) >= 0.5f;
    s.fx.chorusRate = get (chorusRate, 0.65f);
    s.fx.chorusDepth = get (chorusDepth, 0.45f);
    s.fx.chorusMix = get (chorusMix, 0.30f);
    s.fx.dimSize = get (dimSize, 0.35f);
    s.fx.dimMix = get (dimMix, 0.25f);

    s.fx.trueChorusOn = get (trueChorusOn, 0.0f) >= 0.5f;
    s.fx.trueChorusRate = get (trueChorusRate, 0.55f);
    s.fx.trueChorusDelay1Ms = get (trueChorusD1, 6.5f);
    s.fx.trueChorusDelay2Ms = get (trueChorusD2, 11.5f);
    s.fx.trueChorusDepth = get (trueChorusDepth, 0.45f);
    s.fx.trueChorusFeedback = get (trueChorusFb, 0.20f);
    s.fx.trueChorusLpfHz = get (trueChorusLpf, 9500.0f);
    s.fx.trueChorusMix = get (trueChorusMix, 0.40f);

    s.fx.flangerOn = get (flangerOn, 0.0f) >= 0.5f;
    s.fx.flangerRate = get (flangerRate, 0.45f);
    s.fx.flangerDepth = get (flangerDepth, 0.55f);
    s.fx.flangerFeedback = get (flangerFb, 0.55f);
    s.fx.flangerPhase = get (flangerPhase, 0.25f);
    s.fx.flangerMix = get (flangerMix, 0.40f);

    s.fx.phaserOn = get (phaserOn, 0.0f) >= 0.5f;
    s.fx.phaserRate = get (phaserRate, 0.38f);
    s.fx.phaserDepth = get (phaserDepth, 0.60f);
    s.fx.phaserFeedback = get (phaserFb, 0.55f);
    s.fx.phaserMix = get (phaserMix, 0.40f);

    s.fx.delayOn = get (delayOn, 0.0f) >= 0.5f;
    s.fx.delayMode = static_cast<dsp::DelayMode> (
        juce::jlimit (0, static_cast<int> (dsp::DelayMode::count) - 1, juce::roundToInt (get (delayMode, 1.0f))));
    s.fx.delaySyncL = static_cast<dsp::LfoSyncRate> (
        juce::jlimit (0, static_cast<int> (dsp::LfoSyncRate::count) - 1, juce::roundToInt (get (delaySyncL, 9.0f))));
    s.fx.delaySyncR = static_cast<dsp::LfoSyncRate> (
        juce::jlimit (0, static_cast<int> (dsp::LfoSyncRate::count) - 1, juce::roundToInt (get (delaySyncR, 7.0f))));
    s.fx.delayFeedback = get (delayFb, 0.42f);
    s.fx.delayFilter = get (delayFilter, 0.65f);
    s.fx.delayMix = get (delayMix, 0.25f);

    s.fx.reverbOn = get (reverbOn, 0.0f) >= 0.5f;
    s.fx.reverbHall = get (reverbHall, 0.0f) >= 0.5f;
    s.fx.reverbSize = get (reverbSize, 0.48f);
    s.fx.reverbDecay = get (reverbDecay, 0.50f);
    s.fx.reverbPreDelay = get (reverbPreDelay, 0.02f);
    s.fx.reverbDamp = get (reverbDamp, 0.45f);
    s.fx.reverbLowCut = get (reverbLowCut, 200.0f);
    s.fx.reverbSpin = get (reverbSpin, 0.35f);
    s.fx.reverbSpinDepth = get (reverbSpinDepth, 0.25f);
    s.fx.reverbMix = get (reverbMix, 0.22f);

    s.fx.eqOn = get (eqOn, 1.0f) >= 0.5f;
    s.fx.eqLowMode = static_cast<dsp::EqBandMode> (
        juce::jlimit (0, static_cast<int> (dsp::EqBandMode::count) - 1, juce::roundToInt (get (eqLowMode, 0.0f))));
    s.fx.eqLowFreq = get (eqLowFreq, 90.0f);
    s.fx.eqLowDb = get (eqLow, 1.5f);
    s.fx.eqMidFreq = get (eqMidFreq, 650.0f);
    s.fx.eqMidQ = get (eqMidQ, 1.0f);
    s.fx.eqMidDb = get (eqMid, 0.0f);
    s.fx.eqHighMode = static_cast<dsp::EqBandMode> (
        juce::jlimit (0, static_cast<int> (dsp::EqBandMode::count) - 1, juce::roundToInt (get (eqHighMode, 0.0f))));
    s.fx.eqHighFreq = get (eqHighFreq, 4500.0f);
    s.fx.eqHighDb = get (eqHigh, 1.0f);
    s.fx.monoBelowHz = get (monoBelow, 120.0f);
    s.fx.limiterOn = get (limiterOn, 1.0f) >= 0.5f;

    return s;
}
} // namespace subforge::state
