#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>

using namespace subforge;

TEST_CASE ("SubForgeEditor constructs, switches all 6 tabs, resizes, and destroys cleanly", "[gui]")
{
    SubForgeProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> baseEditor (proc.createEditor());
    REQUIRE (baseEditor != nullptr);
    auto* editor = dynamic_cast<SubForgeEditor*> (baseEditor.get());
    REQUIRE (editor != nullptr);

    for (auto tab :
         { SubForgeEditor::ActiveTab::synth, SubForgeEditor::ActiveTab::arpSeq, SubForgeEditor::ActiveTab::fxRack,
           SubForgeEditor::ActiveTab::matrix, SubForgeEditor::ActiveTab::wtEdit, SubForgeEditor::ActiveTab::bassLab })
    {
        editor->setActiveTab (tab);
        editor->setSize (1320, 820);
        editor->refreshAllTelemetry();
        auto snap = editor->createComponentSnapshot (editor->getLocalBounds());
        REQUIRE (snap.isValid());
        REQUIRE (snap.getWidth() == 1320);
        REQUIRE (snap.getHeight() == 820);
    }

    editor->setSize (1120, 700);
    editor->setSize (1600, 960);
    baseEditor.reset();
}

TEST_CASE ("Render SubForge flagship UI screenshots", "[.screenshots]")
{
    const auto outPath = juce::SystemStats::getEnvironmentVariable ("SUBFORGE_SCREENSHOTS", "docs/screenshots");
    const juce::File outDir = juce::File::isAbsolutePath (outPath)
                                  ? juce::File (outPath)
                                  : juce::File::getCurrentWorkingDirectory().getChildFile (outPath);
    REQUIRE (outDir.createDirectory().wasOk());

    SubForgeProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    proc.loadFactoryPreset (33); // Triple Reese Monster (OSC A + B + C active, Dual Filter, OTT, Flanger, ModMatrix!)

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 18; ++b)
    {
        buf.clear();
        midi.clear();
        if (b == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 36, 0.95f), 0);
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> baseEditor (proc.createEditor());
    auto* editor = dynamic_cast<SubForgeEditor*> (baseEditor.get());
    REQUIRE (editor != nullptr);
    editor->setSize (1320, 820);

    auto capture = [&] (SubForgeEditor::ActiveTab tab, const juce::String& fileName)
    {
        editor->setActiveTab (tab);
        for (int i = 0; i < 6; ++i)
            editor->refreshAllTelemetry();

        const auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        REQUIRE (img.isValid());
        const auto outFile = outDir.getChildFile (fileName);
        if (outFile.existsAsFile())
            outFile.deleteFile();
        juce::PNGImageFormat png;
        juce::FileOutputStream stream (outFile);
        REQUIRE (stream.openedOk());
        REQUIRE (png.writeImageToStream (img, stream));
    };

    capture (SubForgeEditor::ActiveTab::synth, "synth.png");
    capture (SubForgeEditor::ActiveTab::fxRack, "fx-rack.png");
    capture (SubForgeEditor::ActiveTab::matrix, "matrix.png");
    capture (SubForgeEditor::ActiveTab::wtEdit, "wt-edit.png");
    capture (SubForgeEditor::ActiveTab::bassLab, "bass-lab.png");
}
