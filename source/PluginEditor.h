#pragma once

#include "PluginProcessor.h"
#include "gui/ArpSeqView.h"
#include "gui/BassLabView.h"
#include "gui/FilterView.h"
#include "gui/FxRackView.h"
#include "gui/LookAndFeel.h"
#include "gui/ModKnob.h"
#include "gui/ModMatrixView.h"
#include "gui/ModulatorViews.h"
#include "gui/ParamPanel.h"
#include "gui/ScopeSpectrum.h"
#include "gui/Theme.h"
#include "gui/WavetableEditorView.h"
#include "gui/WavetableView.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

namespace subforge
{
// Flagship 2027 Obsidian & Electric Cyan / Acid Lime synthesizer interface for SubForge.
class SubForgeEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    enum class ActiveTab
    {
        synth = 0,
        arpSeq,
        fxRack,
        matrix,
        wtEdit,
        bassLab
    };

    explicit SubForgeEditor (SubForgeProcessor& proc);
    ~SubForgeEditor() override;

    void setActiveTab (ActiveTab tab);
    ActiveTab getActiveTab() const noexcept { return activeTab; }
    void refreshAllTelemetry();

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class OscPanel;
    class SubNoisePanel;

    void timerCallback() override;
    void showPresetMenu();
    void updatePresetDisplay();
    void onPatchChanged();

    SubForgeProcessor& procRef;
    SubForgeLookAndFeel lookAndFeel;
    ActiveTab activeTab = ActiveTab::synth;
    bool keyboardVisible = true;

    // Header controls
    juce::TextButton prevPresetBtn { "<" };
    juce::TextButton presetBtn { "Neuro Reese" };
    juce::TextButton nextPresetBtn { ">" };
    juce::TextButton randBtn { "RAND" };

    juce::TextButton tabSynthBtn { "SYNTH" };
    juce::TextButton tabArpSeqBtn { "ARP / SEQ" };
    juce::TextButton tabFxBtn { "FX RACK" };
    juce::TextButton tabMatrixBtn { "MATRIX" };
    juce::TextButton tabWtBtn { "WT EDIT" };
    juce::TextButton settingsBtn { "SET" };
    juce::TextButton tabLabBtn { "BASS LAB" };

    juce::ToggleButton monoBtn { "MONO" };
    juce::ToggleButton legatoBtn { "LEG" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAtt, legatoAtt;
    std::unique_ptr<ModKnob> glideKnob;
    std::unique_ptr<ModKnob> masterKnob;

    // Main SYNTH tab components
    juce::Component synthPage;
    std::unique_ptr<OscPanel> oscAPanel;
    std::unique_ptr<OscPanel> oscBPanel;
    std::unique_ptr<OscPanel> oscCPanel;
    std::unique_ptr<SubNoisePanel> subNoisePanel;
    std::unique_ptr<ScopeSpectrum> miniAnalyzer;
    std::unique_ptr<FilterView> filterView;
    std::unique_ptr<EnvelopeView> envelopeView;
    std::unique_ptr<LfoEditorView> lfoView;
    std::vector<std::unique_ptr<ModSourceBadge>> quickBadges;
    std::vector<dsp::ModSource> quickBadgeSources;

    // Secondary tabs
    std::unique_ptr<ArpSeqView> arpSeqView;
    std::unique_ptr<FxRackView> fxRackView;
    std::unique_ptr<ModMatrixView> modMatrixView;
    std::unique_ptr<WavetableEditorView> wtEditorView;
    std::unique_ptr<juce::FileChooser> presetChooser;
    std::unique_ptr<BassLabView> bassLabView;

    // Collapsible playable MIDI keyboard + status bar toggle
    juce::MidiKeyboardComponent keyboard;
    juce::TextButton keysToggleBtn { "KEYS" };

    // Layout rects & live meters
    juce::Rectangle<float> headerRect;
    juce::Rectangle<float> peakMeterRect;
    juce::Rectangle<float> statusRect;
    float smoothedPeakL = 0.0f;
    float smoothedPeakR = 0.0f;
    int lastStatusVoices = -1;
    int lastStatusCpuTenths = -1;
    int lastStatusSampleRate = -1;
    int statusTickCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubForgeEditor)
};
} // namespace subforge
