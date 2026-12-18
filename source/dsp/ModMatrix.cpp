#include "dsp/ModMatrix.h"

#include <algorithm>
#include <cmath>

namespace subforge::dsp
{
juce::String modSourceName (ModSource s)
{
    switch (s)
    {
        case ModSource::none:
            return "Off";
        case ModSource::env1:
            return "ENV 1";
        case ModSource::env2:
            return "ENV 2";
        case ModSource::env3:
            return "ENV 3";
        case ModSource::lfo1:
            return "LFO 1";
        case ModSource::lfo2:
            return "LFO 2";
        case ModSource::lfo3:
            return "LFO 3";
        case ModSource::lfo4:
            return "LFO 4";
        case ModSource::lfo5:
            return "LFO 5";
        case ModSource::lfo6:
            return "LFO 6";
        case ModSource::random1:
            return "RAND 1";
        case ModSource::random2:
            return "RAND 2";
        case ModSource::macro1:
            return "MACRO 1";
        case ModSource::macro2:
            return "MACRO 2";
        case ModSource::macro3:
            return "MACRO 3";
        case ModSource::macro4:
            return "MACRO 4";
        case ModSource::velocity:
            return "Velocity";
        case ModSource::modWheel:
            return "Mod Wheel";
        case ModSource::aftertouch:
            return "Aftertouch";
        case ModSource::pitchBend:
            return "Pitch Bend";
        case ModSource::keytrack:
            return "Keytrack";
        case ModSource::chaos:
            return "Note Chaos";
        case ModSource::count:
            break;
    }
    return "Off";
}

juce::String modDestName (ModDest d)
{
    switch (d)
    {
        case ModDest::none:
            return "Off";
        case ModDest::oscAWtPos:
            return "OSC A WT Pos";
        case ModDest::oscAWarp:
            return "OSC A Warp";
        case ModDest::oscASpectral:
            return "OSC A Spectral";
        case ModDest::oscADetune:
            return "OSC A Detune";
        case ModDest::oscALevel:
            return "OSC A Level";
        case ModDest::oscAPitch:
            return "OSC A Pitch";
        case ModDest::oscAPan:
            return "OSC A Pan";
        case ModDest::oscBWtPos:
            return "OSC B WT Pos";
        case ModDest::oscBWarp:
            return "OSC B Warp";
        case ModDest::oscBSpectral:
            return "OSC B Spectral";
        case ModDest::oscBDetune:
            return "OSC B Detune";
        case ModDest::oscBLevel:
            return "OSC B Level";
        case ModDest::oscBPitch:
            return "OSC B Pitch";
        case ModDest::oscBPan:
            return "OSC B Pan";
        case ModDest::oscCWtPos:
            return "OSC C WT Pos";
        case ModDest::oscCWarp:
            return "OSC C Warp";
        case ModDest::oscCSpectral:
            return "OSC C Spectral";
        case ModDest::oscCDetune:
            return "OSC C Detune";
        case ModDest::oscCLevel:
            return "OSC C Level";
        case ModDest::oscCPitch:
            return "OSC C Pitch";
        case ModDest::oscCPan:
            return "OSC C Pan";
        case ModDest::subLevel:
            return "Sub Level";
        case ModDest::subDrive:
            return "Sub Drive";
        case ModDest::noiseLevel:
            return "Noise Level";
        case ModDest::filter1Cutoff:
            return "Filter 1 Cutoff";
        case ModDest::filter1Res:
            return "Filter 1 Res";
        case ModDest::filter1Drive:
            return "Filter 1 Drive";
        case ModDest::filter1Morph:
            return "Filter 1 Morph";
        case ModDest::filter1Pan:
            return "Filter 1 Pan";
        case ModDest::filter2Cutoff:
            return "Filter 2 Cutoff";
        case ModDest::filter2Res:
            return "Filter 2 Res";
        case ModDest::filter2Drive:
            return "Filter 2 Drive";
        case ModDest::filter2Morph:
            return "Filter 2 Morph";
        case ModDest::filter2Pan:
            return "Filter 2 Pan";
        case ModDest::lfo1Rate:
            return "LFO 1 Rate";
        case ModDest::lfo2Rate:
            return "LFO 2 Rate";
        case ModDest::distDrive:
            return "FX Dist Drive";
        case ModDest::ottDepth:
            return "FX OTT Depth";
        case ModDest::chorusMix:
            return "FX Hyper Mix";
        case ModDest::flangerMix:
            return "FX Flanger Mix";
        case ModDest::phaserMix:
            return "FX Phaser Mix";
        case ModDest::delayMix:
            return "FX Delay Mix";
        case ModDest::reverbMix:
            return "FX Reverb Mix";
        case ModDest::fxFilterCutoff:
            return "FX Filter Cutoff";
        case ModDest::globalPitch:
            return "Global Pitch";
        case ModDest::masterGain:
            return "Master Gain";
        case ModDest::count:
            break;
    }
    return "Off";
}

juce::StringArray allModSourceNames()
{
    juce::StringArray arr;
    for (int i = 0; i < static_cast<int> (ModSource::count); ++i)
        arr.add (modSourceName (static_cast<ModSource> (i)));
    return arr;
}

juce::StringArray allModDestNames()
{
    juce::StringArray arr;
    for (int i = 0; i < static_cast<int> (ModDest::count); ++i)
        arr.add (modDestName (static_cast<ModDest> (i)));
    return arr;
}

ModDest modDestForParamId (const juce::String& id) noexcept
{
    if (id == "oscA_wtPos")
        return ModDest::oscAWtPos;
    if (id == "oscA_warp")
        return ModDest::oscAWarp;
    if (id == "oscA_spec")
        return ModDest::oscASpectral;
    if (id == "oscA_detune")
        return ModDest::oscADetune;
    if (id == "oscA_level")
        return ModDest::oscALevel;
    if (id == "oscA_semi" || id == "oscA_fine")
        return ModDest::oscAPitch;
    if (id == "oscA_pan")
        return ModDest::oscAPan;

    if (id == "oscB_wtPos")
        return ModDest::oscBWtPos;
    if (id == "oscB_warp")
        return ModDest::oscBWarp;
    if (id == "oscB_spec")
        return ModDest::oscBSpectral;
    if (id == "oscB_detune")
        return ModDest::oscBDetune;
    if (id == "oscB_level")
        return ModDest::oscBLevel;
    if (id == "oscB_semi" || id == "oscB_fine")
        return ModDest::oscBPitch;
    if (id == "oscB_pan")
        return ModDest::oscBPan;

    if (id == "oscC_wtPos")
        return ModDest::oscCWtPos;
    if (id == "oscC_warp")
        return ModDest::oscCWarp;
    if (id == "oscC_spec")
        return ModDest::oscCSpectral;
    if (id == "oscC_detune")
        return ModDest::oscCDetune;
    if (id == "oscC_level")
        return ModDest::oscCLevel;
    if (id == "oscC_semi" || id == "oscC_fine")
        return ModDest::oscCPitch;
    if (id == "oscC_pan")
        return ModDest::oscCPan;

    if (id == "sub_level")
        return ModDest::subLevel;
    if (id == "sub_drive")
        return ModDest::subDrive;
    if (id == "noise_level")
        return ModDest::noiseLevel;

    if (id == "flt1_cutoff")
        return ModDest::filter1Cutoff;
    if (id == "flt1_res")
        return ModDest::filter1Res;
    if (id == "flt1_drive")
        return ModDest::filter1Drive;
    if (id == "flt1_morph")
        return ModDest::filter1Morph;
    if (id == "flt1_pan")
        return ModDest::filter1Pan;

    if (id == "flt2_cutoff")
        return ModDest::filter2Cutoff;
    if (id == "flt2_res")
        return ModDest::filter2Res;
    if (id == "flt2_drive")
        return ModDest::filter2Drive;
    if (id == "flt2_morph")
        return ModDest::filter2Morph;
    if (id == "flt2_pan")
        return ModDest::filter2Pan;

    if (id == "lfo1_rate")
        return ModDest::lfo1Rate;
    if (id == "lfo2_rate")
        return ModDest::lfo2Rate;

    if (id == "fx_distDrive")
        return ModDest::distDrive;
    if (id == "fx_ottDepth")
        return ModDest::ottDepth;
    if (id == "fx_chorusMix")
        return ModDest::chorusMix;
    if (id == "fx_flangerMix")
        return ModDest::flangerMix;
    if (id == "fx_phaserMix")
        return ModDest::phaserMix;
    if (id == "fx_delayMix")
        return ModDest::delayMix;
    if (id == "fx_reverbMix")
        return ModDest::reverbMix;
    if (id == "fxFlt_cutoff")
        return ModDest::fxFilterCutoff;
    if (id == "master_gain")
        return ModDest::masterGain;

    return ModDest::none;
}

ModMatrix::ModMatrix()
{
    for (auto& a : destTelemetry)
        a.store (0.0f, std::memory_order_relaxed);
    for (auto& a : sourceTelemetry)
        a.store (0.0f, std::memory_order_relaxed);
}

void ModMatrix::evaluate (const ModSourceValues& sources, ModDestOffsets& outOffsets) const noexcept
{
    outOffsets.fill (0.0f);
    const auto& slots = buffers[static_cast<std::size_t> (activeBuffer.load (std::memory_order_acquire))];
    for (const auto& s : slots)
    {
        if (! s.enabled || s.source == ModSource::none || s.dest == ModDest::none || std::abs (s.amount) < 1.0e-5f)
            continue;

        float val = sources[static_cast<std::size_t> (s.source)];
        if (s.bipolar)
            val = val * 2.0f - 1.0f;

        // Vital / Serum remap curve
        if (std::abs (s.curve) > 0.002f)
        {
            const float sign = val < 0.0f ? -1.0f : 1.0f;
            val = sign * std::pow (std::clamp (std::abs (val), 0.0f, 1.0f), std::pow (3.0f, -s.curve));
        }

        // Serum AUX SRC multiplicative depth scaling!
        if (s.auxSource != ModSource::none)
            val *= sources[static_cast<std::size_t> (s.auxSource)];

        outOffsets[static_cast<std::size_t> (s.dest)] += val * s.amount;
    }
}

void ModMatrix::setSlot (int index, const ModSlot& slot)
{
    if (! juce::isPositiveAndBelow (index, kMaxModSlots))
        return;
    const auto cur = activeBuffer.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    buffers[static_cast<std::size_t> (next)] = buffers[static_cast<std::size_t> (cur)];
    buffers[static_cast<std::size_t> (next)][static_cast<std::size_t> (index)] = slot;
    activeBuffer.store (next, std::memory_order_release);
}

ModSlot ModMatrix::getSlot (int index) const
{
    if (! juce::isPositiveAndBelow (index, kMaxModSlots))
        return {};
    return buffers[static_cast<std::size_t> (activeBuffer.load (std::memory_order_acquire))]
                  [static_cast<std::size_t> (index)];
}

int ModMatrix::addOrUpdateConnection (ModSource src, ModDest dst, float amount, bool bipolar)
{
    if (src == ModSource::none || dst == ModDest::none)
        return -1;
    const auto cur = activeBuffer.load (std::memory_order_relaxed);
    const auto& curBuf = buffers[static_cast<std::size_t> (cur)];

    for (int i = 0; i < kMaxModSlots; ++i)
    {
        const auto& s = curBuf[static_cast<std::size_t> (i)];
        if (s.source == src && s.dest == dst)
        {
            auto updated = s;
            updated.amount = std::clamp (amount, -1.0f, 1.0f);
            updated.bipolar = bipolar;
            updated.enabled = true;
            setSlot (i, updated);
            return i;
        }
    }
    for (int i = 0; i < kMaxModSlots; ++i)
    {
        const auto& s = curBuf[static_cast<std::size_t> (i)];
        if (s.source == ModSource::none || s.dest == ModDest::none)
        {
            ModSlot created;
            created.source = src;
            created.dest = dst;
            created.amount = std::clamp (amount, -1.0f, 1.0f);
            created.bipolar = bipolar;
            created.enabled = true;
            setSlot (i, created);
            return i;
        }
    }
    return -1;
}

void ModMatrix::clearSlot (int index)
{
    setSlot (index, ModSlot {});
}

void ModMatrix::clearDestination (ModDest dst)
{
    const auto cur = activeBuffer.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    buffers[static_cast<std::size_t> (next)] = buffers[static_cast<std::size_t> (cur)];
    for (auto& s : buffers[static_cast<std::size_t> (next)])
        if (s.dest == dst)
            s = ModSlot {};
    activeBuffer.store (next, std::memory_order_release);
}

void ModMatrix::clearAll()
{
    const auto cur = activeBuffer.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    buffers[static_cast<std::size_t> (next)].fill (ModSlot {});
    activeBuffer.store (next, std::memory_order_release);
}

juce::ValueTree ModMatrix::toValueTree() const
{
    juce::ValueTree root ("ModMatrix");
    const auto& slots = buffers[static_cast<std::size_t> (activeBuffer.load (std::memory_order_acquire))];
    for (int i = 0; i < kMaxModSlots; ++i)
    {
        const auto& s = slots[static_cast<std::size_t> (i)];
        if (s.source == ModSource::none || s.dest == ModDest::none)
            continue;
        juce::ValueTree child ("Slot");
        child.setProperty ("index", i, nullptr);
        child.setProperty ("source", static_cast<int> (s.source), nullptr);
        child.setProperty ("dest", static_cast<int> (s.dest), nullptr);
        child.setProperty ("amount", static_cast<double> (s.amount), nullptr);
        child.setProperty ("bipolar", s.bipolar, nullptr);
        child.setProperty ("enabled", s.enabled, nullptr);
        child.setProperty ("aux", static_cast<int> (s.auxSource), nullptr);
        child.setProperty ("curve", static_cast<double> (s.curve), nullptr);
        child.setProperty ("stereo", s.stereo, nullptr);
        root.appendChild (child, nullptr);
    }
    return root;
}

void ModMatrix::fromValueTree (const juce::ValueTree& tree)
{
    const auto cur = activeBuffer.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    buffers[static_cast<std::size_t> (next)].fill (ModSlot {});

    if (tree.isValid() && tree.hasType ("ModMatrix"))
    {
        for (int c = 0; c < tree.getNumChildren(); ++c)
        {
            const auto child = tree.getChild (c);
            const auto idx = static_cast<int> (child.getProperty ("index", -1));
            if (! juce::isPositiveAndBelow (idx, kMaxModSlots))
                continue;
            const auto src = static_cast<int> (child.getProperty ("source", 0));
            const auto dst = static_cast<int> (child.getProperty ("dest", 0));
            const auto aux = static_cast<int> (child.getProperty ("aux", 0));
            if (! juce::isPositiveAndBelow (src, static_cast<int> (ModSource::count)) ||
                ! juce::isPositiveAndBelow (dst, static_cast<int> (ModDest::count)))
                continue;
            ModSlot s;
            s.source = static_cast<ModSource> (src);
            s.dest = static_cast<ModDest> (dst);
            s.amount =
                std::clamp (static_cast<float> (static_cast<double> (child.getProperty ("amount", 0.0))), -1.0f, 1.0f);
            s.bipolar = static_cast<bool> (child.getProperty ("bipolar", false));
            s.enabled = static_cast<bool> (child.getProperty ("enabled", true));
            if (juce::isPositiveAndBelow (aux, static_cast<int> (ModSource::count)))
                s.auxSource = static_cast<ModSource> (aux);
            s.curve =
                std::clamp (static_cast<float> (static_cast<double> (child.getProperty ("curve", 0.0))), -1.0f, 1.0f);
            s.stereo = static_cast<bool> (child.getProperty ("stereo", false));
            buffers[static_cast<std::size_t> (next)][static_cast<std::size_t> (idx)] = s;
        }
    }
    activeBuffer.store (next, std::memory_order_release);
}

void ModMatrix::publishTelemetry (const ModDestOffsets& offsets, const ModSourceValues& sources) noexcept
{
    for (std::size_t i = 0; i < destTelemetry.size(); ++i)
        destTelemetry[i].store (offsets[i], std::memory_order_relaxed);
    for (std::size_t i = 0; i < sourceTelemetry.size(); ++i)
        sourceTelemetry[i].store (sources[i], std::memory_order_relaxed);
}

float ModMatrix::getDestModulation (ModDest dst) const noexcept
{
    return destTelemetry[static_cast<std::size_t> (dst)].load (std::memory_order_relaxed);
}

float ModMatrix::getSourceLevel (ModSource src) const noexcept
{
    return sourceTelemetry[static_cast<std::size_t> (src)].load (std::memory_order_relaxed);
}
} // namespace subforge::dsp
