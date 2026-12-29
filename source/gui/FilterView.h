#pragma once

#include "dsp/Filter.h"
#include "dsp/ModMatrix.h"
#include "gui/ModKnob.h"
#include "gui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace subforge
{
// Dual ZDF Bass Filter module with interactive log-frequency magnitude response graph
// (Filter 1 in Electric Cyan, Filter 2 in Violet), draggable cutoff/res puck, serial/parallel
// routing, and per-oscillator filter routing pills (A / B / SUB / N).
class FilterView final : public juce::Component
{
public:
    FilterView (juce::AudioProcessorValueTreeState& apvts, dsp::ModMatrix& modMatrix);
    ~FilterView() override = default;

    void refreshTelemetry() noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    dsp::FilterParams readFilterParams (int index, bool includeMod) const noexcept;
    float freqToX (float hz, juce::Rectangle<float> area) const noexcept;
    float xToFreq (float x, juce::Rectangle<float> area) const noexcept;
    void setActiveFilter (int index);

    juce::AudioProcessorValueTreeState& state;
    dsp::ModMatrix& matrix;

    int activeFilter = 0; // 0 = Filter 1, 1 = Filter 2
    bool draggingGraph = false;
    bool hasLastGraphParams = false;
    dsp::FilterParams lastGraphParams[2] {};
    juce::Rectangle<float> graphBounds;

    // Raw pointers for 60 FPS curve rendering
    struct FltRaw
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* cutoff = nullptr;
        std::atomic<float>* res = nullptr;
        std::atomic<float>* drive = nullptr;
        std::atomic<float>* morph = nullptr;
        std::atomic<float>* mix = nullptr;
    };
    FltRaw raw[2] {};

    juce::TextButton tabF1 { "FILTER 1" };
    juce::TextButton tabF2 { "FILTER 2" };
    juce::ToggleButton onBtn1 { "ON" };
    juce::ToggleButton onBtn2 { "ON" };
    juce::ComboBox typeBox1;
    juce::ComboBox typeBox2;
    juce::ToggleButton parallelBtn { "PAR" };
    juce::ToggleButton routeABtn { "A" };
    juce::ToggleButton routeBBtn { "B" };
    juce::ToggleButton routeCBtn { "C" };
    juce::ToggleButton routeSubBtn { "SUB" };
    juce::ToggleButton routeNoiseBtn { "N" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt1, onAtt2, parallelAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> routeAAtt, routeBAtt, routeCAtt, routeSubAtt,
        routeNoiseAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt1, typeAtt2;

    std::unique_ptr<ModKnob> cutoff1, res1, drive1, morph1, mix1, key1, pan1;
    std::unique_ptr<ModKnob> cutoff2, res2, drive2, morph2, mix2, key2, pan2;
};
} // namespace subforge
