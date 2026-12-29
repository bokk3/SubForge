#include "gui/BassLabView.h"

#include "state/FactoryPresets.h"

#include <algorithm>

namespace subforge
{
BassLabView::BassLabView (SubForgeProcessor& proc, std::function<void()> onPatchChangedCb)
    : processor (proc)
    , onPatchChanged (std::move (onPatchChangedCb))
{
    auto& apvts = processor.getParametersState();
    auto& mod = processor.getEngine().getModMatrix();

    const std::array<juce::Colour, 4> cols { theme::cyan, theme::lime, theme::violet, theme::coral };
    const std::array<juce::String, 4> titles { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    const std::array<dsp::ModSource, 4> srcs { dsp::ModSource::macro1, dsp::ModSource::macro2, dsp::ModSource::macro3,
                                               dsp::ModSource::macro4 };

    for (int i = 0; i < 4; ++i)
    {
        const auto u = static_cast<std::size_t> (i);
        macroKnobs[u] =
            std::make_unique<ModKnob> (apvts, mod, "macro_" + juce::String (i + 1), titles[u], cols[u], false,
                                       [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });
        macroKnobs[u]->setLargeMacroStyle (true);
        addAndMakeVisible (*macroKnobs[u]);

        macroBadges[u] = std::make_unique<ModSourceBadge> (srcs[u], "DRAG M" + juce::String (i + 1), cols[u]);
        addAndMakeVisible (*macroBadges[u]);
    }

    analyzer = std::make_unique<ScopeSpectrum> (processor.getEngine());
    addAndMakeVisible (*analyzer);

    randomizeBtn.onClick = [this]
    {
        processor.randomizePatch();
        syncSelection();
        if (onPatchChanged)
            onPatchChanged();
    };
    initBtn.onClick = [this]
    {
        processor.initPatch();
        syncSelection();
        if (onPatchChanged)
            onPatchChanged();
    };
    addAndMakeVisible (randomizeBtn);
    addAndMakeVisible (initBtn);

    savePresetBtn.setTooltip ("Save current patch to .sfpreset file");
    savePresetBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Save SubForge Preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.sfpreset");
        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                                      juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f == juce::File {})
                                          return;
                                      if (! f.hasFileExtension ("sfpreset"))
                                          f = f.withFileExtension ("sfpreset");
                                      if (processor.saveUserPreset (f) && onPatchChanged)
                                          onPatchChanged();
                                  });
    };
    loadPresetBtn.setTooltip ("Load a .sfpreset user preset file");
    loadPresetBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load SubForge Preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.sfpreset");
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      const auto f = fc.getResult();
                                      if (f.existsAsFile() && processor.loadUserPreset (f) && onPatchChanged)
                                          onPatchChanged();
                                  });
    };
    addAndMakeVisible (savePresetBtn);
    addAndMakeVisible (loadPresetBtn);

    searchBox.setMultiLine (false);
    searchBox.setTextToShowWhenEmpty ("Search presets...", theme::textSecondary);
    searchBox.setFont (theme::font (11.5f));
    searchBox.setColour (juce::TextEditor::backgroundColourId, theme::bg0);
    searchBox.setColour (juce::TextEditor::textColourId, theme::textPrimary);
    searchBox.setColour (juce::TextEditor::outlineColourId, theme::line);
    searchBox.onTextChange = [this] { rebuildPresetButtons(); };
    addAndMakeVisible (searchBox);

    juce::StringArray cats { "ALL" };
    cats.addArray (state::factoryPresetCategories());
    for (const auto& c : cats)
    {
        auto btn = std::make_unique<juce::TextButton> (c.toUpperCase());
        btn->onClick = [this, c] { selectCategory (c); };
        addAndMakeVisible (*btn);
        categoryButtons.push_back (std::move (btn));
    }

    presetViewport.setViewedComponent (&presetGrid, false);
    presetViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (presetViewport);

    selectCategory ("ALL");
}

void BassLabView::selectCategory (const juce::String& cat)
{
    activeCategory = cat;
    for (auto& b : categoryButtons)
        b->setToggleState (b->getButtonText().equalsIgnoreCase (activeCategory), juce::dontSendNotification);
    rebuildPresetButtons();
}

void BassLabView::rebuildPresetButtons()
{
    presetGrid.removeAllChildren();
    presetButtons.clear();
    presetButtonIndices.clear();

    const auto query = searchBox.getText().trim().toLowerCase();
    const auto& presets = state::factoryPresets();
    for (int i = 0; i < static_cast<int> (presets.size()); ++i)
    {
        const auto& p = presets[static_cast<std::size_t> (i)];
        if (activeCategory != "ALL" && p.category != activeCategory)
            continue;
        if (query.isNotEmpty() && ! p.name.toLowerCase().contains (query) &&
            ! p.category.toLowerCase().contains (query))
            continue;

        auto btn = std::make_unique<juce::TextButton> (p.name + "  [" + p.category + "]");
        btn->setToggleState (i == processor.getCurrentPresetIndex(), juce::dontSendNotification);
        btn->onClick = [this, i]
        {
            processor.loadFactoryPreset (i);
            syncSelection();
            if (onPatchChanged)
                onPatchChanged();
        };
        presetGrid.addAndMakeVisible (*btn);
        presetButtons.push_back (std::move (btn));
        presetButtonIndices.push_back (i);
    }

    resized();
}

void BassLabView::syncSelection()
{
    const int cur = processor.getCurrentPresetIndex();
    for (std::size_t i = 0; i < presetButtons.size(); ++i)
        presetButtons[i]->setToggleState (presetButtonIndices[i] == cur, juce::dontSendNotification);
}

void BassLabView::refreshTelemetry()
{
    analyzer->setSampleRate (processor.getSampleRate());
    analyzer->refresh();
    auto& mod = processor.getEngine().getModMatrix();
    const std::array<dsp::ModSource, 4> srcs { dsp::ModSource::macro1, dsp::ModSource::macro2, dsp::ModSource::macro3,
                                               dsp::ModSource::macro4 };
    for (std::size_t i = 0; i < 4; ++i)
    {
        macroKnobs[i]->refreshTelemetry();
        macroBadges[i]->setActivity (mod.getSourceLevel (srcs[i]));
    }
}

void BassLabView::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    auto topRow = area.removeFromTop (std::max (200, static_cast<int> (static_cast<float> (area.getHeight()) * 0.44f)));
    area.removeFromTop (10);

    auto left = topRow.removeFromLeft (static_cast<int> (static_cast<float> (topRow.getWidth()) * 0.50f));
    topRow.removeFromLeft (10);

    macroCard = left.toFloat();
    analyzer->setBounds (topRow);
    browserCard = area.toFloat();

    // Macro card layout
    auto mc = left.reduced (14, 12);
    auto mh = mc.removeFromTop (26);
    initBtn.setBounds (mh.removeFromRight (92));
    mh.removeFromRight (6);
    randomizeBtn.setBounds (mh.removeFromRight (126));

    mc.removeFromTop (8);
    auto badgeRow = mc.removeFromBottom (24);
    mc.removeFromBottom (4);
    const int colW = mc.getWidth() / 4;
    for (std::size_t i = 0; i < 4; ++i)
    {
        macroKnobs[i]->setBounds (mc.removeFromLeft (colW).reduced (4, 0));
        macroBadges[i]->setBounds (badgeRow.removeFromLeft (colW).reduced (12, 0));
    }

    // Preset browser card layout
    auto bc = area.reduced (14, 10);
    auto hdr = bc.removeFromTop (26);
    hdr.removeFromLeft (195); // title
    loadPresetBtn.setBounds (hdr.removeFromRight (54));
    hdr.removeFromRight (4);
    savePresetBtn.setBounds (hdr.removeFromRight (54));
    hdr.removeFromRight (6);
    searchBox.setBounds (hdr.removeFromRight (190));

    bc.removeFromTop (6);
    constexpr int pillH = 22;
    constexpr int pillGapX = 4;
    constexpr int pillGapY = 4;
    int px = bc.getX();
    int py = bc.getY();
    const int maxX = bc.getRight();
    for (auto& cb : categoryButtons)
    {
        const int w = std::min (122, std::max (40, cb->getButtonText().length() * 6 + 16));
        if (px > bc.getX() && px + w > maxX)
        {
            px = bc.getX();
            py += pillH + pillGapY;
        }
        cb->setVisible (true);
        cb->setBounds (px, py, w, pillH);
        px += w + pillGapX;
    }
    bc.removeFromTop ((py - bc.getY()) + pillH + 6);
    presetViewport.setBounds (bc);

    constexpr int cols = 4;
    constexpr int btnH = 34;
    constexpr int gap = 6;
    const int viewW = std::max (400, bc.getWidth() - 14);
    const int cellW = (viewW - gap * (cols - 1)) / cols;
    const int numRows = std::max (1, (static_cast<int> (presetButtons.size()) + cols - 1) / cols);
    presetGrid.setSize (viewW, numRows * (btnH + gap));

    for (std::size_t i = 0; i < presetButtons.size(); ++i)
    {
        const int r = static_cast<int> (i) / cols;
        const int c = static_cast<int> (i) % cols;
        presetButtons[i]->setBounds (c * (cellW + gap), r * (btnH + gap), cellW, btnH);
    }
}

void BassLabView::paint (juce::Graphics& g)
{
    theme::drawCard (g, macroCard, theme::radius, theme::cyan);
    theme::drawCard (g, browserCard, theme::radius, theme::lime);

    auto mh = macroCard.toNearestInt().reduced (14, 12).removeFromTop (26);
    g.setFont (theme::semiBoldFont (13.0f));
    g.setColour (theme::cyan);
    g.drawText ("PERFORMANCE MACROS", mh.removeFromLeft (200), juce::Justification::centredLeft);

    auto bh = browserCard.toNearestInt().reduced (14, 10).removeFromTop (26);
    g.setFont (theme::semiBoldFont (13.0f));
    g.setColour (theme::lime);
    g.drawText ("STUDIO PRESET BANK (" + juce::String (state::factoryPresets().size()) + ")", bh.removeFromLeft (195),
                juce::Justification::centredLeft);
}
} // namespace subforge
