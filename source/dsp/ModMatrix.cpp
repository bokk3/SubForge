#include "dsp/ModMatrix.h"

#include <algorithm>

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
        case ModSource::keytrack:
            return "Keytrack";
        case ModSource::chaos:
            return "Chaos";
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
        case ModDest::oscBDetune:
            return "OSC B Detune";
        case ModDest::oscBLevel:
            return "OSC B Level";
        case ModDest::oscBPitch:
            return "OSC B Pitch";
        case ModDest::oscBPan:
            return "OSC B Pan";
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
        case ModDest::filter2Cutoff:
            return "Filter 2 Cutoff";
        case ModDest::filter2Res:
            return "Filter 2 Res";
        case ModDest::filter2Drive:
            return "Filter 2 Drive";
        case ModDest::filter2Morph:
            return "Filter 2 Morph";
        case ModDest::distDrive:
            return "FX Dist Drive";
        case ModDest::ottDepth:
            return "FX OTT Depth";
        case ModDest::chorusMix:
            return "FX Chorus Mix";
        case ModDest::phaserMix:
            return "FX Phaser Mix";
        case ModDest::spaceMix:
            return "FX Space Mix";
        case ModDest::masterGain:
            return "Master Gain";
        case ModDest::count:
            break;
    }
    return "Off";
}

juce::StringArray allModSourceNames()
{
    juce::StringArray list;
    for (int i = 0; i < static_cast<int> (ModSource::count); ++i)
        list.add (modSourceName (static_cast<ModSource> (i)));
    return list;
}

juce::StringArray allModDestNames()
{
    juce::StringArray list;
    for (int i = 0; i < static_cast<int> (ModDest::count); ++i)
        list.add (modDestName (static_cast<ModDest> (i)));
    return list;
}

ModDest modDestForParamId (const juce::String& id) noexcept
{
    if (id == "oscA_wtPos")
        return ModDest::oscAWtPos;
    if (id == "oscA_warp")
        return ModDest::oscAWarp;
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
    if (id == "oscB_detune")
        return ModDest::oscBDetune;
    if (id == "oscB_level")
        return ModDest::oscBLevel;
    if (id == "oscB_semi" || id == "oscB_fine")
        return ModDest::oscBPitch;
    if (id == "oscB_pan")
        return ModDest::oscBPan;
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
    if (id == "flt2_cutoff")
        return ModDest::filter2Cutoff;
    if (id == "flt2_res")
        return ModDest::filter2Res;
    if (id == "flt2_drive")
        return ModDest::filter2Drive;
    if (id == "flt2_morph")
        return ModDest::filter2Morph;
    if (id == "fx_distDrive")
        return ModDest::distDrive;
    if (id == "fx_ottDepth")
        return ModDest::ottDepth;
    if (id == "fx_chorusMix")
        return ModDest::chorusMix;
    if (id == "fx_phaserMix")
        return ModDest::phaserMix;
    if (id == "fx_spaceMix")
        return ModDest::spaceMix;
    if (id == "master_gain")
        return ModDest::masterGain;
    return ModDest::none;
}

ModMatrix::ModMatrix()
{
    for (auto& v : destTelemetry)
        v.store (0.0f, std::memory_order_relaxed);
    for (auto& v : sourceTelemetry)
        v.store (0.0f, std::memory_order_relaxed);
}

void ModMatrix::evaluate (const ModSourceValues& sources, ModDestOffsets& outOffsets) const noexcept
{
    outOffsets.fill (0.0f);
    const auto& slots = buffers[static_cast<std::size_t> (activeBuffer.load (std::memory_order_acquire))];
    for (const auto& slot : slots)
    {
        if (! slot.enabled || slot.source == ModSource::none || slot.dest == ModDest::none)
            continue;
        auto sVal = sources[static_cast<std::size_t> (slot.source)];
        if (slot.bipolar)
            sVal = sVal * 2.0f - 1.0f;
        auto& dst = outOffsets[static_cast<std::size_t> (slot.dest)];
        dst = std::clamp (dst + sVal * slot.amount, -1.0f, 1.0f);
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
    const auto& slots = buffers[static_cast<std::size_t> (cur)];
    int freeIdx = -1;
    for (int i = 0; i < kMaxModSlots; ++i)
    {
        const auto& s = slots[static_cast<std::size_t> (i)];
        if (s.source == src && s.dest == dst)
        {
            setSlot (i, { src, dst, std::clamp (amount, -1.0f, 1.0f), bipolar, true });
            return i;
        }
        if (freeIdx < 0 && (s.source == ModSource::none || s.dest == ModDest::none))
            freeIdx = i;
    }
    if (freeIdx >= 0)
        setSlot (freeIdx, { src, dst, std::clamp (amount, -1.0f, 1.0f), bipolar, true });
    return freeIdx;
}

void ModMatrix::clearSlot (int index)
{
    setSlot (index, {});
}

void ModMatrix::clearDestination (ModDest dst)
{
    const auto cur = activeBuffer.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    auto copy = buffers[static_cast<std::size_t> (cur)];
    for (auto& s : copy)
        if (s.dest == dst)
            s = {};
    buffers[static_cast<std::size_t> (next)] = copy;
    activeBuffer.store (next, std::memory_order_release);
}

void ModMatrix::clearAll()
{
    const auto cur = activeBuffer.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    buffers[static_cast<std::size_t> (next)] = {};
    activeBuffer.store (next, std::memory_order_release);
}

juce::ValueTree ModMatrix::toValueTree() const
{
    juce::ValueTree tree ("ModMatrix");
    for (int i = 0; i < kMaxModSlots; ++i)
    {
        const auto s = getSlot (i);
        if (s.source == ModSource::none || s.dest == ModDest::none)
            continue;
        juce::ValueTree child ("Slot");
        child.setProperty ("index", i, nullptr);
        child.setProperty ("source", static_cast<int> (s.source), nullptr);
        child.setProperty ("dest", static_cast<int> (s.dest), nullptr);
        child.setProperty ("amount", s.amount, nullptr);
        child.setProperty ("bipolar", s.bipolar, nullptr);
        child.setProperty ("enabled", s.enabled, nullptr);
        tree.appendChild (child, nullptr);
    }
    return tree;
}

void ModMatrix::fromValueTree (const juce::ValueTree& tree)
{
    std::array<ModSlot, kMaxModSlots> fresh {};
    if (tree.isValid())
    {
        for (int i = 0; i < tree.getNumChildren(); ++i)
        {
            const auto child = tree.getChild (i);
            const auto idx = static_cast<int> (child.getProperty ("index", i));
            if (! juce::isPositiveAndBelow (idx, kMaxModSlots))
                continue;
            const auto src = static_cast<int> (child.getProperty ("source", 0));
            const auto dst = static_cast<int> (child.getProperty ("dest", 0));
            if (! juce::isPositiveAndBelow (src, static_cast<int> (ModSource::count)) ||
                ! juce::isPositiveAndBelow (dst, static_cast<int> (ModDest::count)))
                continue;
            ModSlot s;
            s.source = static_cast<ModSource> (src);
            s.dest = static_cast<ModDest> (dst);
            s.amount = std::clamp (static_cast<float> (child.getProperty ("amount", 0.0f)), -1.0f, 1.0f);
            s.bipolar = static_cast<bool> (child.getProperty ("bipolar", false));
            s.enabled = static_cast<bool> (child.getProperty ("enabled", true));
            fresh[static_cast<std::size_t> (idx)] = s;
        }
    }
    const auto cur = activeBuffer.load (std::memory_order_relaxed);
    const auto next = 1 - cur;
    buffers[static_cast<std::size_t> (next)] = fresh;
    activeBuffer.store (next, std::memory_order_release);
}

void ModMatrix::publishTelemetry (const ModDestOffsets& offsets, const ModSourceValues& sources) noexcept
{
    for (std::size_t i = 0; i < offsets.size(); ++i)
        destTelemetry[i].store (offsets[i], std::memory_order_relaxed);
    for (std::size_t i = 0; i < sources.size(); ++i)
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
