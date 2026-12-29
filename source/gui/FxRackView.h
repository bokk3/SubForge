#pragma once

#include "dsp/SynthEngine.h"
#include "gui/ModKnob.h"
#include "gui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace subforge
{
// Reorderable 9-module Serum 1 + Vital FX rack: Distortion, Multiband OTT, Hyper/Dimension, Flanger, Phaser,
// Delay, Reverb, EQ + Mono Maker + Limiter, FX Filter. Use the < > arrows on each card to change signal-chain order.
class FxRackView final : public juce::Component
{
public:
    FxRackView (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& synthEngine);
    ~FxRackView() override = default;

    void refreshTelemetry() noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    struct Slot
    {
        juce::TextButton moveLeft { "<" };
        juce::TextButton moveRight { ">" };
        juce::ToggleButton power { "ON" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt;
        std::vector<ModKnob*> knobs;
        juce::Rectangle<float> rect;
    };

    ModKnob* addKnob (Slot& slot, const juce::String& id, const juce::String& label, juce::Colour col, bool bipolar,
                      std::function<juce::String (float)> fmt);
    void addCombo (juce::ComboBox& box, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att,
                   const juce::String& id, const juce::StringArray& items);
    void addToggle (juce::ToggleButton& btn, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& att,
                    const juce::String& id);
    void moveSlot (int fromPos, int delta);
    void layoutSlot (dsp::FxSlotId id, juce::Rectangle<int> card);

    juce::AudioProcessorValueTreeState& state;
    dsp::SynthEngine& engine;
    std::array<dsp::FxSlotId, dsp::kNumFxSlots> shownOrder {};
    std::array<Slot, dsp::kNumFxSlots> slots {};
    juce::Rectangle<float> ottMeterRect;
    std::array<float, 3> ottLevels { 0.0f, 0.0f, 0.0f };

    std::vector<std::unique_ptr<ModKnob>> ownedKnobs;
    std::vector<ModKnob*> allKnobs;

    juce::ComboBox distModeBox, delayModeBox, delaySyncLBox, delaySyncRBox, fxFilterTypeBox, eqLowModeBox,
        eqHighModeBox;
    juce::ToggleButton distPreBtn { "PRE" }, compMbBtn { "MB" }, reverbHallBtn { "HALL" }, limiterBtn { "LIM" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> distModeAtt, delayModeAtt, delaySyncLAtt,
        delaySyncRAtt, fxFilterTypeAtt, eqLowModeAtt, eqHighModeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> distPreAtt, compMbAtt, reverbHallAtt,
        limiterAtt;
};
} // namespace subforge
