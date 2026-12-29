#include "gui/ModulatorViews.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
namespace
{
juce::String formatSec (float s)
{
    if (s < 0.1f)
        return juce::String (juce::roundToInt (s * 1000.0f)) + " ms";
    return juce::String (s, 2) + " s";
}

juce::String formatPct (float v)
{
    return juce::String (juce::roundToInt (v * 100.0f)) + "%";
}

juce::String formatHz (float hz)
{
    return juce::String (hz, hz < 10.0f ? 2 : 1) + " Hz";
}

float evalCurve (float t, float curve) noexcept
{
    const auto x = juce::jlimit (0.0f, 1.0f, t);
    if (std::abs (curve) < 0.001f)
        return x;
    const auto power = std::pow (3.5f, -curve);
    return std::pow (x, power);
}
} // namespace

// =====================================================================================================================
EnvelopeView::EnvelopeView (juce::AudioProcessorValueTreeState& apvts, dsp::ModMatrix& modMatrix)
    : matrix (modMatrix)
{
    const std::array<juce::String, 3> names { "ENV 1", "ENV 2", "ENV 3" };
    const std::array<dsp::ModSource, 3> sources { dsp::ModSource::env1, dsp::ModSource::env2, dsp::ModSource::env3 };
    const std::array<juce::Colour, 3> cols { theme::cyan, theme::lime, theme::violet };

    for (int i = 0; i < dsp::kNumEnvs; ++i)
    {
        const auto idx = static_cast<std::size_t> (i);
        tabs[idx].setButtonText (names[idx]);
        tabs[idx].onClick = [this, i] { selectEnv (i); };
        addAndMakeVisible (tabs[idx]);

        badges[idx] = std::make_unique<ModSourceBadge> (sources[idx], "DRAG " + names[idx], cols[idx]);
        addChildComponent (*badges[idx]);

        const auto pre = "env" + juce::String (i + 1);
        auto& s = sets[idx];
        s.rawAtt = apvts.getRawParameterValue (pre + "_att");
        s.rawHold = apvts.getRawParameterValue (pre + "_hold");
        s.rawDec = apvts.getRawParameterValue (pre + "_dec");
        s.rawSus = apvts.getRawParameterValue (pre + "_sus");
        s.rawRel = apvts.getRawParameterValue (pre + "_rel");
        s.rawCurve = apvts.getRawParameterValue (pre + "_curve");

        s.att = std::make_unique<ModKnob> (apvts, modMatrix, pre + "_att", "ATK", cols[idx], false, formatSec);
        s.hold = std::make_unique<ModKnob> (apvts, modMatrix, pre + "_hold", "HOLD", cols[idx], false, formatSec);
        s.dec = std::make_unique<ModKnob> (apvts, modMatrix, pre + "_dec", "DEC", cols[idx], false, formatSec);
        s.sus = std::make_unique<ModKnob> (apvts, modMatrix, pre + "_sus", "SUS", cols[idx], false, formatPct);
        s.rel = std::make_unique<ModKnob> (apvts, modMatrix, pre + "_rel", "REL", cols[idx], false, formatSec);
        s.curve = std::make_unique<ModKnob> (apvts, modMatrix, pre + "_curve", "CRV", cols[idx], true,
                                             [] (float v) { return juce::String (v, 2); });

        for (auto* k : { s.att.get(), s.hold.get(), s.dec.get(), s.sus.get(), s.rel.get(), s.curve.get() })
            addChildComponent (*k);
    }

    selectEnv (0);
}

void EnvelopeView::selectEnv (int idx)
{
    selected = juce::jlimit (0, dsp::kNumEnvs - 1, idx);
    for (int i = 0; i < dsp::kNumEnvs; ++i)
    {
        const auto u = static_cast<std::size_t> (i);
        const bool vis = (i == selected);
        tabs[u].setToggleState (vis, juce::dontSendNotification);
        badges[u]->setVisible (vis);
        sets[u].att->setVisible (vis);
        sets[u].hold->setVisible (vis);
        sets[u].dec->setVisible (vis);
        sets[u].sus->setVisible (vis);
        sets[u].rel->setVisible (vis);
        sets[u].curve->setVisible (vis);
    }
    repaint();
}

void EnvelopeView::refreshTelemetry() noexcept
{
    const auto u = static_cast<std::size_t> (selected);
    const std::array<dsp::ModSource, 3> sources { dsp::ModSource::env1, dsp::ModSource::env2, dsp::ModSource::env3 };
    badges[u]->setActivity (matrix.getSourceLevel (sources[u]));
    repaint (graphBounds.toNearestInt().expanded (2));
}

void EnvelopeView::resized()
{
    auto b = getLocalBounds().reduced (10, 8);
    auto top = b.removeFromTop (22);
    for (int i = 0; i < dsp::kNumEnvs; ++i)
    {
        tabs[static_cast<std::size_t> (i)].setBounds (top.removeFromLeft (56));
        top.removeFromLeft (4);
    }
    auto badgeArea = top.removeFromRight (94);
    for (auto& badge : badges)
        badge->setBounds (badgeArea);

    b.removeFromTop (6);
    auto knobs = b.removeFromBottom (66);
    const int kw = knobs.getWidth() / 6;
    for (auto& s : sets)
    {
        auto r = knobs;
        s.att->setBounds (r.removeFromLeft (kw));
        s.hold->setBounds (r.removeFromLeft (kw));
        s.dec->setBounds (r.removeFromLeft (kw));
        s.sus->setBounds (r.removeFromLeft (kw));
        s.rel->setBounds (r.removeFromLeft (kw));
        s.curve->setBounds (r);
    }

    b.removeFromBottom (5);
    graphBounds = b.toFloat();
}

void EnvelopeView::paint (juce::Graphics& g)
{
    const std::array<juce::Colour, 3> cols { theme::cyan, theme::lime, theme::violet };
    const auto accent = cols[static_cast<std::size_t> (selected)];
    theme::drawCard (g, getLocalBounds().toFloat(), theme::radius, accent);
    theme::drawWell (g, graphBounds, 6.0f);

    if (graphBounds.getWidth() < 16.0f || graphBounds.getHeight() < 16.0f)
        return;

    const auto& s = sets[static_cast<std::size_t> (selected)];
    auto load = [] (const std::atomic<float>* p, float fb) noexcept
    { return p != nullptr ? p->load (std::memory_order_relaxed) : fb; };

    const float att = std::sqrt (load (s.rawAtt, 0.004f));
    const float hold = std::sqrt (load (s.rawHold, 0.0f));
    const float dec = std::sqrt (load (s.rawDec, 0.4f));
    const float sus = juce::jlimit (0.0f, 1.0f, load (s.rawSus, 0.8f));
    const float rel = std::sqrt (load (s.rawRel, 0.09f));
    const float crv = load (s.rawCurve, -0.35f);

    const float susWidth = 0.45f;
    const float total = std::max (0.2f, att + hold + dec + susWidth + rel);
    const auto inner = graphBounds.reduced (8.0f, 8.0f);

    const float x0 = inner.getX();
    const float xA = x0 + inner.getWidth() * (att / total);
    const float xH = xA + inner.getWidth() * (hold / total);
    const float xD = xH + inner.getWidth() * (dec / total);
    const float xS = xD + inner.getWidth() * (susWidth / total);
    const float xR = inner.getRight();

    const float yBot = inner.getBottom();
    const float yTop = inner.getY();
    const float ySus = yBot - sus * inner.getHeight();

    // Subtle grid
    g.setColour (theme::line.withAlpha (0.4f));
    g.drawHorizontalLine (juce::roundToInt (inner.getCentreY()), inner.getX(), inner.getRight());

    juce::Path curvePath;
    curvePath.startNewSubPath (x0, yBot);
    constexpr int segSteps = 16;
    for (int i = 1; i <= segSteps; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (segSteps);
        curvePath.lineTo (x0 + (xA - x0) * t, yBot - evalCurve (t, -crv) * inner.getHeight());
    }
    curvePath.lineTo (xH, yTop);
    for (int i = 1; i <= segSteps; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (segSteps);
        const float v = 1.0f - evalCurve (t, crv) * (1.0f - sus);
        curvePath.lineTo (xH + (xD - xH) * t, yBot - v * inner.getHeight());
    }
    curvePath.lineTo (xS, ySus);
    for (int i = 1; i <= segSteps; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (segSteps);
        const float v = sus * (1.0f - evalCurve (t, crv));
        curvePath.lineTo (xS + (xR - xS) * t, yBot - v * inner.getHeight());
    }

    juce::Path fill (curvePath);
    fill.lineTo (xR, yBot);
    fill.closeSubPath();
    g.setGradientFill (
        juce::ColourGradient (accent.withAlpha (0.30f), 0.0f, yTop, accent.withAlpha (0.02f), 0.0f, yBot, false));
    g.fillPath (fill);

    g.setColour (accent.withAlpha (0.30f));
    g.strokePath (curvePath, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent.brighter (0.25f));
    g.strokePath (curvePath, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Stage nodes
    for (const auto pt :
         { juce::Point<float> (xA, yTop), juce::Point<float> (xD, ySus), juce::Point<float> (xS, ySus) })
    {
        g.setColour (theme::bg0);
        g.fillEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f);
        g.setColour (accent);
        g.drawEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f, 1.5f);
    }

    // Live envelope level dot on right edge
    const std::array<dsp::ModSource, 3> sources { dsp::ModSource::env1, dsp::ModSource::env2, dsp::ModSource::env3 };
    const float lvl = juce::jlimit (0.0f, 1.0f, matrix.getSourceLevel (sources[static_cast<std::size_t> (selected)]));
    if (lvl > 0.01f)
    {
        const float ly = yBot - lvl * inner.getHeight();
        theme::drawGlow (g, { xR - 4.0f, ly }, 10.0f, accent, 0.55f);
        g.setColour (theme::textPrimary);
        g.fillEllipse (xR - 7.0f, ly - 3.0f, 6.0f, 6.0f);
    }
}

// =====================================================================================================================
LfoEditorView::LfoEditorView (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& synthEngine)
    : engine (synthEngine)
{
    const std::array<juce::String, dsp::kNumLfos> names { "LFO 1", "LFO 2", "LFO 3", "LFO 4",
                                                          "LFO 5", "LFO 6", "LFO 7", "LFO 8" };
    const std::array<dsp::ModSource, dsp::kNumLfos> sources { dsp::ModSource::lfo1, dsp::ModSource::lfo2,
                                                              dsp::ModSource::lfo3, dsp::ModSource::lfo4,
                                                              dsp::ModSource::lfo5, dsp::ModSource::lfo6,
                                                              dsp::ModSource::lfo7, dsp::ModSource::lfo8 };
    const std::array<juce::Colour, dsp::kNumLfos> cols {
        theme::lime,  theme::cyan,       theme::violet, theme::amber,
        theme::coral, theme::cyanBright, theme::lime,   theme::violet
    };

    shapePresetBox.addItemList (dsp::lfoShapePresetNames(), 1);
    shapePresetBox.setTextWhenNothingSelected ("Shape...");
    shapePresetBox.onChange = [this]
    {
        const int idx = shapePresetBox.getSelectedItemIndex();
        if (idx >= 0 && idx < static_cast<int> (dsp::LfoShapePreset::count))
        {
            commitShape (dsp::LfoShape::makePreset (static_cast<dsp::LfoShapePreset> (idx)));
            repaint();
        }
    };
    addAndMakeVisible (shapePresetBox);

    saveShapeBtn.setTooltip ("Save current LFO shape (.sflfo)");
    saveShapeBtn.onClick = [this]
    {
        shapeChooser = std::make_unique<juce::FileChooser> (
            "Save LFO Shape", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.sflfo");
        shapeChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                                       juce::FileBrowserComponent::warnAboutOverwriting,
                                   [this] (const juce::FileChooser& fc)
                                   {
                                       auto f = fc.getResult();
                                       if (f == juce::File {})
                                           return;
                                       if (! f.hasFileExtension ("sflfo"))
                                           f = f.withFileExtension ("sflfo");
                                       (void)engine.getLfoShape (selected).saveToFile (f);
                                   });
    };
    loadShapeBtn.setTooltip ("Load an LFO shape (.sflfo)");
    loadShapeBtn.onClick = [this]
    {
        shapeChooser = std::make_unique<juce::FileChooser> (
            "Load LFO Shape", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.sflfo");
        shapeChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                   [this] (const juce::FileChooser& fc)
                                   {
                                       const auto f = fc.getResult();
                                       dsp::LfoShape loaded;
                                       if (f.existsAsFile() && dsp::LfoShape::loadFromFile (f, loaded))
                                       {
                                           commitShape (loaded);
                                           repaint();
                                       }
                                   });
    };
    addAndMakeVisible (saveShapeBtn);
    addAndMakeVisible (loadShapeBtn);

    for (int i = 0; i < dsp::kNumLfos; ++i)
    {
        const auto u = static_cast<std::size_t> (i);
        tabs[u].setButtonText (juce::String (i + 1));
        tabs[u].onClick = [this, i] { selectLfo (i); };
        addAndMakeVisible (tabs[u]);

        badges[u] = std::make_unique<ModSourceBadge> (sources[u], "DRAG " + names[u], cols[u]);
        addChildComponent (*badges[u]);

        const auto pre = "lfo" + juce::String (i + 1);
        auto& s = sets[u];
        s.modeBox.addItemList (dsp::lfoModeNames(), 1);
        s.syncBox.addItemList (dsp::lfoSyncNames(), 1);
        s.bipolarBtn.setButtonText ("BI");
        s.anchorBtn.setButtonText ("ANC");
        s.anchorBtn.setTooltip ("Anchor BPM phase");
        addChildComponent (s.modeBox);
        addChildComponent (s.syncBox);
        addChildComponent (s.bipolarBtn);
        addChildComponent (s.anchorBtn);

        s.modeAtt =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, pre + "_mode", s.modeBox);
        s.syncAtt =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, pre + "_sync", s.syncBox);
        s.bipolarAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, pre + "_bipolar",
                                                                                               s.bipolarBtn);
        s.anchorAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, pre + "_anchor",
                                                                                              s.anchorBtn);

        s.rate =
            std::make_unique<ModKnob> (apvts, engine.getModMatrix(), pre + "_rate", "RATE", cols[u], false, formatHz);
        s.smooth = std::make_unique<ModKnob> (apvts, engine.getModMatrix(), pre + "_smooth", "SMTH", cols[u], false,
                                              formatPct);
        s.phase = std::make_unique<ModKnob> (apvts, engine.getModMatrix(), pre + "_phase", "PHASE", cols[u], false,
                                             formatPct);
        s.delay = std::make_unique<ModKnob> (apvts, engine.getModMatrix(), pre + "_delay", "DELAY", cols[u], false,
                                             [] (float v) { return juce::String (v, 2) + " s"; });
        s.rise = std::make_unique<ModKnob> (apvts, engine.getModMatrix(), pre + "_rise", "RISE", cols[u], false,
                                            [] (float v) { return juce::String (v, 2) + " s"; });

        addChildComponent (*s.rate);
        addChildComponent (*s.smooth);
        addChildComponent (*s.phase);
        addChildComponent (*s.delay);
        addChildComponent (*s.rise);
    }

    selectLfo (0);
}

void LfoEditorView::selectLfo (int idx)
{
    selected = juce::jlimit (0, dsp::kNumLfos - 1, idx);
    for (int i = 0; i < dsp::kNumLfos; ++i)
    {
        const auto u = static_cast<std::size_t> (i);
        const bool vis = (i == selected);
        tabs[u].setToggleState (vis, juce::dontSendNotification);
        badges[u]->setVisible (vis);
        sets[u].modeBox.setVisible (vis);
        sets[u].syncBox.setVisible (vis);
        sets[u].bipolarBtn.setVisible (vis);
        sets[u].anchorBtn.setVisible (vis);
        sets[u].rate->setVisible (vis);
        sets[u].smooth->setVisible (vis);
        sets[u].phase->setVisible (vis);
        sets[u].delay->setVisible (vis);
        sets[u].rise->setVisible (vis);
    }
    repaint();
}

void LfoEditorView::refreshTelemetry() noexcept
{
    const auto u = static_cast<std::size_t> (selected);
    const std::array<dsp::ModSource, dsp::kNumLfos> sources { dsp::ModSource::lfo1, dsp::ModSource::lfo2,
                                                              dsp::ModSource::lfo3, dsp::ModSource::lfo4,
                                                              dsp::ModSource::lfo5, dsp::ModSource::lfo6,
                                                              dsp::ModSource::lfo7, dsp::ModSource::lfo8 };
    badges[u]->setActivity (engine.getModMatrix().getSourceLevel (sources[u]));
    for (auto* k :
         { sets[u].rate.get(), sets[u].smooth.get(), sets[u].phase.get(), sets[u].delay.get(), sets[u].rise.get() })
        k->refreshTelemetry();
    const float nextPhase = engine.getLfoPhase (selected);
    if (std::abs (nextPhase - livePhase) > 0.002f)
    {
        livePhase = nextPhase;
        repaint (graphBounds.toNearestInt().expanded (2));
    }
}

void LfoEditorView::resized()
{
    auto b = getLocalBounds().reduced (10, 8);
    auto top = b.removeFromTop (22);
    for (int i = 0; i < dsp::kNumLfos; ++i)
    {
        tabs[static_cast<std::size_t> (i)].setBounds (top.removeFromLeft (24));
        top.removeFromLeft (2);
    }
    auto badgeArea = top.removeFromRight (84);
    for (auto& badge : badges)
        badge->setBounds (badgeArea);
    top.removeFromRight (3);
    loadShapeBtn.setBounds (top.removeFromRight (28));
    top.removeFromRight (2);
    saveShapeBtn.setBounds (top.removeFromRight (28));
    top.removeFromRight (3);
    shapePresetBox.setBounds (top.removeFromRight (std::min (92, std::max (50, top.getWidth()))));

    b.removeFromTop (6);
    auto bottom = b.removeFromBottom (66);
    auto leftControls = bottom.removeFromLeft (148);
    auto modeRow = leftControls.removeFromTop (26);
    leftControls.removeFromTop (6);
    auto syncRow = leftControls.removeFromTop (26);

    const int kw = bottom.getWidth() / 5;
    for (auto& s : sets)
    {
        auto mRow = modeRow;
        s.modeBox.setBounds (mRow.removeFromLeft (86));
        mRow.removeFromLeft (3);
        s.bipolarBtn.setBounds (mRow);

        auto sRow = syncRow;
        s.syncBox.setBounds (sRow.removeFromLeft (86));
        sRow.removeFromLeft (3);
        s.anchorBtn.setBounds (sRow);

        auto kr = bottom;
        s.rate->setBounds (kr.removeFromLeft (kw));
        s.smooth->setBounds (kr.removeFromLeft (kw));
        s.phase->setBounds (kr.removeFromLeft (kw));
        s.delay->setBounds (kr.removeFromLeft (kw));
        s.rise->setBounds (kr);
    }

    b.removeFromBottom (5);
    graphBounds = b.toFloat();
}

juce::Point<float> LfoEditorView::nodeToScreen (const dsp::LfoNode& n) const noexcept
{
    const auto inner = graphBounds.reduced (8.0f, 8.0f);
    return { inner.getX() + n.x * inner.getWidth(), inner.getBottom() - n.y * inner.getHeight() };
}

int LfoEditorView::hitTestNode (juce::Point<float> p) const noexcept
{
    const auto shape = engine.getLfoShape (selected);
    for (int i = 0; i < shape.numNodes; ++i)
    {
        const auto sp = nodeToScreen (shape.nodes[static_cast<std::size_t> (i)]);
        if (sp.getDistanceFrom (p) <= 10.0f)
            return i;
    }
    return -1;
}

void LfoEditorView::commitShape (const dsp::LfoShape& shape)
{
    engine.setLfoShape (selected, shape);
}

void LfoEditorView::paint (juce::Graphics& g)
{
    const std::array<juce::Colour, dsp::kNumLfos> cols {
        theme::lime,  theme::cyan,       theme::violet, theme::amber,
        theme::coral, theme::cyanBright, theme::lime,   theme::violet
    };
    const auto accent = cols[static_cast<std::size_t> (juce::jlimit (0, dsp::kNumLfos - 1, selected))];
    theme::drawCard (g, getLocalBounds().toFloat(), theme::radius, accent);
    theme::drawWell (g, graphBounds, 6.0f);

    if (graphBounds.getWidth() < 16.0f || graphBounds.getHeight() < 16.0f)
        return;

    const auto inner = graphBounds.reduced (8.0f, 8.0f);
    // Beat grid (8 subdivisions)
    g.setColour (theme::line.withAlpha (0.45f));
    for (int i = 1; i < 8; ++i)
    {
        const float gx = inner.getX() + inner.getWidth() * static_cast<float> (i) / 8.0f;
        g.drawVerticalLine (juce::roundToInt (gx), inner.getY(), inner.getBottom());
    }
    g.drawHorizontalLine (juce::roundToInt (inner.getCentreY()), inner.getX(), inner.getRight());

    const auto shape = engine.getLfoShape (selected);

    juce::Path path;
    constexpr int samples = 96;
    for (int i = 0; i <= samples; ++i)
    {
        const float ph = static_cast<float> (i) / static_cast<float> (samples);
        const float val = juce::jlimit (0.0f, 1.0f, shape.evaluate (ph));
        const float x = inner.getX() + ph * inner.getWidth();
        const float y = inner.getBottom() - val * inner.getHeight();
        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    juce::Path fill (path);
    fill.lineTo (inner.getRight(), inner.getBottom());
    fill.lineTo (inner.getX(), inner.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.30f), 0.0f, inner.getY(), accent.withAlpha (0.02f),
                                             0.0f, inner.getBottom(), false));
    g.fillPath (fill);

    g.setColour (accent.withAlpha (0.28f));
    g.strokePath (path, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent.brighter (0.2f));
    g.strokePath (path, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Live playhead vertical scanner + glowing ball
    const float playX = inner.getX() + juce::jlimit (0.0f, 1.0f, livePhase) * inner.getWidth();
    const float playY = inner.getBottom() - juce::jlimit (0.0f, 1.0f, shape.evaluate (livePhase)) * inner.getHeight();
    g.setColour (accent.withAlpha (0.35f));
    g.drawVerticalLine (juce::roundToInt (playX), inner.getY(), inner.getBottom());
    theme::drawGlow (g, { playX, playY }, 12.0f, accent, 0.6f);
    g.setColour (theme::textPrimary);
    g.fillEllipse (playX - 3.5f, playY - 3.5f, 7.0f, 7.0f);

    // Editable nodes (+ Serum loop point marker)
    for (int i = 0; i < shape.numNodes; ++i)
    {
        const auto pt = nodeToScreen (shape.nodes[static_cast<std::size_t> (i)]);
        const bool isDragged = (i == draggedNode);
        const bool isLoop = (i == shape.loopNode);
        if (isLoop)
        {
            g.setColour (theme::amber.withAlpha (0.55f));
            g.drawVerticalLine (juce::roundToInt (pt.x), inner.getY(), inner.getBottom());
        }
        g.setColour (theme::bg0);
        g.fillEllipse (pt.x - 4.5f, pt.y - 4.5f, 9.0f, 9.0f);
        g.setColour (isLoop ? theme::amber : (isDragged ? theme::textPrimary : accent));
        g.drawEllipse (pt.x - 4.5f, pt.y - 4.5f, 9.0f, 9.0f, (isDragged || isLoop) ? 2.0f : 1.5f);
    }

    g.setFont (theme::monoFont (9.0f));
    g.setColour (theme::textSecondary.withAlpha (0.6f));
    g.drawText ("DRAG / DBL-CLICK ADD-DEL / R-CLICK LOOP", inner.toNearestInt().removeFromTop (12),
                juce::Justification::centredRight);
}

void LfoEditorView::mouseDown (const juce::MouseEvent& e)
{
    if (! graphBounds.contains (e.position))
        return;
    const int hit = hitTestNode (e.position);
    if (e.mods.isRightButtonDown() && hit >= 0)
    {
        auto shape = engine.getLfoShape (selected);
        if (hit < shape.numNodes - 1)
        {
            shape.loopNode = (shape.loopNode == hit) ? -1 : hit;
            commitShape (shape);
            repaint();
        }
        return;
    }
    draggedNode = hit;
    repaint();
}

void LfoEditorView::mouseDrag (const juce::MouseEvent& e)
{
    if (draggedNode < 0)
        return;

    auto shape = engine.getLfoShape (selected);
    if (draggedNode >= shape.numNodes)
        return;

    const auto inner = graphBounds.reduced (8.0f, 8.0f);
    const float ny =
        juce::jlimit (0.0f, 1.0f, 1.0f - (e.position.y - inner.getY()) / std::max (1.0f, inner.getHeight()));
    float nx = juce::jlimit (0.0f, 1.0f, (e.position.x - inner.getX()) / std::max (1.0f, inner.getWidth()));

    if (draggedNode == 0)
        nx = 0.0f;
    else if (draggedNode == shape.numNodes - 1)
        nx = 1.0f;
    else
    {
        const float prevX = shape.nodes[static_cast<std::size_t> (draggedNode - 1)].x + 0.01f;
        const float nextX = shape.nodes[static_cast<std::size_t> (draggedNode + 1)].x - 0.01f;
        nx = juce::jlimit (prevX, nextX, nx);
    }

    shape.nodes[static_cast<std::size_t> (draggedNode)].x = nx;
    shape.nodes[static_cast<std::size_t> (draggedNode)].y = ny;
    commitShape (shape);
    repaint();
}

void LfoEditorView::mouseUp (const juce::MouseEvent&)
{
    if (draggedNode >= 0)
    {
        draggedNode = -1;
        repaint();
    }
}

void LfoEditorView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! graphBounds.contains (e.position))
        return;

    auto shape = engine.getLfoShape (selected);
    const int hit = hitTestNode (e.position);
    if (hit > 0 && hit < shape.numNodes - 1 && shape.numNodes > 2)
    {
        for (int i = hit; i < shape.numNodes - 1; ++i)
            shape.nodes[static_cast<std::size_t> (i)] = shape.nodes[static_cast<std::size_t> (i + 1)];
        --shape.numNodes;
        commitShape (shape);
        repaint();
        return;
    }

    if (hit < 0 && shape.numNodes < dsp::kMaxLfoNodes)
    {
        const auto inner = graphBounds.reduced (8.0f, 8.0f);
        const float nx = juce::jlimit (0.02f, 0.98f, (e.position.x - inner.getX()) / std::max (1.0f, inner.getWidth()));
        const float ny =
            juce::jlimit (0.0f, 1.0f, 1.0f - (e.position.y - inner.getY()) / std::max (1.0f, inner.getHeight()));

        int insertAt = shape.numNodes - 1;
        for (int i = 1; i < shape.numNodes; ++i)
        {
            if (nx < shape.nodes[static_cast<std::size_t> (i)].x)
            {
                insertAt = i;
                break;
            }
        }
        for (int i = shape.numNodes; i > insertAt; --i)
            shape.nodes[static_cast<std::size_t> (i)] = shape.nodes[static_cast<std::size_t> (i - 1)];
        shape.nodes[static_cast<std::size_t> (insertAt)] = { nx, ny, 0.0f };
        ++shape.numNodes;
        commitShape (shape);
        repaint();
    }
}
} // namespace subforge
