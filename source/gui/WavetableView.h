#pragma once

#include "dsp/Oscillator.h"
#include "dsp/WavetableBank.h"
#include "gui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace subforge
{
// Vital / Serum 2-inspired 3D isometric perspective wavetable wireframe visualizer!
// Vertical drag scrubs WT Pos; horizontal drag scrubs Warp amount.
class WavetableView final : public juce::Component
{
public:
    WavetableView (juce::AudioProcessorValueTreeState& apvts, const dsp::WavetableBank& bank,
                   const juce::String& oscPrefix, juce::Colour accentColour);

    void setModulatedPos (float modOffset) noexcept;
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    juce::AudioProcessorValueTreeState& state;
    const dsp::WavetableBank& wavetableBank;
    juce::String prefix;
    juce::Colour accent;

    std::atomic<float>* tableParam = nullptr;
    std::atomic<float>* posParam = nullptr;
    std::atomic<float>* warpModeParam = nullptr;
    std::atomic<float>* warpParam = nullptr;
    std::atomic<float>* specModeParam = nullptr;
    std::atomic<float>* specParam = nullptr;

    float liveModPos = 0.0f;
    int lastTableIdx = -1;
    float lastBasePos = -1.0f;
    int lastWarpMode = -1;
    float lastWarpAmt = -1.0f;
    int lastSpecMode = -1;
    float lastSpecAmt = -1.0f;
    float dragStartPos = 0.0f;
    float dragStartWarp = 0.0f;
    juce::Point<float> dragStart;
    bool dragging = false;
};
} // namespace subforge
