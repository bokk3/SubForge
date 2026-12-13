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

TEST_CASE ("SubForgeProcessor renders all 28 factory bass presets without NaN or silence", "[synth][presets]")
{
    SubForgeProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    const auto& presets = state::factoryPresets();
    REQUIRE (presets.size() == 28);

    for (int i = 0; i < static_cast<int> (presets.size()); ++i)
    {
        proc.loadFactoryPreset (i);
        const float rms = renderNoteRms (proc, 36, 10, 512);
        INFO ("Preset #" << i << ": " << presets[static_cast<std::size_t> (i)].name);
        REQUIRE (rms > 0.005f);
        REQUIRE (rms < 4.0f);
    }
}

TEST_CASE ("SubForgeProcessor mono legato and polyphonic voice allocation work across block sizes", "[synth][voices]")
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

    // Polyphonic chord: 4 simultaneous notes allocate 4 voices
    if (auto* p = proc.getParametersState().getParameter ("voice_mono"))
        p->setValueNotifyingHost (0.0f);

    midi.clear();
    for (int n : { 36, 40, 43, 48 })
        midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.85f), 0);
    proc.processBlock (buf, midi);
    REQUIRE (proc.getEngine().getActiveVoiceCount() >= 4);

    // Edge block sizes (1, 17, 1024)
    for (int sz : { 1, 17, 1024 })
    {
        juce::AudioBuffer<float> edge (2, sz);
        edge.clear();
        juce::MidiBuffer empty;
        proc.processBlock (edge, empty);
        for (int i = 0; i < sz; ++i)
            REQUIRE (std::isfinite (edge.getSample (0, i)));
    }
}

TEST_CASE ("SubForgeProcessor state save and restore preserves parameters, ModMatrix, and LFO shapes", "[synth][state]")
{
    SubForgeProcessor src;
    src.prepareToPlay (48000.0, 512);
    src.loadFactoryPreset (6); // Wub Machine

    // Custom LFO shape + ModMatrix entry
    auto customShape = dsp::LfoShape::makePreset (dsp::LfoShapePreset::stepBass);
    customShape.nodes[1].y = 0.77f;
    src.getEngine().setLfoShape (0, customShape);
    src.getEngine().getModMatrix().addOrUpdateConnection (dsp::ModSource::macro2, dsp::ModDest::oscAWarp, 0.62f, true);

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

    // Verify custom mod connection came back
    dsp::ModSourceValues vals {};
    vals[static_cast<std::size_t> (dsp::ModSource::macro2)] = 1.0f;
    dsp::ModDestOffsets offs {};
    dst.getEngine().getModMatrix().evaluate (vals, offs);
    REQUIRE (offs[static_cast<std::size_t> (dsp::ModDest::oscAWarp)] == Catch::Approx (0.62f).margin (0.01f));
}
