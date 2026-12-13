#pragma once

#include "PluginProcessor.h"
#include "gui/ModKnob.h"
#include "gui/ScopeSpectrum.h"
#include "gui/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace subforge
{
// Bass Lab Performance Dashboard:
// - 4 Large Neon Performance Macro Dials
// - Full-size Live Oscilloscope + FFT Spectrum Analyzer
// - Categorized 28-Preset Studio Bass Browser + Instant Bass Randomizer & Init
class BassLabView final : public juce::Component
{
public:
    BassLabView (SubForgeProcessor& proc, std::function<void()> onPatchChangedCb);
    ~BassLabView() override = default;

    void refreshTelemetry();
    void syncSelection();

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void selectCategory (const juce::String& cat);
    void rebuildPresetButtons();

    SubForgeProcessor& processor;
    std::function<void()> onPatchChanged;
    juce::String activeCategory { "ALL" };

    std::array<std::unique_ptr<ModKnob>, 4> macroKnobs;
    std::array<std::unique_ptr<ModSourceBadge>, 4> macroBadges;
    std::unique_ptr<ScopeSpectrum> analyzer;

    juce::TextButton randomizeBtn { "RANDOMIZE BASS" };
    juce::TextButton initBtn { "INIT PATCH" };

    std::vector<std::unique_ptr<juce::TextButton>> categoryButtons;
    std::vector<std::unique_ptr<juce::TextButton>> presetButtons;
    std::vector<int> presetButtonIndices;
    juce::Viewport presetViewport;
    juce::Component presetGrid;

    juce::Rectangle<float> macroCard;
    juce::Rectangle<float> browserCard;
};
} // namespace subforge
