#pragma once

#include "dsp/ModMatrix.h"
#include "gui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace subforge
{
// Draggable modulation source pill (ENV 1..3, LFO 1..4, MACRO 1..4, VEL, MOD) -> drop onto any ModKnob!
class ModSourceBadge final : public juce::Component
{
public:
    ModSourceBadge (dsp::ModSource src, juce::String text, juce::Colour col);

    void setActivity (float level01) noexcept;
    void paint (juce::Graphics& g) override;
    void mouseDrag (const juce::MouseEvent& e) override;

private:
    dsp::ModSource source;
    juce::String label;
    juce::Colour colour;
    float activity = 0.0f;
};

// Vital / Serum-grade rotary encoder with:
// - Machined dark dial cap + glowing Cyan/Lime arc
// - Real-time animated modulation arc showing ModMatrix offsets at 60 FPS
// - Drag-and-drop modulation assignment (drop any ModSourceBadge onto the knob!)
// - Right-click quick modulation / reset menu + Shift fine drag + double-click reset
class ModKnob final : public juce::Component, public juce::DragAndDropTarget
{
public:
    ModKnob (juce::AudioProcessorValueTreeState& apvts, dsp::ModMatrix& modMatrix, const juce::String& paramId,
             const juce::String& labelText, juce::Colour accentColour = theme::cyan, bool bipolar = false,
             std::function<juce::String (float)> formatter = nullptr);
    ~ModKnob() override = default;

    void setLargeMacroStyle (bool isMacro) noexcept { macroStyle = isMacro; }
    void refreshTelemetry() noexcept;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    bool isInterestedInDragSource (const SourceDetails& details) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails& details) override;

    const juce::String& getParamId() const noexcept { return paramId; }

private:
    void showContextMenu();

    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    dsp::ModMatrix& matrix;
    juce::String paramId;
    juce::String label;
    juce::Colour accent;
    dsp::ModDest modDest = dsp::ModDest::none;
    bool isBipolar = false;
    bool macroStyle = false;
    std::function<juce::String (float)> formatFn;

    float currentNorm = 0.0f;
    float currentRaw = 0.0f;
    float shownModOffset = 0.0f;
    float dragStartNorm = 0.0f;
    float dragStartY = 0.0f;
    bool dragging = false;
    bool dropHighlight = false;
};
} // namespace subforge
