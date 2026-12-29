#pragma once

#include "dsp/SynthEngine.h"
#include "gui/Theme.h"

#include <juce_dsp/juce_dsp.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace subforge
{
// Live Phase-Locked Oscilloscope + 1024-pt Real-Time FFT Spectrum Analyzer + Stereo Phase Correlation meter.
// Highlights the <120 Hz SUB zone for clean bassline engineering.
class ScopeSpectrum final : public juce::Component
{
public:
    enum class DisplayMode
    {
        dual = 0,
        scopeOnly,
        spectrumOnly
    };

    explicit ScopeSpectrum (const dsp::SynthEngine& synthEngine);
    ~ScopeSpectrum() override = default;

    void setSampleRate (double sr) noexcept { currentSampleRate = sr > 8000.0 ? sr : 48000.0; }
    void setDisplayMode (DisplayMode m);
    void refresh();

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void paintScope (juce::Graphics& g, juce::Rectangle<float> area) const;
    void paintSpectrum (juce::Graphics& g, juce::Rectangle<float> area) const;

    const dsp::SynthEngine& engine;
    double currentSampleRate = 48000.0;
    DisplayMode mode = DisplayMode::dual;

    static constexpr int kFftOrder = 10; // 1024 samples == dsp::kScopeSize
    juce::dsp::FFT fft { kFftOrder };
    std::array<float, dsp::kScopeSize> scopeSamples {};
    std::array<float, dsp::kScopeSize> hannWindow {};
    std::array<float, dsp::kScopeSize * 2> fftWork {};
    std::array<float, dsp::kScopeSize / 2> smoothedDb {};
    float smoothedCorr = 1.0f;
    bool spectrumSettled = true;

    juce::TextButton dualBtn { "DUAL" };
    juce::TextButton scopeBtn { "SCOPE" };
    juce::TextButton specBtn { "SPEC" };
    juce::Rectangle<float> displayArea;
};
} // namespace subforge
