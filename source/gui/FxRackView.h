#pragma once

#include "dsp/SynthEngine.h"
#include "gui/ModKnob.h"
#include "gui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

namespace subforge
{
// 6-Slot Bass FX Rack view: Distortion, 3-Band Multiband OTT (with live band meters),
// Bass-Safe Hyper Chorus, 6-Stage Phaser, Bass EQ + Sub Mono Maker + Soft Limiter, High-Passed Space.
class FxRackView final : public juce::Component
{
public:
    FxRackView (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& synthEngine);
    ~FxRackView() override = default;

    void refreshTelemetry() noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    dsp::SynthEngine& engine;
    std::array<juce::Rectangle<float>, 6> cardRects {};
    juce::Rectangle<float> ottMeterRect;
    std::array<float, 3> ottLevels { 0.0f, 0.0f, 0.0f };

    // Toggles & selectors
    juce::ToggleButton distOn { "ON" }, ottOn { "ON" }, chorusOn { "ON" }, phaserOn { "ON" }, eqOn { "ON" },
        limiterOn { "LIM" }, spaceOn { "ON" };
    juce::ComboBox distModeBox;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> distOnAtt, ottOnAtt, chorusOnAtt, phaserOnAtt,
        eqOnAtt, limiterOnAtt, spaceOnAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> distModeAtt;

    // Knobs
    std::unique_ptr<ModKnob> distDrive, distTone, distMix;
    std::unique_ptr<ModKnob> ottDepth, ottTime, ottLow, ottMid, ottHigh;
    std::unique_ptr<ModKnob> chorusRate, chorusDepth, chorusMix;
    std::unique_ptr<ModKnob> phaserRate, phaserDepth, phaserFb, phaserMix;
    std::unique_ptr<ModKnob> eqLow, eqMidFreq, eqMid, eqHigh, monoBelow;
    std::unique_ptr<ModKnob> spaceSize, spaceDecay, spaceMix;

    std::vector<ModKnob*> allKnobs;
};
} // namespace subforge
