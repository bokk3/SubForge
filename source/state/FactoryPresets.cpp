#include "state/FactoryPresets.h"

namespace subforge::state
{
namespace
{
using MS = dsp::ModSource;
using MD = dsp::ModDest;
using FT = dsp::FilterType;
using WM = dsp::WarpMode;
using DM = dsp::DistMode;
using LP = dsp::LfoShapePreset;

void setParam (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

std::vector<BassPreset> buildFactoryPresets()
{
    std::vector<BassPreset> list;

    // 1. Neuro Reese (Flagship default patch!)
    list.push_back ({ "Neuro Reese",
                      "Neuro & DnB",
                      { { "oscA_table", 2.0f },
                        { "oscA_wtPos", 0.35f },
                        { "oscA_unison", 7.0f },
                        { "oscA_detune", 0.28f },
                        { "oscA_warpMode", static_cast<float> (WM::bendPlusMinus) },
                        { "oscA_warp", 0.32f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 3.0f },
                        { "oscB_wtPos", 0.40f },
                        { "oscB_unison", 5.0f },
                        { "oscB_detune", 0.22f },
                        { "oscB_level", 0.62f },
                        { "sub_on", 1.0f },
                        { "sub_level", 0.70f },
                        { "sub_direct", 1.0f },
                        { "flt1_type", static_cast<float> (FT::lp24) },
                        { "flt1_cutoff", 950.0f },
                        { "flt1_res", 0.32f },
                        { "flt1_drive", 0.35f },
                        { "flt2_on", 1.0f },
                        { "flt2_type", static_cast<float> (FT::dualNotch) },
                        { "flt2_cutoff", 620.0f },
                        { "flt2_res", 0.62f },
                        { "fx_distOn", 1.0f },
                        { "fx_distMode", static_cast<float> (DM::asymFuzz) },
                        { "fx_distDrive", 0.42f },
                        { "fx_distMix", 0.58f },
                        { "fx_ottOn", 1.0f },
                        { "fx_ottDepth", 0.55f },
                        { "fx_chorusOn", 1.0f },
                        { "fx_chorusMix", 0.28f },
                        { "fx_monoBelow", 130.0f },
                        { "voice_glide", 0.065f } },
                      { { MS::lfo1, MD::filter2Cutoff, 0.48f, true, true },
                        { MS::lfo1, MD::oscAWtPos, 0.35f, false, true },
                        { MS::env2, MD::filter1Cutoff, 0.42f, false, true },
                        { MS::macro1, MD::filter1Cutoff, 0.55f, false, true },
                        { MS::macro2, MD::distDrive, 0.45f, false, true } },
                      { LP::sine, LP::wobble, LP::pluck, LP::neuroGate } });

    // 2. Mefjus Growl
    list.push_back ({ "Mefjus Growl",
                      "Neuro & DnB",
                      { { "oscA_table", 5.0f },
                        { "oscA_wtPos", 0.20f },
                        { "oscA_warpMode", static_cast<float> (WM::fmCross) },
                        { "oscA_warp", 0.48f },
                        { "oscA_unison", 3.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 0.0f },
                        { "oscB_wtPos", 0.0f },
                        { "oscB_oct", 1.0f },
                        { "oscB_level", 0.25f },
                        { "sub_level", 0.72f },
                        { "flt1_type", static_cast<float> (FT::formantVowel) },
                        { "flt1_cutoff", 820.0f },
                        { "flt1_res", 0.58f },
                        { "flt1_morph", 0.15f },
                        { "flt2_on", 1.0f },
                        { "flt2_type", static_cast<float> (FT::lp24) },
                        { "flt2_cutoff", 3200.0f },
                        { "fx_distDrive", 0.55f },
                        { "fx_distMix", 0.65f },
                        { "fx_ottDepth", 0.68f },
                        { "lfo1_sync", 7.0f } },
                      { { MS::lfo1, MD::filter1Morph, 0.72f, false, true },
                        { MS::lfo1, MD::oscAWarp, 0.38f, false, true },
                        { MS::lfo1, MD::filter1Cutoff, 0.28f, false, true },
                        { MS::macro1, MD::ottDepth, 0.30f, false, true } },
                      { LP::wobble, LP::sawDown, LP::pluck, LP::neuroGate } });

    // 3. Noisia Comb Tear
    list.push_back ({ "Noisia Comb Tear",
                      "Neuro & DnB",
                      { { "oscA_table", 19.0f },
                        { "oscA_wtPos", 0.45f },
                        { "oscA_unison", 5.0f },
                        { "oscA_detune", 0.32f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 22.0f },
                        { "oscB_level", 0.55f },
                        { "sub_level", 0.72f },
                        { "flt1_type", static_cast<float> (FT::combPlus) },
                        { "flt1_cutoff", 180.0f },
                        { "flt1_res", 0.72f },
                        { "flt1_drive", 0.45f },
                        { "flt2_on", 1.0f },
                        { "flt2_type", static_cast<float> (FT::lp24) },
                        { "flt2_cutoff", 2600.0f },
                        { "fx_distMode", static_cast<float> (DM::sineFold) },
                        { "fx_distDrive", 0.45f },
                        { "fx_ottDepth", 0.65f },
                        { "fx_phaserOn", 1.0f },
                        { "fx_phaserMix", 0.35f } },
                      { { MS::lfo1, MD::filter1Cutoff, 0.36f, true, true },
                        { MS::env2, MD::oscAWtPos, 0.45f, false, true },
                        { MS::macro1, MD::filter1Res, 0.25f, false, true } },
                      { LP::neuroGate, LP::sine, LP::pluck, LP::stepBass } });

    // 4. Liquid Sub Glide
    list.push_back ({ "Liquid Sub Glide",
                      "Neuro & DnB",
                      { { "oscA_table", 17.0f },
                        { "oscA_wtPos", 0.30f },
                        { "oscA_unison", 6.0f },
                        { "oscA_detune", 0.16f },
                        { "oscA_oct", -1.0f },
                        { "oscB_on", 0.0f },
                        { "sub_shape", 4.0f },
                        { "sub_level", 0.80f },
                        { "flt1_type", static_cast<float> (FT::lp24) },
                        { "flt1_cutoff", 480.0f },
                        { "flt1_res", 0.18f },
                        { "fx_distDrive", 0.18f },
                        { "fx_distMix", 0.30f },
                        { "fx_ottDepth", 0.25f },
                        { "fx_chorusOn", 1.0f },
                        { "fx_chorusMix", 0.32f },
                        { "voice_glide", 0.11f },
                        { "env1_att", 0.015f },
                        { "env1_rel", 0.18f } },
                      { { MS::lfo1, MD::oscAWtPos, 0.32f, false, true },
                        { MS::lfo1, MD::filter1Cutoff, 0.22f, false, true },
                        { MS::macro1, MD::filter1Cutoff, 0.50f, false, true } },
                      { LP::sine, LP::triangle, LP::pluck, LP::wobble } });

    // 5. Cyber Wobble (Dubstep)
    list.push_back ({ "Cyber Wobble",
                      "Dubstep",
                      { { "oscA_table", 10.0f },
                        { "oscA_wtPos", 0.30f },
                        { "oscA_warpMode", static_cast<float> (WM::fmSub) },
                        { "oscA_warp", 0.35f },
                        { "oscA_unison", 4.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 18.0f },
                        { "oscB_level", 0.50f },
                        { "sub_level", 0.72f },
                        { "flt1_type", static_cast<float> (FT::lp24) },
                        { "flt1_cutoff", 180.0f },
                        { "flt1_res", 0.48f },
                        { "flt1_drive", 0.42f },
                        { "lfo1_sync", 10.0f },
                        { "fx_distDrive", 0.52f },
                        { "fx_ottDepth", 0.62f } },
                      { { MS::lfo1, MD::filter1Cutoff, 0.68f, false, true },
                        { MS::lfo1, MD::oscAWtPos, 0.50f, false, true },
                        { MS::lfo1, MD::oscAWarp, 0.30f, false, true },
                        { MS::macro1, MD::filter1Res, 0.35f, false, true } },
                      { LP::wobble, LP::sawDown, LP::pluck, LP::stepBass } });

    // 6. Monster Vowel Talk
    list.push_back ({ "Monster Vowel Talk",
                      "Dubstep",
                      { { "oscA_table", 7.0f },
                        { "oscA_wtPos", 0.15f },
                        { "oscA_unison", 3.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 6.0f },
                        { "oscB_level", 0.65f },
                        { "oscB_oct", -1.0f },
                        { "sub_level", 0.75f },
                        { "flt1_type", static_cast<float> (FT::formantVowel) },
                        { "flt1_cutoff", 950.0f },
                        { "flt1_res", 0.65f },
                        { "flt1_morph", 0.10f },
                        { "fx_distDrive", 0.58f },
                        { "fx_ottDepth", 0.72f },
                        { "lfo1_sync", 7.0f } },
                      { { MS::lfo1, MD::filter1Morph, 0.85f, false, true },
                        { MS::lfo1, MD::oscAWtPos, 0.65f, false, true },
                        { MS::lfo1, MD::oscBWtPos, 0.65f, false, true } },
                      { LP::wobble, LP::sine, LP::pluck, LP::neuroGate } });

    // 7. Riddim Square
    list.push_back (
        { "Riddim Square",
          "Dubstep",
          { { "oscA_table", 11.0f },   { "oscA_wtPos", 0.45f },  { "oscA_warpMode", static_cast<float> (WM::pwm) },
            { "oscA_warp", 0.25f },    { "oscA_unison", 2.0f },  { "oscA_detune", 0.08f },
            { "oscA_oct", -1.0f },     { "oscB_table", 0.0f },   { "oscB_wtPos", 0.75f },
            { "oscB_oct", 0.0f },      { "oscB_level", 0.42f },  { "flt1_type", static_cast<float> (FT::bp24) },
            { "flt1_cutoff", 520.0f }, { "flt1_res", 0.62f },    { "fx_distMode", static_cast<float> (DM::hardClip) },
            { "fx_distDrive", 0.48f }, { "fx_ottDepth", 0.70f }, { "fx_phaserOn", 1.0f },
            { "fx_phaserMix", 0.42f }, { "lfo1_sync", 7.0f } },
          { { MS::lfo1, MD::filter1Cutoff, 0.55f, false, true },
            { MS::lfo1, MD::oscAWarp, 0.42f, false, true },
            { MS::lfo1, MD::oscALevel, 0.35f, false, true } },
          { LP::stepBass, LP::wobble, LP::pluck, LP::neuroGate } });

    // 8. Metallic Wavefold
    list.push_back ({ "Metallic Wavefold",
                      "Dubstep",
                      { { "oscA_table", 9.0f },
                        { "oscA_wtPos", 0.25f },
                        { "oscA_warpMode", static_cast<float> (WM::wavefold) },
                        { "oscA_warp", 0.42f },
                        { "oscA_unison", 3.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_on", 0.0f },
                        { "sub_level", 0.75f },
                        { "flt1_type", static_cast<float> (FT::combMinus) },
                        { "flt1_cutoff", 260.0f },
                        { "flt1_res", 0.66f },
                        { "fx_distMode", static_cast<float> (DM::sineFold) },
                        { "fx_distDrive", 0.50f },
                        { "fx_ottDepth", 0.66f } },
                      { { MS::lfo1, MD::oscAWarp, 0.52f, false, true },
                        { MS::lfo1, MD::oscAWtPos, 0.55f, false, true },
                        { MS::env2, MD::filter1Cutoff, 0.38f, false, true } },
                      { LP::pluck, LP::wobble, LP::sawDown, LP::neuroGate } });

    // 9. Acid 303 Squelch
    list.push_back ({ "Acid 303 Squelch",
                      "Techno & Acid",
                      { { "oscA_table", 4.0f },
                        { "oscA_wtPos", 0.35f },
                        { "oscA_unison", 1.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_on", 0.0f },
                        { "sub_on", 0.0f },
                        { "flt1_type", static_cast<float> (FT::acid18) },
                        { "flt1_cutoff", 160.0f },
                        { "flt1_res", 0.78f },
                        { "flt1_drive", 0.55f },
                        { "env2_dec", 0.24f },
                        { "env2_sus", 0.05f },
                        { "fx_distMode", static_cast<float> (DM::diodeRectify) },
                        { "fx_distDrive", 0.45f },
                        { "fx_distMix", 0.52f },
                        { "fx_ottDepth", 0.32f },
                        { "voice_glide", 0.055f } },
                      { { MS::env2, MD::filter1Cutoff, 0.72f, false, true },
                        { MS::velocity, MD::filter1Cutoff, 0.35f, false, true },
                        { MS::macro1, MD::filter1Cutoff, 0.55f, false, true },
                        { MS::macro2, MD::filter1Res, 0.22f, false, true } },
                      { LP::sawDown, LP::wobble, LP::pluck, LP::stepBass } });

    // 10. Warehouse Rumble
    list.push_back (
        { "Warehouse Rumble",
          "Techno & Acid",
          { { "oscA_table", 20.0f },
            { "oscA_wtPos", 0.55f },
            { "oscA_unison", 4.0f },
            { "oscA_detune", 0.18f },
            { "oscA_oct", -2.0f },
            { "oscB_on", 0.0f },
            { "sub_shape", 5.0f },
            { "sub_level", 0.85f },
            { "sub_direct", 0.0f },
            { "flt_sub", 1.0f },
            { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 220.0f },
            { "flt1_res", 0.22f },
            { "flt1_drive", 0.65f },
            { "fx_distDrive", 0.62f },
            { "fx_distMix", 0.65f },
            { "fx_reverbOn", 1.0f },
            { "fx_reverbSize", 0.55f },
            { "fx_reverbDecay", 0.60f },
            { "fx_reverbMix", 0.32f },
            { "fx_monoBelow", 160.0f },
            { "env1_dec", 0.65f },
            { "env1_rel", 0.28f } },
          { { MS::env3, MD::oscAPitch, 0.45f, false, true }, { MS::env2, MD::filter1Cutoff, 0.32f, false, true } },
          { LP::sawDown, LP::sine, LP::pluck, LP::wobble } });

    // 11. Industrial FM Bass
    list.push_back (
        { "Industrial FM Bass",
          "Techno & Acid",
          { { "oscA_table", 12.0f },
            { "oscA_wtPos", 0.45f },
            { "oscA_warpMode", static_cast<float> (WM::fmCross) },
            { "oscA_warp", 0.55f },
            { "oscA_unison", 2.0f },
            { "oscA_oct", -1.0f },
            { "oscB_table", 15.0f },
            { "oscB_oct", 1.0f },
            { "oscB_semi", 7.0f },
            { "oscB_level", 0.35f },
            { "noise_on", 1.0f },
            { "noise_type", 4.0f },
            { "noise_level", 0.22f },
            { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 680.0f },
            { "flt1_res", 0.45f },
            { "fx_distMode", static_cast<float> (DM::bitCrush) },
            { "fx_distDrive", 0.38f },
            { "fx_ottDepth", 0.55f } },
          { { MS::env2, MD::filter1Cutoff, 0.55f, false, true }, { MS::env2, MD::oscAWarp, 0.35f, false, true } },
          { LP::pluck, LP::stepBass, LP::sawDown, LP::neuroGate } });

    // 12. UK Garage Organ
    list.push_back ({ "UK Garage Organ",
                      "House & Garage",
                      { { "oscA_table", 14.0f },   { "oscA_wtPos", 0.50f },
                        { "oscA_unison", 2.0f },   { "oscA_detune", 0.06f },
                        { "oscA_oct", 0.0f },      { "oscB_table", 11.0f },
                        { "oscB_oct", -1.0f },     { "oscB_level", 0.55f },
                        { "sub_level", 0.62f },    { "flt1_type", static_cast<float> (FT::lp12) },
                        { "flt1_cutoff", 420.0f }, { "flt1_res", 0.25f },
                        { "env1_dec", 0.32f },     { "env1_sus", 0.12f },
                        { "env2_dec", 0.20f },     { "env2_sus", 0.05f },
                        { "fx_distDrive", 0.22f }, { "fx_ottDepth", 0.38f },
                        { "fx_chorusOn", 1.0f },   { "fx_chorusMix", 0.22f } },
                      { { MS::env2, MD::filter1Cutoff, 0.58f, false, true },
                        { MS::velocity, MD::filter1Cutoff, 0.28f, false, true } },
                      { LP::pluck, LP::sine, LP::wobble, LP::stepBass } });

    // 13. Donk FM Bounce
    list.push_back (
        { "Donk FM Bounce",
          "House & Garage",
          { { "oscA_table", 12.0f },
            { "oscA_wtPos", 0.35f },
            { "oscA_warpMode", static_cast<float> (WM::fmCross) },
            { "oscA_warp", 0.42f },
            { "oscA_unison", 1.0f },
            { "oscA_oct", 0.0f },
            { "oscB_table", 0.0f },
            { "oscB_oct", 2.0f },
            { "oscB_level", 0.15f },
            { "sub_level", 0.65f },
            { "noise_on", 1.0f },
            { "noise_type", 5.0f },
            { "noise_level", 0.32f },
            { "flt1_type", static_cast<float> (FT::lp12) },
            { "flt1_cutoff", 650.0f },
            { "env1_dec", 0.24f },
            { "env1_sus", 0.0f },
            { "env2_dec", 0.14f },
            { "env2_sus", 0.0f },
            { "fx_ottDepth", 0.48f } },
          { { MS::env2, MD::oscAWarp, 0.55f, false, true }, { MS::env2, MD::filter1Cutoff, 0.52f, false, true } },
          { LP::pluck, LP::sawDown, LP::wobble, LP::sine } });

    // 14. Deep Sub Pluck
    list.push_back ({ "Deep Sub Pluck",
                      "House & Garage",
                      { { "oscA_table", 1.0f },
                        { "oscA_wtPos", 0.55f },
                        { "oscA_unison", 3.0f },
                        { "oscA_detune", 0.10f },
                        { "oscA_oct", -1.0f },
                        { "oscB_on", 0.0f },
                        { "sub_shape", 4.0f },
                        { "sub_level", 0.72f },
                        { "flt1_type", static_cast<float> (FT::lp24) },
                        { "flt1_cutoff", 160.0f },
                        { "flt1_res", 0.20f },
                        { "env1_dec", 0.36f },
                        { "env1_sus", 0.18f },
                        { "env2_dec", 0.22f },
                        { "env2_sus", 0.0f },
                        { "fx_distDrive", 0.20f },
                        { "fx_distMix", 0.35f },
                        { "fx_ottDepth", 0.30f } },
                      { { MS::env2, MD::filter1Cutoff, 0.55f, false, true },
                        { MS::velocity, MD::filter1Cutoff, 0.30f, false, true } },
                      { LP::pluck, LP::sine, LP::wobble, LP::stepBass } });

    // 15. Future House Slap
    list.push_back (
        { "Future House Slap",
          "House & Garage",
          { { "oscA_table", 16.0f },   { "oscA_wtPos", 0.52f },  { "oscA_unison", 5.0f },
            { "oscA_detune", 0.16f },  { "oscA_oct", -1.0f },    { "oscB_table", 13.0f },
            { "oscB_level", 0.58f },   { "sub_level", 0.70f },   { "noise_on", 1.0f },
            { "noise_type", 5.0f },    { "noise_level", 0.35f }, { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 240.0f }, { "flt1_res", 0.30f },    { "env1_dec", 0.34f },
            { "env1_sus", 0.15f },     { "env2_dec", 0.19f },    { "env2_sus", 0.05f },
            { "fx_distDrive", 0.38f }, { "fx_ottDepth", 0.58f } },
          { { MS::env2, MD::filter1Cutoff, 0.65f, false, true }, { MS::env3, MD::oscAPitch, 0.22f, false, true } },
          { LP::pluck, LP::sawDown, LP::wobble, LP::neuroGate } });

    // 16. Pure Phase-Locked Sub
    list.push_back ({ "Pure Phase-Locked Sub",
                      "Clean Subs",
                      { { "oscA_on", 0.0f },
                        { "oscB_on", 0.0f },
                        { "sub_on", 1.0f },
                        { "sub_shape", 0.0f },
                        { "sub_oct", -1.0f },
                        { "sub_drive", 0.08f },
                        { "sub_level", 0.92f },
                        { "sub_direct", 1.0f },
                        { "fx_distOn", 0.0f },
                        { "fx_ottOn", 0.0f },
                        { "voice_glide", 0.035f },
                        { "env1_att", 0.004f },
                        { "env1_sus", 1.0f },
                        { "env1_rel", 0.06f } },
                      { { MS::macro1, MD::subDrive, 0.65f, false, true } },
                      { LP::sine, LP::triangle, LP::pluck, LP::wobble } });

    // 17. Warm 808 Boom
    list.push_back (
        { "Warm 808 Boom",
          "Clean Subs",
          { { "oscA_table", 20.0f },   { "oscA_wtPos", 0.32f },
            { "oscA_unison", 1.0f },   { "oscA_oct", -1.0f },
            { "oscA_level", 0.72f },   { "oscB_on", 0.0f },
            { "sub_shape", 5.0f },     { "sub_level", 0.78f },
            { "sub_drive", 0.28f },    { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 320.0f }, { "env1_att", 0.002f },
            { "env1_dec", 1.25f },     { "env1_sus", 0.0f },
            { "env1_rel", 0.25f },     { "env3_dec", 0.045f },
            { "env3_sus", 0.0f },      { "fx_distDrive", 0.32f },
            { "fx_distMix", 0.45f },   { "fx_ottDepth", 0.22f },
            { "fx_eqLow", 3.5f } },
          { { MS::env3, MD::oscAPitch, 0.65f, false, true }, { MS::macro1, MD::distDrive, 0.55f, false, true } },
          { LP::pluck, LP::sine, LP::sawDown, LP::wobble } });

    // 18. Analog Moog Fat
    list.push_back ({ "Analog Moog Fat",
                      "Clean Subs",
                      { { "oscA_table", 1.0f },
                        { "oscA_wtPos", 0.72f },
                        { "oscA_unison", 3.0f },
                        { "oscA_detune", 0.11f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 1.0f },
                        { "oscB_wtPos", 0.85f },
                        { "oscB_oct", -1.0f },
                        { "oscB_fine", 9.0f },
                        { "oscB_level", 0.72f },
                        { "sub_shape", 1.0f },
                        { "sub_level", 0.55f },
                        { "flt1_type", static_cast<float> (FT::lp24) },
                        { "flt1_cutoff", 340.0f },
                        { "flt1_res", 0.26f },
                        { "flt1_drive", 0.32f },
                        { "env2_dec", 0.38f },
                        { "env2_sus", 0.22f },
                        { "fx_distDrive", 0.22f },
                        { "fx_ottDepth", 0.20f } },
                      { { MS::env2, MD::filter1Cutoff, 0.48f, false, true },
                        { MS::macro1, MD::filter1Cutoff, 0.55f, false, true } },
                      { LP::sine, LP::triangle, LP::pluck, LP::wobble } });

    // 19. Jump-Up Frog
    list.push_back ({ "Jump-Up Frog",
                      "Neuro & DnB",
                      { { "oscA_table", 5.0f },
                        { "oscA_wtPos", 0.55f },
                        { "oscA_warpMode", static_cast<float> (WM::sync) },
                        { "oscA_warp", 0.35f },
                        { "oscA_unison", 2.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 12.0f },
                        { "oscB_oct", 1.0f },
                        { "oscB_level", 0.45f },
                        { "sub_level", 0.72f },
                        { "flt1_type", static_cast<float> (FT::bp24) },
                        { "flt1_cutoff", 480.0f },
                        { "flt1_res", 0.70f },
                        { "fx_distDrive", 0.60f },
                        { "fx_ottDepth", 0.75f },
                        { "lfo1_sync", 10.0f } },
                      { { MS::lfo1, MD::filter1Cutoff, 0.55f, false, true },
                        { MS::lfo1, MD::oscAWarp, 0.45f, false, true },
                        { MS::lfo1, MD::oscAPitch, 0.16f, false, true } },
                      { LP::wobble, LP::pluck, LP::stepBass, LP::neuroGate } });

    // 20. Roller Pluck DnB
    list.push_back (
        { "Roller Pluck DnB",
          "Neuro & DnB",
          { { "oscA_table", 16.0f },
            { "oscA_wtPos", 0.35f },
            { "oscA_unison", 4.0f },
            { "oscA_detune", 0.15f },
            { "oscA_oct", -1.0f },
            { "oscB_table", 8.0f },
            { "oscB_level", 0.65f },
            { "sub_level", 0.78f },
            { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 260.0f },
            { "flt1_res", 0.34f },
            { "env1_dec", 0.28f },
            { "env1_sus", 0.12f },
            { "env2_dec", 0.16f },
            { "env2_sus", 0.0f },
            { "fx_distDrive", 0.40f },
            { "fx_ottDepth", 0.58f } },
          { { MS::env2, MD::filter1Cutoff, 0.62f, false, true }, { MS::env2, MD::oscAWtPos, 0.40f, false, true } },
          { LP::pluck, LP::sawDown, LP::wobble, LP::neuroGate } });

    // 21. Techstep Notch
    list.push_back (
        { "Techstep Notch",
          "Neuro & DnB",
          { { "oscA_table", 2.0f },
            { "oscA_wtPos", 0.65f },
            { "oscA_unison", 8.0f },
            { "oscA_detune", 0.30f },
            { "oscA_oct", -1.0f },
            { "oscB_table", 13.0f },
            { "oscB_level", 0.65f },
            { "sub_level", 0.72f },
            { "flt1_type", static_cast<float> (FT::notch) },
            { "flt1_cutoff", 540.0f },
            { "flt1_res", 0.76f },
            { "flt2_on", 1.0f },
            { "flt2_type", static_cast<float> (FT::phaser4) },
            { "flt2_cutoff", 880.0f },
            { "flt2_res", 0.62f },
            { "fx_distDrive", 0.50f },
            { "fx_ottDepth", 0.62f },
            { "lfo1_sync", 5.0f } },
          { { MS::lfo1, MD::filter1Cutoff, 0.58f, true, true }, { MS::lfo2, MD::filter2Cutoff, 0.45f, true, true } },
          { LP::triangle, LP::sine, LP::wobble, LP::neuroGate } });

    // 22. Filthy OTT Growl
    list.push_back ({ "Filthy OTT Growl",
                      "Dubstep",
                      { { "oscA_table", 3.0f },
                        { "oscA_wtPos", 0.40f },
                        { "oscA_warpMode", static_cast<float> (WM::mirror) },
                        { "oscA_warp", 0.40f },
                        { "oscA_unison", 5.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 5.0f },
                        { "oscB_level", 0.70f },
                        { "sub_level", 0.75f },
                        { "flt1_type", static_cast<float> (FT::lp24) },
                        { "flt1_cutoff", 320.0f },
                        { "flt1_res", 0.55f },
                        { "flt1_drive", 0.65f },
                        { "fx_distMode", static_cast<float> (DM::asymFuzz) },
                        { "fx_distDrive", 0.72f },
                        { "fx_distMix", 0.75f },
                        { "fx_ottDepth", 0.85f },
                        { "fx_ottHigh", 3.0f },
                        { "lfo1_sync", 7.0f } },
                      { { MS::lfo1, MD::filter1Cutoff, 0.65f, false, true },
                        { MS::lfo1, MD::oscAWarp, 0.45f, false, true },
                        { MS::lfo1, MD::oscBWtPos, 0.55f, false, true } },
                      { LP::wobble, LP::neuroGate, LP::pluck, LP::stepBass } });

    // 23. Laser Bass Zap
    list.push_back (
        { "Laser Bass Zap",
          "Dubstep",
          { { "oscA_table", 0.0f },
            { "oscA_wtPos", 0.50f },
            { "oscA_warpMode", static_cast<float> (WM::fmSub) },
            { "oscA_warp", 0.52f },
            { "oscA_unison", 1.0f },
            { "oscA_oct", -1.0f },
            { "oscB_on", 0.0f },
            { "sub_level", 0.72f },
            { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 1600.0f },
            { "env3_dec", 0.09f },
            { "env3_sus", 0.0f },
            { "fx_distDrive", 0.45f },
            { "fx_ottDepth", 0.60f },
            { "fx_reverbOn", 1.0f },
            { "fx_reverbMix", 0.22f } },
          { { MS::env3, MD::oscAPitch, 0.85f, false, true }, { MS::env3, MD::oscAWarp, 0.42f, false, true } },
          { LP::pluck, LP::sawDown, LP::wobble, LP::sine } });

    // 24. Dark Arp Saw
    list.push_back ({ "Dark Arp Saw",
                      "Techno & Acid",
                      { { "oscA_table", 18.0f },
                        { "oscA_wtPos", 0.35f },
                        { "oscA_unison", 5.0f },
                        { "oscA_detune", 0.14f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 0.0f },
                        { "oscB_wtPos", 0.50f },
                        { "oscB_oct", 0.0f },
                        { "oscB_level", 0.45f },
                        { "sub_level", 0.60f },
                        { "flt1_type", static_cast<float> (FT::lp24) },
                        { "flt1_cutoff", 220.0f },
                        { "flt1_res", 0.35f },
                        { "env1_dec", 0.24f },
                        { "env1_sus", 0.08f },
                        { "env2_dec", 0.18f },
                        { "env2_sus", 0.0f },
                        { "fx_distDrive", 0.30f },
                        { "fx_ottDepth", 0.35f },
                        { "fx_reverbOn", 1.0f },
                        { "fx_reverbMix", 0.18f } },
                      { { MS::env2, MD::filter1Cutoff, 0.64f, false, true },
                        { MS::macro1, MD::filter1Cutoff, 0.48f, false, true } },
                      { LP::pluck, LP::sawDown, LP::sine, LP::wobble } });

    // 25. Rave Hoover
    list.push_back (
        { "Rave Hoover",
          "Techno & Acid",
          { { "oscA_table", 21.0f },
            { "oscA_wtPos", 0.55f },
            { "oscA_unison", 9.0f },
            { "oscA_detune", 0.38f },
            { "oscA_oct", -1.0f },
            { "oscB_table", 13.0f },
            { "oscB_unison", 5.0f },
            { "oscB_detune", 0.25f },
            { "oscB_level", 0.60f },
            { "sub_level", 0.65f },
            { "flt1_type", static_cast<float> (FT::lp12) },
            { "flt1_cutoff", 2200.0f },
            { "fx_chorusOn", 1.0f },
            { "fx_chorusDepth", 0.72f },
            { "fx_chorusMix", 0.48f },
            { "fx_distDrive", 0.36f },
            { "fx_ottDepth", 0.52f },
            { "voice_glide", 0.09f } },
          { { MS::lfo1, MD::oscAPitch, 0.08f, true, true }, { MS::lfo1, MD::oscAWtPos, 0.40f, false, true } },
          { LP::sine, LP::triangle, LP::wobble, LP::pluck } });

    // 26. Electro Slap
    list.push_back (
        { "Electro Slap",
          "House & Garage",
          { { "oscA_table", 22.0f },
            { "oscA_wtPos", 0.45f },
            { "oscA_warpMode", static_cast<float> (WM::quantize) },
            { "oscA_warp", 0.25f },
            { "oscA_unison", 3.0f },
            { "oscA_oct", -1.0f },
            { "oscB_table", 0.0f },
            { "oscB_wtPos", 0.75f },
            { "oscB_level", 0.45f },
            { "sub_level", 0.68f },
            { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 380.0f },
            { "flt1_res", 0.38f },
            { "env1_dec", 0.30f },
            { "env1_sus", 0.20f },
            { "env2_dec", 0.18f },
            { "fx_distDrive", 0.42f },
            { "fx_ottDepth", 0.55f } },
          { { MS::env2, MD::filter1Cutoff, 0.58f, false, true }, { MS::env2, MD::oscAWarp, 0.35f, false, true } },
          { LP::pluck, LP::stepBass, LP::wobble, LP::sawDown } });

    // 27. Sub Drop Cinematic
    list.push_back (
        { "Sub Drop Cinematic",
          "Clean Subs",
          { { "oscA_table", 8.0f },    { "oscA_wtPos", 0.45f },
            { "oscA_unison", 3.0f },   { "oscA_detune", 0.12f },
            { "oscA_oct", -1.0f },     { "oscB_table", 23.0f },
            { "oscB_level", 0.22f },   { "sub_shape", 5.0f },
            { "sub_level", 0.88f },    { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 420.0f }, { "env1_att", 0.008f },
            { "env1_dec", 2.4f },      { "env1_sus", 0.15f },
            { "env1_rel", 0.55f },     { "env3_dec", 1.8f },
            { "env3_sus", 0.0f },      { "fx_distDrive", 0.26f },
            { "fx_reverbOn", 1.0f },   { "fx_reverbMix", 0.25f } },
          { { MS::env3, MD::oscAPitch, 0.50f, false, true }, { MS::env3, MD::filter1Cutoff, 0.45f, false, true } },
          { LP::sawDown, LP::sine, LP::pluck, LP::wobble } });

    // 28. Neuro Stepper (Gated Rhythmic Bass)
    list.push_back ({ "Neuro Stepper",
                      "Neuro & DnB",
                      { { "oscA_table", 3.0f },
                        { "oscA_wtPos", 0.52f },
                        { "oscA_unison", 6.0f },
                        { "oscA_detune", 0.24f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 6.0f },
                        { "oscB_level", 0.58f },
                        { "sub_level", 0.72f },
                        { "flt1_type", static_cast<float> (FT::lp24) },
                        { "flt1_cutoff", 220.0f },
                        { "flt1_res", 0.42f },
                        { "lfo1_sync", 7.0f },
                        { "fx_distDrive", 0.52f },
                        { "fx_ottDepth", 0.65f },
                        { "fx_phaserOn", 1.0f },
                        { "fx_phaserMix", 0.30f } },
                      { { MS::lfo1, MD::filter1Cutoff, 0.64f, false, true },
                        { MS::lfo1, MD::oscAWtPos, 0.45f, false, true },
                        { MS::lfo1, MD::oscALevel, 0.28f, false, true } },
                      { LP::neuroGate, LP::stepBass, LP::wobble, LP::pluck, LP::sine, LP::sawDown } });

    using SM = dsp::SpectralMorph;
    using RS = dsp::RandomStyle;

    // 29. Hyper SuperSaw Lead (3-Osc 16-voice polyphonic Serum/Vital Anthem Lead)
    list.push_back (
        { "Hyper SuperSaw Lead",
          "Leads & Plucks",
          { { "voice_mono", 0.0f },      { "voice_max", 16.0f },
            { "oscA_table", 1.0f },      { "oscA_wtPos", 0.72f },
            { "oscA_unison", 9.0f },     { "oscA_detune", 0.34f },
            { "oscA_oct", 0.0f },        { "oscB_table", 14.0f },
            { "oscB_wtPos", 0.50f },     { "oscB_unison", 7.0f },
            { "oscB_detune", 0.26f },    { "oscB_oct", 1.0f },
            { "oscB_level", 0.58f },     { "oscC_on", 1.0f },
            { "oscC_table", 0.0f },      { "oscC_wtPos", 0.30f },
            { "oscC_unison", 5.0f },     { "oscC_detune", 0.18f },
            { "oscC_oct", -1.0f },       { "oscC_level", 0.48f },
            { "sub_on", 0.0f },          { "flt1_type", static_cast<float> (FT::dirtyLadder) },
            { "flt1_cutoff", 6800.0f },  { "flt1_res", 0.18f },
            { "flt1_keytrack", 0.5f },   { "env1_rel", 0.28f },
            { "fx_distOn", 1.0f },       { "fx_distMode", static_cast<float> (DM::tapeSat) },
            { "fx_distDrive", 0.24f },   { "fx_ottOn", 1.0f },
            { "fx_ottDepth", 0.40f },    { "fx_chorusOn", 1.0f },
            { "fx_chorusMix", 0.35f },   { "fx_dimMix", 0.35f },
            { "fx_delayOn", 1.0f },      { "fx_delayMix", 0.24f },
            { "fx_reverbOn", 1.0f },     { "fx_reverbSize", 0.62f },
            { "fx_reverbDecay", 0.58f }, { "fx_reverbMix", 0.26f } },
          { { MS::macro1, MD::filter1Cutoff, 0.50f, false, true }, { MS::lfo1, MD::oscADetune, 0.12f, true, true } },
          { LP::sine, LP::wobble, LP::pluck, LP::neuroGate, LP::triangle, LP::sawDown } });

    // 30. Spectral Formant Talk (Vital Formant Spectral Morph + Vocal Talk Filter + Aux Mod)
    list.push_back ({ "Spectral Formant Talk",
                      "Dubstep",
                      { { "oscA_table", 8.0f },
                        { "oscA_wtPos", 0.42f },
                        { "oscA_specMode", static_cast<float> (SM::formantShift) },
                        { "oscA_spec", 0.55f },
                        { "oscA_unison", 5.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 5.0f },
                        { "oscB_wtPos", 0.35f },
                        { "oscB_specMode", static_cast<float> (SM::phaseDisperse) },
                        { "oscB_spec", 0.40f },
                        { "oscB_level", 0.52f },
                        { "sub_level", 0.72f },
                        { "flt1_type", static_cast<float> (FT::vocalTalk) },
                        { "flt1_cutoff", 920.0f },
                        { "flt1_res", 0.55f },
                        { "flt1_morph", 0.25f },
                        { "fx_distDrive", 0.48f },
                        { "fx_ottDepth", 0.65f },
                        { "fx_delayOn", 1.0f },
                        { "fx_delayMix", 0.14f } },
                      { { MS::lfo1, MD::oscASpectral, 0.55f, false, true },
                        { MS::lfo1, MD::filter1Morph, 0.62f, false, true },
                        { MS::lfo2, MD::filter1Cutoff, 0.40f, true, true, MS::macro1, 0.2f, false } },
                      { LP::wobble, LP::sine, LP::pluck, LP::neuroGate, LP::sawUp, LP::stepBass } });

    // 31. Vital Shepard Riser Bass (Shepard Spectral + Flange+ Filter + Lorenz Random)
    list.push_back (
        { "Shepard Riser Bass",
          "Neuro & DnB",
          { { "oscA_table", 10.0f },
            { "oscA_wtPos", 0.48f },
            { "oscA_specMode", static_cast<float> (SM::shepard) },
            { "oscA_spec", 0.45f },
            { "oscA_unison", 7.0f },
            { "oscA_oct", -1.0f },
            { "oscC_on", 1.0f },
            { "oscC_table", 2.0f },
            { "oscC_oct", -1.0f },
            { "oscC_level", 0.45f },
            { "flt1_type", static_cast<float> (FT::flangePlus) },
            { "flt1_cutoff", 480.0f },
            { "flt1_res", 0.68f },
            { "rand1_style", static_cast<float> (RS::lorenz) },
            { "fx_distMode", static_cast<float> (DM::linearFold) },
            { "fx_distDrive", 0.45f },
            { "fx_ottDepth", 0.60f } },
          { { MS::lfo1, MD::oscASpectral, 0.50f, false, true }, { MS::random1, MD::filter1Cutoff, 0.35f, true, true } },
          { LP::sawUp, LP::sine, LP::pluck, LP::neuroGate, LP::wobble, LP::stepBass } });

    // 32. Serum Pluck Arp (Crisp polyphonic pluck + Dirty Ladder + Ping-Pong Delay + Reverb)
    list.push_back ({ "Serum Pluck Arp",
                      "Leads & Plucks",
                      { { "voice_mono", 0.0f },     { "oscA_table", 1.0f },
                        { "oscA_wtPos", 0.65f },    { "oscA_unison", 5.0f },
                        { "oscA_detune", 0.16f },   { "oscA_oct", 0.0f },
                        { "oscB_table", 13.0f },    { "oscB_oct", 1.0f },
                        { "oscB_level", 0.38f },    { "sub_on", 0.0f },
                        { "env1_dec", 0.32f },      { "env1_sus", 0.08f },
                        { "env1_rel", 0.18f },      { "env2_dec", 0.22f },
                        { "env2_sus", 0.0f },       { "flt1_type", static_cast<float> (FT::dirtyLadder) },
                        { "flt1_cutoff", 320.0f },  { "flt1_res", 0.28f },
                        { "flt1_keytrack", 0.6f },  { "fx_distOn", 0.0f },
                        { "fx_ottDepth", 0.25f },   { "fx_delayOn", 1.0f },
                        { "fx_delayMix", 0.34f },   { "fx_reverbOn", 1.0f },
                        { "fx_reverbSize", 0.58f }, { "fx_reverbMix", 0.28f } },
                      { { MS::env2, MD::filter1Cutoff, 0.72f, false, true },
                        { MS::velocity, MD::filter1Cutoff, 0.25f, false, true } },
                      { LP::pluck, LP::sine, LP::sawDown, LP::neuroGate, LP::triangle, LP::wobble } });

    // 33. Cyber Glass Pad (3-Osc Polyphonic Pad + Spectral Smear + 8-Stage Phaser + Studio Hall)
    list.push_back ({ "Cyber Glass Pad",
                      "Pads & Atmos",
                      { { "voice_mono", 0.0f },     { "oscA_table", 18.0f },
                        { "oscA_wtPos", 0.35f },    { "oscA_specMode", static_cast<float> (SM::smear) },
                        { "oscA_spec", 0.65f },     { "oscA_unison", 7.0f },
                        { "oscA_detune", 0.25f },   { "oscA_oct", 0.0f },
                        { "oscB_table", 9.0f },     { "oscB_wtPos", 0.55f },
                        { "oscB_unison", 5.0f },    { "oscB_oct", 1.0f },
                        { "oscB_level", 0.50f },    { "oscC_on", 1.0f },
                        { "oscC_table", 24.0f },    { "oscC_specMode", static_cast<float> (SM::spectralComb) },
                        { "oscC_spec", 0.45f },     { "oscC_level", 0.38f },
                        { "sub_on", 0.0f },         { "env1_att", 0.85f },
                        { "env1_dec", 1.2f },       { "env1_sus", 0.82f },
                        { "env1_rel", 1.45f },      { "flt1_type", static_cast<float> (FT::lp12) },
                        { "flt1_cutoff", 2200.0f }, { "flt1_res", 0.22f },
                        { "fx_distOn", 0.0f },      { "fx_ottOn", 0.0f },
                        { "fx_chorusOn", 1.0f },    { "fx_chorusMix", 0.38f },
                        { "fx_dimMix", 0.45f },     { "fx_phaserOn", 1.0f },
                        { "fx_phaserMix", 0.32f },  { "fx_delayOn", 1.0f },
                        { "fx_delayMix", 0.28f },   { "fx_reverbOn", 1.0f },
                        { "fx_reverbSize", 0.84f }, { "fx_reverbDecay", 0.78f },
                        { "fx_reverbMix", 0.46f } },
                      { { MS::random1, MD::oscAWtPos, 0.35f, true, true },
                        { MS::random2, MD::filter1Cutoff, 0.28f, true, true },
                        { MS::lfo1, MD::oscCWtPos, 0.40f, false, true } },
                      { LP::sine, LP::triangle, LP::wobble, LP::neuroGate, LP::sawUp, LP::pluck } });

    // 34. Triple Reese Monster (OSC A + B + C stacked + Phase Disperse + Flanger + Dual Notch)
    list.push_back (
        { "Triple Reese Monster",
          "Neuro & DnB",
          { { "oscA_table", 2.0f },
            { "oscA_unison", 7.0f },
            { "oscA_detune", 0.30f },
            { "oscA_specMode", static_cast<float> (SM::phaseDisperse) },
            { "oscA_spec", 0.35f },
            { "oscA_oct", -1.0f },
            { "oscB_table", 3.0f },
            { "oscB_unison", 5.0f },
            { "oscB_detune", 0.24f },
            { "oscB_level", 0.60f },
            { "oscC_on", 1.0f },
            { "oscC_table", 22.0f },
            { "oscC_unison", 5.0f },
            { "oscC_detune", 0.20f },
            { "oscC_oct", -1.0f },
            { "oscC_level", 0.55f },
            { "sub_level", 0.74f },
            { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 1100.0f },
            { "flt2_on", 1.0f },
            { "flt2_type", static_cast<float> (FT::dualNotch) },
            { "flt2_cutoff", 560.0f },
            { "flt2_res", 0.65f },
            { "fx_flangerOn", 1.0f },
            { "fx_flangerMix", 0.32f },
            { "fx_distDrive", 0.46f },
            { "fx_ottDepth", 0.64f } },
          { { MS::lfo1, MD::filter2Cutoff, 0.52f, true, true }, { MS::lfo2, MD::oscCSpectral, 0.40f, false, true } },
          { LP::sine, LP::wobble, LP::pluck, LP::neuroGate, LP::triangle, LP::stepBass } });

    // 35. Acid Flanger 303 (Acid 303 + Stereo Flanger + Pre-Filter Tape Dist + Delay)
    list.push_back ({ "Acid Flanger 303",
                      "Techno & Acid",
                      { { "oscA_table", 1.0f },
                        { "oscA_wtPos", 0.85f },
                        { "oscA_unison", 1.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_on", 0.0f },
                        { "sub_level", 0.45f },
                        { "flt1_type", static_cast<float> (FT::acid18) },
                        { "flt1_cutoff", 260.0f },
                        { "flt1_res", 0.82f },
                        { "flt1_drive", 0.58f },
                        { "env2_dec", 0.24f },
                        { "env2_sus", 0.05f },
                        { "fx_distOn", 1.0f },
                        { "fx_distMode", static_cast<float> (DM::tapeSat) },
                        { "fx_distPreFlt", 1.0f },
                        { "fx_distDrive", 0.62f },
                        { "fx_flangerOn", 1.0f },
                        { "fx_flangerMix", 0.42f },
                        { "fx_delayOn", 1.0f },
                        { "fx_delayMix", 0.26f } },
                      { { MS::env2, MD::filter1Cutoff, 0.78f, false, true },
                        { MS::macro1, MD::filter1Cutoff, 0.45f, false, true } },
                      { LP::sawDown, LP::pluck, LP::sine, LP::wobble, LP::neuroGate, LP::stepBass } });

    // 36. Odd-Even Hollow Wobble (Vital Odd/Even Spectral + LP-BP-HP Blend Filter)
    list.push_back ({ "Odd-Even Wobble",
                      "Dubstep",
                      { { "oscA_table", 11.0f },
                        { "oscA_wtPos", 0.55f },
                        { "oscA_specMode", static_cast<float> (SM::oddEven) },
                        { "oscA_spec", 0.50f },
                        { "oscA_unison", 5.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 12.0f },
                        { "oscB_level", 0.48f },
                        { "sub_level", 0.72f },
                        { "flt1_type", static_cast<float> (FT::lpBpHpBlend) },
                        { "flt1_cutoff", 680.0f },
                        { "flt1_res", 0.56f },
                        { "flt1_morph", 0.25f },
                        { "fx_distDrive", 0.50f },
                        { "fx_ottDepth", 0.68f } },
                      { { MS::lfo1, MD::filter1Cutoff, 0.60f, false, true },
                        { MS::lfo1, MD::oscASpectral, 0.48f, false, true },
                        { MS::lfo2, MD::filter1Morph, 0.45f, false, true } },
                      { LP::wobble, LP::sine, LP::pluck, LP::neuroGate, LP::stepBass, LP::sawDown } });

    // 37. Laser FM Lead (Cross-FM + Phase Disperse + Ping-Pong Delay + FX Filter)
    list.push_back (
        { "Laser FM Lead",
          "Leads & Plucks",
          { { "voice_mono", 1.0f },
            { "voice_glide", 0.08f },
            { "oscA_table", 5.0f },
            { "oscA_warpMode", static_cast<float> (WM::fmCross) },
            { "oscA_warp", 0.52f },
            { "oscA_specMode", static_cast<float> (SM::phaseDisperse) },
            { "oscA_spec", 0.62f },
            { "oscA_unison", 3.0f },
            { "oscA_oct", 0.0f },
            { "oscB_table", 0.0f },
            { "oscB_oct", 2.0f },
            { "oscB_level", 0.25f },
            { "sub_on", 0.0f },
            { "flt1_type", static_cast<float> (FT::lp18) },
            { "flt1_cutoff", 4800.0f },
            { "fxFlt_on", 1.0f },
            { "fxFlt_type", static_cast<float> (FT::phaser8) },
            { "fxFlt_cutoff", 1200.0f },
            { "fx_delayOn", 1.0f },
            { "fx_delayMix", 0.30f },
            { "fx_reverbOn", 1.0f },
            { "fx_reverbMix", 0.24f } },
          { { MS::env3, MD::oscAPitch, 0.42f, false, true }, { MS::lfo1, MD::fxFilterCutoff, 0.45f, true, true } },
          { LP::sine, LP::pluck, LP::wobble, LP::neuroGate, LP::sawDown, LP::stepBass } });

    // 38. Dark Ambient Drone (3-Osc Spectral Comb + Reverb Filter + FDN Hall + 2 Randoms)
    list.push_back (
        { "Dark Ambient Drone",
          "Pads & Atmos",
          { { "voice_mono", 0.0f },
            { "oscA_table", 23.0f },
            { "oscA_specMode", static_cast<float> (SM::spectralComb) },
            { "oscA_spec", 0.58f },
            { "oscA_unison", 7.0f },
            { "oscA_oct", -1.0f },
            { "oscB_table", 10.0f },
            { "oscB_unison", 5.0f },
            { "oscB_oct", 0.0f },
            { "oscB_level", 0.45f },
            { "oscC_on", 1.0f },
            { "oscC_table", 6.0f },
            { "oscC_oct", -2.0f },
            { "oscC_level", 0.55f },
            { "sub_on", 0.0f },
            { "env1_att", 1.4f },
            { "env1_rel", 2.2f },
            { "flt1_type", static_cast<float> (FT::reverbFilter) },
            { "flt1_cutoff", 540.0f },
            { "flt1_res", 0.65f },
            { "fx_distOn", 0.0f },
            { "fx_ottOn", 0.0f },
            { "fx_reverbOn", 1.0f },
            { "fx_reverbSize", 0.92f },
            { "fx_reverbDecay", 0.85f },
            { "fx_reverbMix", 0.54f } },
          { { MS::random1, MD::oscAWtPos, 0.45f, true, true }, { MS::random2, MD::filter1Cutoff, 0.35f, true, true } },
          { LP::sine, LP::triangle, LP::wobble, LP::neuroGate, LP::sawUp, LP::pluck } });

    // 39. UK Speed Garage Pluck (Donk FM + OSC C + Linear Fold + Short Stereo Delay)
    list.push_back (
        { "Speed Garage Pluck",
          "House & Garage",
          { { "oscA_table", 12.0f },   { "oscA_wtPos", 0.40f },  { "oscA_unison", 3.0f },
            { "oscA_oct", -1.0f },     { "oscB_on", 0.0f },      { "oscC_on", 1.0f },
            { "oscC_table", 13.0f },   { "oscC_oct", 0.0f },     { "oscC_level", 0.42f },
            { "sub_level", 0.65f },    { "env1_dec", 0.24f },    { "env1_sus", 0.12f },
            { "env2_dec", 0.16f },     { "env2_sus", 0.0f },     { "flt1_type", static_cast<float> (FT::lp24) },
            { "flt1_cutoff", 260.0f }, { "flt1_res", 0.36f },    { "fx_distMode", static_cast<float> (DM::linearFold) },
            { "fx_distDrive", 0.34f }, { "fx_ottDepth", 0.50f }, { "fx_delayOn", 1.0f },
            { "fx_delayMix", 0.18f } },
          { { MS::env2, MD::filter1Cutoff, 0.72f, false, true }, { MS::env2, MD::oscAWtPos, 0.35f, false, true } },
          { LP::pluck, LP::sawDown, LP::wobble, LP::neuroGate, LP::sine, LP::stepBass } });

    // 40. Harmonic Stretch Neuro (Harm Stretch Spectral + Comb+ + FX Filter + 2x OS)
    list.push_back ({ "Harmonic Stretch Neuro",
                      "Neuro & DnB",
                      { { "quality_os", 1.0f },
                        { "oscA_table", 2.0f },
                        { "oscA_wtPos", 0.52f },
                        { "oscA_specMode", static_cast<float> (SM::harmStretch) },
                        { "oscA_spec", 0.58f },
                        { "oscA_unison", 5.0f },
                        { "oscA_oct", -1.0f },
                        { "oscB_table", 23.0f },
                        { "oscB_wtPos", 0.45f },
                        { "oscB_level", 0.54f },
                        { "sub_level", 0.75f },
                        { "flt1_type", static_cast<float> (FT::combPlus) },
                        { "flt1_cutoff", 340.0f },
                        { "flt1_res", 0.66f },
                        { "fx_distMode", static_cast<float> (DM::asymFuzz) },
                        { "fx_distDrive", 0.52f },
                        { "fx_ottDepth", 0.66f },
                        { "fxFlt_on", 1.0f },
                        { "fxFlt_type", static_cast<float> (FT::dualNotch) },
                        { "fxFlt_cutoff", 780.0f },
                        { "fxFlt_res", 0.55f } },
                      { { MS::lfo1, MD::oscASpectral, 0.48f, false, true },
                        { MS::lfo1, MD::fxFilterCutoff, 0.52f, true, true },
                        { MS::env2, MD::filter1Cutoff, 0.36f, false, true } },
                      { LP::neuroGate, LP::wobble, LP::pluck, LP::sine, LP::stepBass, LP::sawDown } });

    appendGenrePresets (list);

    return list;
}
} // namespace

const std::vector<BassPreset>& factoryPresets()
{
    static const std::vector<BassPreset> presets = buildFactoryPresets();
    return presets;
}

const juce::StringArray& factoryPresetCategories()
{
    static const juce::StringArray cats { "Neuro & DnB",    "Dubstep",    "Techno & Acid",
                                          "House & Garage", "Clean Subs", "Leads & Plucks",
                                          "Pads & Atmos",   "Trap",       "Hardcore",
                                          "Hard Bass",      "Tek",        "Hardstyle",
                                          "Bunker",         "Forest",     "Rave & Breakbeat" };
    return cats;
}

void resetToInit (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine)
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    engine.getModMatrix().clearAll();
    engine.setFxOrder (dsp::FxParams {}.order);
    const std::array<dsp::LfoShapePreset, dsp::kNumLfos> defaults {
        dsp::LfoShapePreset::wobble,    dsp::LfoShapePreset::sawDown, dsp::LfoShapePreset::pluck,
        dsp::LfoShapePreset::neuroGate, dsp::LfoShapePreset::sine,    dsp::LfoShapePreset::stepBass
    };
    for (int i = 0; i < dsp::kNumLfos; ++i)
        engine.setLfoShape (i, dsp::LfoShape::makePreset (defaults[static_cast<std::size_t> (i)]));
}

void applyPreset (const BassPreset& preset, juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine)
{
    resetToInit (apvts, engine);
    for (const auto& [id, value] : preset.params)
        setParam (apvts, id, value);

    for (std::size_t i = 0; i < preset.mods.size() && static_cast<int> (i) < dsp::kMaxModSlots; ++i)
        engine.getModMatrix().setSlot (static_cast<int> (i), preset.mods[i]);

    for (int l = 0; l < dsp::kNumLfos; ++l)
        engine.setLfoShape (l, dsp::LfoShape::makePreset (preset.lfoShapes[static_cast<std::size_t> (l)]));

    for (const auto& [idx, nodes] : preset.customLfos)
    {
        if (! juce::isPositiveAndBelow (idx, dsp::kNumLfos) || nodes.size() < 2)
            continue;
        dsp::LfoShape custom;
        custom.numNodes = std::min (dsp::kMaxLfoNodes, static_cast<int> (nodes.size()));
        for (int n = 0; n < custom.numNodes; ++n)
            custom.nodes[static_cast<std::size_t> (n)] = nodes[static_cast<std::size_t> (n)];
        engine.setLfoShape (idx, custom);
    }

    if (preset.fxOrder.has_value())
        engine.setFxOrder (*preset.fxOrder);
}

void randomizeBassPatch (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& engine, juce::Random& rng)
{
    resetToInit (apvts, engine);
    const auto numTables = std::max (1, engine.getWavetableBank().getNumTables());
    setParam (apvts, "oscA_table", static_cast<float> (rng.nextInt (numTables)));
    setParam (apvts, "oscA_wtPos", rng.nextFloat());
    setParam (apvts, "oscA_warpMode", static_cast<float> (rng.nextInt (static_cast<int> (dsp::WarpMode::count))));
    setParam (apvts, "oscA_warp", rng.nextFloat() * 0.65f);
    setParam (apvts, "oscA_unison", static_cast<float> (1 + rng.nextInt (8)));
    setParam (apvts, "oscA_detune", 0.08f + rng.nextFloat() * 0.28f);
    setParam (apvts, "oscA_oct", -1.0f);

    setParam (apvts, "oscB_on", rng.nextBool() ? 1.0f : 0.0f);
    setParam (apvts, "oscB_table", static_cast<float> (rng.nextInt (numTables)));
    setParam (apvts, "oscB_wtPos", rng.nextFloat());
    setParam (apvts, "oscB_level", 0.35f + rng.nextFloat() * 0.45f);

    setParam (apvts, "sub_on", 1.0f);
    setParam (apvts, "sub_shape", static_cast<float> (rng.nextInt (static_cast<int> (dsp::SubShape::count))));
    setParam (apvts, "sub_level", 0.55f + rng.nextFloat() * 0.30f);

    setParam (apvts, "flt1_type", static_cast<float> (rng.nextInt (static_cast<int> (dsp::FilterType::count))));
    setParam (apvts, "flt1_cutoff", 180.0f + rng.nextFloat() * 1400.0f);
    setParam (apvts, "flt1_res", 0.15f + rng.nextFloat() * 0.55f);
    setParam (apvts, "flt1_drive", 0.15f + rng.nextFloat() * 0.45f);

    setParam (apvts, "fx_distMode", static_cast<float> (rng.nextInt (static_cast<int> (dsp::DistMode::count))));
    setParam (apvts, "fx_distDrive", 0.20f + rng.nextFloat() * 0.48f);
    setParam (apvts, "fx_ottDepth", 0.25f + rng.nextFloat() * 0.50f);
    setParam (apvts, "fx_chorusOn", rng.nextBool() ? 1.0f : 0.0f);
    setParam (apvts, "fx_phaserOn", rng.nextBool() ? 1.0f : 0.0f);

    const auto shape = static_cast<dsp::LfoShapePreset> (rng.nextInt (static_cast<int> (dsp::LfoShapePreset::count)));
    engine.setLfoShape (0, dsp::LfoShape::makePreset (shape));
    engine.getModMatrix().addOrUpdateConnection (dsp::ModSource::lfo1, dsp::ModDest::filter1Cutoff,
                                                 0.25f + rng.nextFloat() * 0.45f, false);
    engine.getModMatrix().addOrUpdateConnection (dsp::ModSource::lfo1, dsp::ModDest::oscAWtPos,
                                                 0.20f + rng.nextFloat() * 0.45f, false);
}
} // namespace subforge::state
