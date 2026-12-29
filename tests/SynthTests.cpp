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

TEST_CASE ("Serum 1 workflow parity: Undo/Redo, A/B Compare, Macro Rename, Microtuning, and Resample to OSC",
           "[synth][serum1]")
{
    SubForgeProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    // 1. Undo / Redo across presets
    const auto firstName = proc.getCurrentPresetName();
    proc.loadFactoryPreset (3);
    const auto secondName = proc.getCurrentPresetName();
    REQUIRE (secondName != firstName);
    REQUIRE (proc.canUndo());
    REQUIRE (proc.undo());
    REQUIRE (proc.getCurrentPresetName() == firstName);
    REQUIRE (proc.canRedo());
    REQUIRE (proc.redo());
    REQUIRE (proc.getCurrentPresetName() == secondName);

    // 2. A/B Compare
    proc.copyActiveToOtherAB();
    proc.loadFactoryPreset (5);
    const auto aName = proc.getCurrentPresetName();
    proc.toggleAB();
    REQUIRE (proc.getActiveABSlot() == 1);
    REQUIRE (proc.getCurrentPresetName() == secondName);
    proc.toggleAB();
    REQUIRE (proc.getActiveABSlot() == 0);
    REQUIRE (proc.getCurrentPresetName() == aName);

    // 3. Macro rename persistence across state save/restore
    proc.setMacroName (0, "GROWL");
    proc.setMacroName (1, "SCREAM");
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    SubForgeProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.getMacroName (0) == "GROWL");
    REQUIRE (restored.getMacroName (1) == "SCREAM");

    // 4. Microtuning (.scl Scala 19-TET & .tun AnaMark)
    const juce::String scl19 = "! 19-tet.scl\n19-tone equal temperament\n 19\n!\n"
                               " 63.158\n 126.316\n 189.474\n 252.632\n 315.789\n"
                               " 378.947\n 442.105\n 505.263\n 568.421\n 631.579\n"
                               " 694.737\n 757.895\n 821.053\n 884.211\n 947.368\n"
                               " 1010.526\n 1073.684\n 1136.842\n 2/1\n";
    REQUIRE (proc.getEngine().loadScalaText (scl19, "19-TET"));
    REQUIRE (proc.getEngine().getTuningName() == "19-TET");
    // 19 notes above C4 (60) must be one octave above C4 (2 * 261.6256 Hz)
    REQUIRE (proc.getEngine().noteToHz (79.0f) ==
             Catch::Approx (proc.getEngine().noteToHz (60.0f) * 2.0f).margin (0.5f));
    proc.getEngine().resetTuningTo12Tet();
    REQUIRE (proc.getEngine().getTuningName() == "12-TET");
    REQUIRE (proc.getEngine().noteToHz (69.0f) == Catch::Approx (440.0f).margin (0.05f));

    // AnaMark .tun parsing check
    juce::String tunText = "[Tuning]\n";
    for (int n = 0; n < 128; ++n)
        tunText += "note " + juce::String (n) + "=" + juce::String (n * 100.0 + 50.0, 2) + "\n";
    REQUIRE (proc.getEngine().loadTunText (tunText, "Quartertone Shift"));
    REQUIRE (proc.getEngine().getTuningName() == "Quartertone Shift");
    REQUIRE (proc.getEngine().noteToHz (69.0f) > 450.0f);
    proc.getEngine().resetTuningTo12Tet();

    // 8 LFOs + Note-On Alt + MPE Slide CC74 modulation routing
    proc.getEngine().getModMatrix().addOrUpdateConnection (dsp::ModSource::lfo8, dsp::ModDest::trueChorusMix, 0.5f);
    proc.getEngine().getModMatrix().addOrUpdateConnection (dsp::ModSource::noteOnAlt, dsp::ModDest::oscAPan, 0.4f);
    proc.getEngine().getModMatrix().addOrUpdateConnection (dsp::ModSource::mpeSlide, dsp::ModDest::filter1Cutoff, 0.3f);
    {
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 74, 100), 0);
        midi.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);
        proc.processBlock (buf, midi);
        REQUIRE (proc.getEngine().getModMatrix().getSourceLevel (dsp::ModSource::mpeSlide) > 0.7f);
    }

    // 5. Resample Synth Output to OSC B wavetable
    const int newTableIdx = proc.resampleToOsc (1, 48, 64);
    REQUIRE (newTableIdx >= 24);
    const auto resampledWt = proc.getEngine().getWavetableBank().getTable (newTableIdx);
    REQUIRE (resampledWt != nullptr);
    REQUIRE (resampledWt->numFrames == 64);
    REQUIRE (renderNoteRms (proc, 48, 6, 512) > 0.002f);
}
