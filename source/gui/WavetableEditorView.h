#pragma once

#include "dsp/SynthEngine.h"
#include "gui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>

namespace subforge
{
// Serum + Vital style wavetable creation lab:
// - Freehand waveform drawing per frame (2048 samples)
// - 64-partial harmonic (additive) amplitude editor
// - Serum-style math Formula Parser applied across all 64 frames (x = phase, z = frame position)
// - Normalize / Remove DC / Mirror / Reverse, Linear + Spectral keyframe morphing
// - One-click send to OSC A / B / C
class WavetableEditorView final : public juce::Component
{
public:
    WavetableEditorView (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& synthEngine);
    ~WavetableEditorView() override = default;

    std::function<void()> onTableListChanged;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

    // Testing / scripting hooks
    juce::String applyFormulaText (const juce::String& text, bool allFrames);
    int sendToOscillator();

private:
    void loadFromOsc();
    void selectFrame (int frame);
    void refreshHarmonics();
    void setWaveAt (juce::Point<float> p, bool isStart);
    void setHarmonicAt (juce::Point<float> p);
    juce::String targetPrefix() const;
    void reportStatus (const juce::String& message, bool isError);

    juce::AudioProcessorValueTreeState& state;
    dsp::SynthEngine& engine;

    int currentFrame = 0;
    int dragKind = 0; // 0 = none, 1 = waveform, 2 = harmonics
    int lastWaveIdx = -1;
    float lastWaveVal = 0.0f;
    int customCounter = 1;
    std::array<float, dsp::kNumHarmonics> mags {};
    std::array<float, dsp::kNumHarmonics> phases {};

    juce::ComboBox targetBox;
    juce::ComboBox frameCountBox;
    juce::ComboBox importModeBox;
    juce::TextButton loadBtn { "LOAD OSC" };
    juce::TextButton importWavBtn { "WAV" };
    juce::TextButton importPngBtn { "PNG" };
    juce::TextButton sendBtn { "SEND TO OSC" };
    juce::Slider frameSlider;
    juce::TextEditor formulaEdit;
    juce::ComboBox formulaPresetBox;
    juce::TextButton applyAllBtn { "FORMULA > ALL" };
    juce::TextButton applyFrameBtn { "FORMULA > FRAME" };
    juce::TextButton normalizeBtn { "NORM" };
    juce::TextButton normAllBtn { "NORM ALL" };
    juce::TextButton dcBtn { "RM DC" };
    juce::TextButton mirrorBtn { "MIRROR" };
    juce::TextButton reverseBtn { "REVERSE" };
    juce::TextButton xfadeBtn { "X-FADE" };
    juce::TextButton zeroPhaseBtn { "ZERO PH" };
    juce::TextButton morphLinBtn { "MORPH LIN" };
    juce::TextButton morphSpecBtn { "MORPH SPEC" };
    std::unique_ptr<juce::FileChooser> importChooser;
    juce::String statusText;
    bool statusIsError = false;

    juce::Rectangle<float> waveArea;
    juce::Rectangle<float> harmArea;
    juce::Rectangle<float> previewArea;
};
} // namespace subforge
