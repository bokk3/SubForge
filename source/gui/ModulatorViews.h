#pragma once

#include "dsp/ModMatrix.h"
#include "dsp/Modulators.h"
#include "dsp/SynthEngine.h"
#include "gui/ModKnob.h"
#include "gui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>

namespace subforge
{
// Curved DADSR Envelope visualizer + selector for ENV 1 (Amp), ENV 2 (Mod), ENV 3 (Pitch Punch).
class EnvelopeView final : public juce::Component
{
public:
    EnvelopeView (juce::AudioProcessorValueTreeState& apvts, dsp::ModMatrix& modMatrix);
    ~EnvelopeView() override = default;

    void refreshTelemetry() noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void selectEnv (int idx);

    dsp::ModMatrix& matrix;
    int selected = 0;
    juce::Rectangle<float> graphBounds;

    std::array<juce::TextButton, dsp::kNumEnvs> tabs;
    std::array<std::unique_ptr<ModSourceBadge>, dsp::kNumEnvs> badges;

    struct EnvControlSet
    {
        std::unique_ptr<ModKnob> att, hold, dec, sus, rel, curve;
        std::atomic<float>* rawAtt = nullptr;
        std::atomic<float>* rawHold = nullptr;
        std::atomic<float>* rawDec = nullptr;
        std::atomic<float>* rawSus = nullptr;
        std::atomic<float>* rawRel = nullptr;
        std::atomic<float>* rawCurve = nullptr;
    };
    std::array<EnvControlSet, dsp::kNumEnvs> sets {};
};

// Interactive Drawable Multi-Segment LFO / MSEG editor (LFO 1..4):
// - Drag nodes to sculpt Wobbles, Neuro Gates, Plucks, and Step Basses
// - Double-click empty space to insert a node; double-click an interior node to remove it
// - Glowing live playhead tracks `SynthEngine::getLfoPhase(i)` at 60 FPS!
class LfoEditorView final : public juce::Component
{
public:
    LfoEditorView (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& synthEngine);
    ~LfoEditorView() override = default;

    void refreshTelemetry() noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    void selectLfo (int idx);
    int hitTestNode (juce::Point<float> p) const noexcept;
    juce::Point<float> nodeToScreen (const dsp::LfoNode& n) const noexcept;
    void commitShape (const dsp::LfoShape& shape);

    dsp::SynthEngine& engine;
    int selected = 0;
    int draggedNode = -1;
    float livePhase = 0.0f;
    juce::Rectangle<float> graphBounds;

    std::array<juce::TextButton, dsp::kNumLfos> tabs;
    std::array<std::unique_ptr<ModSourceBadge>, dsp::kNumLfos> badges;
    juce::ComboBox shapePresetBox;
    juce::TextButton saveShapeBtn { "SV" };
    juce::TextButton loadShapeBtn { "LD" };
    std::unique_ptr<juce::FileChooser> shapeChooser;

    struct LfoControlSet
    {
        juce::ComboBox modeBox;
        juce::ComboBox syncBox;
        juce::ToggleButton bipolarBtn;
        juce::ToggleButton anchorBtn;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> syncAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bipolarAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> anchorAtt;
        std::unique_ptr<ModKnob> rate, smooth, phase, delay, rise;
    };
    std::array<LfoControlSet, dsp::kNumLfos> sets;
};
} // namespace subforge
