#pragma once

#include "gui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace subforge
{
// Generic pop-out parameter sheet (sliders / combos / toggles / action buttons bound to APVTS) used for the "ADV"
// oscillator settings (blend, width, unison mode/range/wt/warp, phases, semi, fine, pan) and the global Settings panel.
class ParamPanel final : public juce::Component
{
public:
    enum class Kind
    {
        slider,
        combo,
        toggle,
        action
    };

    struct Item
    {
        juce::String paramId;
        juce::String label;
        Kind kind = Kind::slider;
        std::function<void()> onAction {};
    };

    ParamPanel (juce::AudioProcessorValueTreeState& apvts, const juce::String& title, const std::vector<Item>& items);

    void paint (juce::Graphics& g) override;
    void resized() override;

    static void showAt (juce::Component& target, std::unique_ptr<ParamPanel> panel);

private:
    struct Row
    {
        juce::Label label;
        juce::Slider slider;
        juce::ComboBox combo;
        juce::ToggleButton toggle;
        juce::TextButton actionBtn;
        Kind kind = Kind::slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;
    };

    juce::String panelTitle;
    std::vector<std::unique_ptr<Row>> rows;
};
} // namespace subforge
