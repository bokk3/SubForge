#pragma once

#include "dsp/ModMatrix.h"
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
// Interactive 64-slot Modulation Matrix editor (Source, Destination, Aux Source scaler, Amount, Remap Curve,
// Bipolar) + live Mod Source drag dock + the two Vital-style Random / Chaos generators (Perlin, S&H, Sine, Lorenz).
class ModMatrixView final : public juce::Component
{
public:
    ModMatrixView (juce::AudioProcessorValueTreeState& apvts, dsp::ModMatrix& modMatrix);
    ~ModMatrixView() override = default;

    void syncFromMatrix();
    void refreshTelemetry() noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class SlotRow final : public juce::Component
    {
    public:
        SlotRow (dsp::ModMatrix& m, int slotIdx, std::function<void()> onChangeCb);

        void syncFromMatrix();
        void refreshActivity() noexcept;
        void paint (juce::Graphics& g) override;
        void resized() override;

    private:
        void pushToMatrix();

        dsp::ModMatrix& matrix;
        int index = 0;
        bool syncing = false;
        float liveActivity = 0.0f;
        std::function<void()> onChanged;

        juce::ToggleButton enableBtn { "" };
        juce::ComboBox srcBox;
        juce::ComboBox dstBox;
        juce::ComboBox auxBox;
        juce::Slider amountSlider;
        juce::Slider curveSlider;
        juce::ToggleButton bipolarBtn { "BI" };
        juce::TextButton clearBtn { "X" };
        juce::Rectangle<float> meterRect;
    };

    struct RandomControls
    {
        juce::ComboBox style;
        juce::ComboBox sync;
        juce::Slider rate;
        juce::ToggleButton bipolar;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt, syncAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rateAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> biAtt;
        juce::Rectangle<int> area;
    };

    dsp::ModMatrix& matrix;
    juce::Viewport viewport;
    juce::Component rowsContainer;
    std::array<std::unique_ptr<SlotRow>, dsp::kMaxModSlots> rows;

    juce::TextButton addBtn { "+ ADD MOD" };
    juce::TextButton clearAllBtn { "CLEAR ALL" };

    std::vector<std::unique_ptr<ModSourceBadge>> sourceBadges;
    std::vector<dsp::ModSource> badgeSources;
    std::array<RandomControls, dsp::kNumRandoms> randoms;

    juce::Rectangle<float> leftCard;
    juce::Rectangle<float> rightCard;
    juce::Rectangle<float> randomCard;
};
} // namespace subforge
