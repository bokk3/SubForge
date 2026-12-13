#pragma once

#include "dsp/ModMatrix.h"
#include "gui/ModKnob.h"
#include "gui/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

namespace subforge
{
// Interactive 32-Slot Modulation Matrix editor + live Mod Sources drag dock.
class ModMatrixView final : public juce::Component
{
public:
    explicit ModMatrixView (dsp::ModMatrix& modMatrix);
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
        juce::Slider amountSlider;
        juce::ToggleButton bipolarBtn { "BI" };
        juce::TextButton clearBtn { "X" };
        juce::Rectangle<float> meterRect;
    };

    dsp::ModMatrix& matrix;
    juce::Viewport viewport;
    juce::Component rowsContainer;
    std::array<std::unique_ptr<SlotRow>, dsp::kMaxModSlots> rows;

    juce::TextButton addBtn { "+ ADD MOD" };
    juce::TextButton clearAllBtn { "CLEAR ALL" };

    std::vector<std::unique_ptr<ModSourceBadge>> sourceBadges;
    std::vector<dsp::ModSource> badgeSources;

    juce::Rectangle<float> leftCard;
    juce::Rectangle<float> rightCard;
};
} // namespace subforge
