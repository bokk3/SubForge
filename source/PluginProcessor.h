#pragma once

#include "dsp/SynthEngine.h"
#include "state/FactoryPresets.h"
#include "state/Parameters.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <vector>

namespace subforge
{
class SubForgeProcessor final : public juce::AudioProcessor
{
public:
    SubForgeProcessor();
    ~SubForgeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // User Preset (.sfpreset) Save & Load
    bool saveUserPreset (const juce::File& file);
    bool loadUserPreset (const juce::File& file);

    juce::AudioProcessorValueTreeState& getParametersState() noexcept { return apvts; }
    dsp::SynthEngine& getEngine() noexcept { return engine; }
    const dsp::SynthEngine& getEngine() const noexcept { return engine; }
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    void loadFactoryPreset (int index);
    void initPatch();
    void randomizePatch();
    juce::String getCurrentPresetName() const;
    int getCurrentPresetIndex() const noexcept { return currentPreset; }

    // Serum 1 workflow: Undo/Redo, A/B Compare, Custom Macro Names, Resample to OSC!
    void pushUndoSnapshot();
    bool canUndo() const noexcept { return undoIndex > 0; }
    bool canRedo() const noexcept { return undoIndex >= 0 && undoIndex + 1 < static_cast<int> (undoStack.size()); }
    bool undo();
    bool redo();

    void toggleAB();
    void copyActiveToOtherAB();
    int getActiveABSlot() const noexcept { return activeAbSlot; }

    void setMacroName (int index, const juce::String& name);
    juce::String getMacroName (int index) const;

    // Offline resample current synth output into a band-limited wavetable assigned to OSC A (0), B (1), or C (2).
    int resampleToOsc (int oscIndex, int midiNote = 48, int numFrames = dsp::kDefaultFrames);

    float getCpuLoad() const noexcept { return cpuLoad.load (std::memory_order_relaxed); }

private:
    juce::ValueTree buildStateTree();
    void applyStateTree (const juce::ValueTree& root);

    juce::AudioProcessorValueTreeState apvts;
    state::ParameterCache paramCache;
    dsp::SynthEngine engine;
    juce::MidiKeyboardState keyboardState;

    int currentPreset = 0;
    juce::String presetName { "Neuro Reese" };
    std::array<juce::String, 4> macroNames { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    std::vector<juce::ValueTree> undoStack;
    int undoIndex = -1;
    std::array<juce::ValueTree, 2> abSlots;
    int activeAbSlot = 0;
    int resampleCounter = 1;
    juce::Random random { 0x5f01b455 };
    std::atomic<float> cpuLoad { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubForgeProcessor)
};
} // namespace subforge
