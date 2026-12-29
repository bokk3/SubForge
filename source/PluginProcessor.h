#pragma once

#include "dsp/SynthEngine.h"
#include "seq/ArpSequencerEngine.h"
#include "state/FactoryPresets.h"
#include "state/Parameters.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>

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
    seq::ArpSequencerEngine& getArpSequencer() noexcept { return arpSequencer; }
    const seq::ArpSequencerEngine& getArpSequencer() const noexcept { return arpSequencer; }
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    void loadFactoryPreset (int index);
    void initPatch();
    void randomizePatch();
    juce::String getCurrentPresetName() const;
    int getCurrentPresetIndex() const noexcept { return currentPreset; }

    float getCpuLoad() const noexcept { return cpuLoad.load (std::memory_order_relaxed); }

private:
    juce::ValueTree buildStateTree();
    void applyStateTree (const juce::ValueTree& root);

    juce::AudioProcessorValueTreeState apvts;
    state::ParameterCache paramCache;
    dsp::SynthEngine engine;
    seq::ArpSequencerEngine arpSequencer;
    juce::MidiBuffer seqMidiScratch;
    juce::MidiKeyboardState keyboardState;

    int currentPreset = 0;
    juce::String presetName { "Neuro Reese" };
    juce::Random random { 0x5f01b455 };
    std::atomic<float> cpuLoad { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubForgeProcessor)
};
} // namespace subforge
