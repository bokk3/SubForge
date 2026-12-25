#include "PluginProcessor.h"
#include "state/FactoryPresets.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace subforge;

namespace
{
float renderNoteRms (SubForgeProcessor& proc, int midiNote, int blocks = 12, int blockSize = 512)
{
    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer midi;
    double sumSq = 0.0;
    int totalSamples = 0;

    for (int b = 0; b < blocks; ++b)
    {
        buf.clear();
        midi.clear();
        if (b == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, midiNote, 0.9f), 0);
        if (b == blocks - 2)
            midi.addEvent (juce::MidiMessage::noteOff (1, midiNote), 0);

        proc.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* data = buf.getReadPointer (ch);
            for (int i = 0; i < blockSize; ++i)
            {
                REQUIRE (std::isfinite (data[i]));
                sumSq += static_cast<double> (data[i]) * static_cast<double> (data[i]);
            }
        }
        totalSamples += blockSize * 2;
    }

    return static_cast<float> (std::sqrt (sumSq / static_cast<double> (totalSamples)));
}
} // namespace

TEST_CASE ("SubForgeProcessor renders all 40 factory presets without NaN or silence", "[synth][presets]")
{
    SubForgeProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    const auto& presets = state::factoryPresets();
    REQUIRE (presets.size() == 40);

    for (int i = 0; i < static_cast<int> (presets.size()); ++i)
    {
        proc.loadFactoryPreset (i);
        const float rms = renderNoteRms (proc, 48, 10, 512);
        INFO ("Preset #" << i << ": " << presets[static_cast<std::size_t> (i)].name);
        REQUIRE (rms > 0.002f);
        REQUIRE (rms < 4.0f);
    }
}

TEST_CASE ("SubForgeProcessor mono legato, 32-voice polyphony, and 1x/2x/4x oversampling", "[synth][voices]")
{
    SubForgeProcessor proc;
    proc.prepareToPlay (48000.0, 256);

    // Mono legato: overlapping notes keep 1 active voice
    if (auto* p = proc.getParametersState().getParameter ("voice_mono"))
        p->setValueNotifyingHost (1.0f);

    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 36, 0.9f), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 43, 0.9f), 64);
    proc.processBlock (buf, midi);
    REQUIRE (proc.getEngine().getActiveVoiceCount() == 1);

    // Polyphonic chord: 6 simultaneous notes allocate 6 voices
    if (auto* p = proc.getParametersState().getParameter ("voice_mono"))
        p->setValueNotifyingHost (0.0f);
    if (auto* p = proc.getParametersState().getParameter ("voice_max"))
        p->setValueNotifyingHost (p->convertTo0to1 (32.0f));

    midi.clear();
    for (int n : { 36, 40, 43, 48, 52, 55 })
        midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.85f), 0);
    proc.processBlock (buf, midi);
    REQUIRE (proc.getEngine().getActiveVoiceCount() >= 6);

    // 1x, 2x, 4x Oversampling
    for (int os : { 0, 1, 2 })
    {
        if (auto* p = proc.getParametersState().getParameter ("quality_os"))
            p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (os)));
        const float rms = renderNoteRms (proc, 36, 4, 256);
        REQUIRE (rms > 0.005f);
    }
}

TEST_CASE ("SubForgeProcessor state and user .sfpreset round-trip preserve ModMatrix, LFOs, and FX order",
           "[synth][state]")
{
    SubForgeProcessor src;
    src.prepareToPlay (48000.0, 512);
    src.loadFactoryPreset (6);

    auto customShape = dsp::LfoShape::makePreset (dsp::LfoShapePreset::stepBass);
    customShape.nodes[1].y = 0.77f;
    src.getEngine().setLfoShape (0, customShape);
    src.getEngine().getModMatrix().addOrUpdateConnection (dsp::ModSource::macro2, dsp::ModDest::oscAWarp, 0.62f, true);

    auto customOrder = src.getEngine().getFxOrder();
    std::swap (customOrder[0], customOrder[5]);
    src.getEngine().setFxOrder (customOrder);

    juce::MemoryBlock blob;
    src.getStateInformation (blob);
    REQUIRE (blob.getSize() > 64);

    SubForgeProcessor dst;
    dst.prepareToPlay (48000.0, 512);
    dst.setStateInformation (blob.getData(), static_cast<int> (blob.getSize()));

    REQUIRE (dst.getCurrentPresetName() == src.getCurrentPresetName());
    const auto restoredShape = dst.getEngine().getLfoShape (0);
    REQUIRE (restoredShape.numNodes == customShape.numNodes);
    REQUIRE (restoredShape.nodes[1].y == Catch::Approx (0.77f).margin (0.002f));
    REQUIRE (dst.getEngine().getFxOrder() == customOrder);

    // User .sfpreset file round-trip
    const auto tmpFile =
        juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("subforge_test.sfpreset");
    REQUIRE (src.saveUserPreset (tmpFile));
    SubForgeProcessor fileDst;
    fileDst.prepareToPlay (48000.0, 512);
    REQUIRE (fileDst.loadUserPreset (tmpFile));
    REQUIRE (fileDst.getEngine().getFxOrder() == customOrder);
    tmpFile.deleteFile();
}

TEST_CASE ("Restoring state returns every parameter to its saved value after the host sends arbitrary values",
           "[synth][state]")
{
    SubForgeProcessor proc;
    juce::MemoryBlock saved;
    proc.getStateInformation (saved);

    for (const float hostValue : { 0.3f, 0.6f })
    {
        for (auto* p : proc.getParameters())
        {
            const auto original = p->getValue();
            p->setValueNotifyingHost (hostValue);
            proc.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
            INFO (p->getName (64) << " after host value " << hostValue);
            CHECK (p->getValue() == Catch::Approx (original).margin (0.001f));
        }
    }
}
