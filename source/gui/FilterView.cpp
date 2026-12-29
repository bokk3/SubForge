#include "gui/FilterView.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
namespace
{
juce::String formatHz (float hz)
{
    if (hz >= 1000.0f)
        return juce::String (hz * 0.001f, 2) + " kHz";
    return juce::String (juce::roundToInt (hz)) + " Hz";
}

juce::String formatPct (float v)
{
    return juce::String (juce::roundToInt (v * 100.0f)) + "%";
}
} // namespace

FilterView::FilterView (juce::AudioProcessorValueTreeState& apvts, dsp::ModMatrix& modMatrix)
    : state (apvts)
    , matrix (modMatrix)
{
    auto bindRaw = [&apvts] (FltRaw& r, const juce::String& pre)
    {
        r.on = apvts.getRawParameterValue (pre + "_on");
        r.type = apvts.getRawParameterValue (pre + "_type");
        r.cutoff = apvts.getRawParameterValue (pre + "_cutoff");
        r.res = apvts.getRawParameterValue (pre + "_res");
        r.drive = apvts.getRawParameterValue (pre + "_drive");
        r.morph = apvts.getRawParameterValue (pre + "_morph");
        r.mix = apvts.getRawParameterValue (pre + "_mix");
    };
    bindRaw (raw[0], "flt1");
    bindRaw (raw[1], "flt2");

    tabF1.setClickingTogglesState (false);
    tabF2.setClickingTogglesState (false);
    tabF1.onClick = [this] { setActiveFilter (0); };
    tabF2.onClick = [this] { setActiveFilter (1); };
    addAndMakeVisible (tabF1);
    addAndMakeVisible (tabF2);

    typeBox1.addItemList (dsp::filterTypeNames(), 1);
    typeBox2.addItemList (dsp::filterTypeNames(), 1);
    addAndMakeVisible (typeBox1);
    addAndMakeVisible (typeBox2);
    addAndMakeVisible (onBtn1);
    addAndMakeVisible (onBtn2);

    parallelBtn.setTooltip ("Route Filter 1 & Filter 2 in Parallel instead of Serial");
    routeABtn.setTooltip ("Route OSC A into Filters");
    routeBBtn.setTooltip ("Route OSC B into Filters");
    routeSubBtn.setTooltip ("Route Sub Oscillator into Filters (when Direct Out is off)");
    routeNoiseBtn.setTooltip ("Route Noise / Sub Click into Filters");
    addAndMakeVisible (parallelBtn);
    addAndMakeVisible (routeABtn);
    addAndMakeVisible (routeBBtn);
    addAndMakeVisible (routeCBtn);
    addAndMakeVisible (routeSubBtn);
    addAndMakeVisible (routeNoiseBtn);

    onAtt1 = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "flt1_on", onBtn1);
    onAtt2 = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "flt2_on", onBtn2);
    typeAtt1 = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "flt1_type", typeBox1);
    typeAtt2 = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "flt2_type", typeBox2);
    parallelAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "flt_parallel", parallelBtn);
    routeAAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "flt_oscA", routeABtn);
    routeBAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "flt_oscB", routeBBtn);
    routeCAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "flt_oscC", routeCBtn);
    routeSubAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "flt_sub", routeSubBtn);
    routeNoiseAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "flt_noise", routeNoiseBtn);

    cutoff1 = std::make_unique<ModKnob> (apvts, modMatrix, "flt1_cutoff", "CUTOFF", theme::cyan, false, formatHz);
    res1 = std::make_unique<ModKnob> (apvts, modMatrix, "flt1_res", "RES", theme::cyan, false, formatPct);
    drive1 = std::make_unique<ModKnob> (apvts, modMatrix, "flt1_drive", "DRIVE", theme::coral, false, formatPct);
    morph1 = std::make_unique<ModKnob> (apvts, modMatrix, "flt1_morph", "MORPH", theme::lime, false, formatPct);
    mix1 = std::make_unique<ModKnob> (apvts, modMatrix, "flt1_mix", "MIX", theme::cyan, false, formatPct);
    key1 = std::make_unique<ModKnob> (apvts, modMatrix, "flt1_keytrack", "KEY", theme::lime, true, formatPct);
    pan1 = std::make_unique<ModKnob> (apvts, modMatrix, "flt1_pan", "PAN", theme::cyan, true, formatPct);

    cutoff2 = std::make_unique<ModKnob> (apvts, modMatrix, "flt2_cutoff", "CUTOFF", theme::violet, false, formatHz);
    res2 = std::make_unique<ModKnob> (apvts, modMatrix, "flt2_res", "RES", theme::violet, false, formatPct);
    drive2 = std::make_unique<ModKnob> (apvts, modMatrix, "flt2_drive", "DRIVE", theme::coral, false, formatPct);
    morph2 = std::make_unique<ModKnob> (apvts, modMatrix, "flt2_morph", "MORPH", theme::lime, false, formatPct);
    mix2 = std::make_unique<ModKnob> (apvts, modMatrix, "flt2_mix", "MIX", theme::violet, false, formatPct);
    key2 = std::make_unique<ModKnob> (apvts, modMatrix, "flt2_keytrack", "KEY", theme::lime, true, formatPct);
    pan2 = std::make_unique<ModKnob> (apvts, modMatrix, "flt2_pan", "PAN", theme::violet, true, formatPct);

    for (auto* k : { cutoff1.get(), res1.get(), drive1.get(), morph1.get(), mix1.get(), key1.get(), pan1.get(),
                     cutoff2.get(), res2.get(), drive2.get(), morph2.get(), mix2.get(), key2.get(), pan2.get() })
        addChildComponent (*k);

    setActiveFilter (0);
}

void FilterView::setActiveFilter (int index)
{
    activeFilter = juce::jlimit (0, 1, index);
    tabF1.setToggleState (activeFilter == 0, juce::dontSendNotification);
    tabF2.setToggleState (activeFilter == 1, juce::dontSendNotification);

    const bool f1 = (activeFilter == 0);
    onBtn1.setVisible (f1);
    typeBox1.setVisible (f1);
    cutoff1->setVisible (f1);
    res1->setVisible (f1);
    drive1->setVisible (f1);
    morph1->setVisible (f1);
    mix1->setVisible (f1);
    key1->setVisible (f1);
    pan1->setVisible (f1);

    onBtn2.setVisible (! f1);
    typeBox2.setVisible (! f1);
    cutoff2->setVisible (! f1);
    res2->setVisible (! f1);
    drive2->setVisible (! f1);
    morph2->setVisible (! f1);
    mix2->setVisible (! f1);
    key2->setVisible (! f1);
    pan2->setVisible (! f1);

    repaint();
}

dsp::FilterParams FilterView::readFilterParams (int index, bool includeMod) const noexcept
{
    const auto& r = raw[juce::jlimit (0, 1, index)];
    auto load = [] (const std::atomic<float>* p, float fb) noexcept
    { return p != nullptr ? p->load (std::memory_order_relaxed) : fb; };

    dsp::FilterParams p;
    p.enabled = load (r.on, index == 0 ? 1.0f : 0.0f) >= 0.5f;
    p.type = static_cast<dsp::FilterType> (
        juce::jlimit (0, static_cast<int> (dsp::FilterType::count) - 1, juce::roundToInt (load (r.type, 1.0f))));
    p.cutoffHz = load (r.cutoff, 1400.0f);
    p.resonance = load (r.res, 0.25f);
    p.drive = load (r.drive, 0.15f);
    p.morph = load (r.morph, 0.5f);
    p.mix = load (r.mix, 1.0f);

    if (includeMod)
    {
        const auto cDst = index == 0 ? dsp::ModDest::filter1Cutoff : dsp::ModDest::filter2Cutoff;
        const auto rDst = index == 0 ? dsp::ModDest::filter1Res : dsp::ModDest::filter2Res;
        const auto mDst = index == 0 ? dsp::ModDest::filter1Morph : dsp::ModDest::filter2Morph;
        const auto cutMod = matrix.getDestModulation (cDst);
        p.cutoffHz = juce::jlimit (20.0f, 20000.0f, p.cutoffHz * std::pow (2.0f, cutMod * 6.0f));
        p.resonance = juce::jlimit (0.0f, 0.98f, p.resonance + matrix.getDestModulation (rDst));
        p.morph = juce::jlimit (0.0f, 1.0f, p.morph + matrix.getDestModulation (mDst));
    }
    return p;
}

float FilterView::freqToX (float hz, juce::Rectangle<float> area) const noexcept
{
    constexpr float logMin = 1.30103f; // log10(20)
    constexpr float logMax = 4.30103f; // log10(20000)
    const auto t = (std::log10 (juce::jlimit (20.0f, 20000.0f, hz)) - logMin) / (logMax - logMin);
    return area.getX() + t * area.getWidth();
}

float FilterView::xToFreq (float x, juce::Rectangle<float> area) const noexcept
{
    constexpr float logMin = 1.30103f;
    constexpr float logMax = 4.30103f;
    const auto t = juce::jlimit (0.0f, 1.0f, (x - area.getX()) / std::max (1.0f, area.getWidth()));
    return std::pow (10.0f, logMin + t * (logMax - logMin));
}

void FilterView::refreshTelemetry() noexcept
{
    cutoff1->refreshTelemetry();
    res1->refreshTelemetry();
    drive1->refreshTelemetry();
    morph1->refreshTelemetry();
    mix1->refreshTelemetry();
    key1->refreshTelemetry();
    pan1->refreshTelemetry();
    cutoff2->refreshTelemetry();
    res2->refreshTelemetry();
    drive2->refreshTelemetry();
    morph2->refreshTelemetry();
    mix2->refreshTelemetry();
    key2->refreshTelemetry();
    pan2->refreshTelemetry();

    const dsp::FilterParams cur[2] { readFilterParams (0, true), readFilterParams (1, true) };
    auto differs = [] (const dsp::FilterParams& a, const dsp::FilterParams& b) noexcept
    {
        return a.enabled != b.enabled || a.type != b.type || std::abs (a.cutoffHz - b.cutoffHz) > 0.5f ||
               std::abs (a.resonance - b.resonance) > 0.003f || std::abs (a.drive - b.drive) > 0.003f ||
               std::abs (a.morph - b.morph) > 0.003f || std::abs (a.mix - b.mix) > 0.003f;
    };

    if (! hasLastGraphParams || differs (cur[0], lastGraphParams[0]) || differs (cur[1], lastGraphParams[1]))
    {
        lastGraphParams[0] = cur[0];
        lastGraphParams[1] = cur[1];
        hasLastGraphParams = true;
        repaint (graphBounds.toNearestInt().expanded (2));
    }
}

void FilterView::resized()
{
    auto b = getLocalBounds().reduced (10, 8);
    auto top = b.removeFromTop (24);
    tabF1.setBounds (top.removeFromLeft (68));
    top.removeFromLeft (4);
    tabF2.setBounds (top.removeFromLeft (68));
    top.removeFromLeft (6);

    auto onArea = top.removeFromLeft (44);
    onBtn1.setBounds (onArea);
    onBtn2.setBounds (onArea);
    top.removeFromLeft (6);

    typeBox1.setBounds (top);
    typeBox2.setBounds (top);

    b.removeFromTop (4);
    auto routeRow = b.removeFromTop (20);
    parallelBtn.setBounds (routeRow.removeFromRight (48));
    routeRow.removeFromRight (6);
    routeNoiseBtn.setBounds (routeRow.removeFromRight (34));
    routeSubBtn.setBounds (routeRow.removeFromRight (46));
    routeCBtn.setBounds (routeRow.removeFromRight (34));
    routeBBtn.setBounds (routeRow.removeFromRight (34));
    routeABtn.setBounds (routeRow.removeFromRight (34));

    b.removeFromTop (5);
    auto knobRow = b.removeFromBottom (68);
    const int kw = knobRow.getWidth() / 7;
    auto placeRow = [&] (std::initializer_list<ModKnob*> knobs)
    {
        auto r = knobRow;
        int i = 0;
        for (auto* k : knobs)
            k->setBounds (++i == 7 ? r : r.removeFromLeft (kw));
    };
    placeRow ({ cutoff1.get(), res1.get(), drive1.get(), morph1.get(), mix1.get(), key1.get(), pan1.get() });
    placeRow ({ cutoff2.get(), res2.get(), drive2.get(), morph2.get(), mix2.get(), key2.get(), pan2.get() });

    b.removeFromBottom (5);
    graphBounds = b.toFloat();
}

void FilterView::paint (juce::Graphics& g)
{
    const auto activeAccent = activeFilter == 0 ? theme::cyan : theme::violet;
    theme::drawCard (g, getLocalBounds().toFloat(), theme::radius, activeAccent);

    g.setFont (theme::monoFont (9.5f, true));
    g.setColour (theme::textSecondary);
    g.drawText ("ROUTING", 12, 36, 70, 20, juce::Justification::centredLeft);

    theme::drawWell (g, graphBounds, 7.0f);
    if (graphBounds.getWidth() < 12.0f || graphBounds.getHeight() < 12.0f)
        return;

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (graphBounds.reduced (1.5f).toNearestInt());

    // Sub-bass zone highlight (20..120 Hz)
    const float subEndX = freqToX (120.0f, graphBounds);
    g.setColour (theme::lime.withAlpha (0.045f));
    g.fillRect (juce::Rectangle<float> (graphBounds.getX(), graphBounds.getY(), subEndX - graphBounds.getX(),
                                        graphBounds.getHeight()));

    // Log-frequency grid
    g.setColour (theme::line.withAlpha (0.45f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float gx = freqToX (hz, graphBounds);
        g.drawVerticalLine (juce::roundToInt (gx), graphBounds.getY(), graphBounds.getBottom());
    }
    const float zeroY = graphBounds.getY() + graphBounds.getHeight() * 0.44f;
    g.setColour (theme::lineBright.withAlpha (0.5f));
    g.drawHorizontalLine (juce::roundToInt (zeroY), graphBounds.getX(), graphBounds.getRight());

    auto dbToY = [this, zeroY] (float db) noexcept
    {
        const auto norm = juce::jlimit (-24.0f, 18.0f, db);
        return zeroY - (norm / 24.0f) * (graphBounds.getHeight() * 0.42f);
    };

    auto drawCurve = [&] (int idx, juce::Colour col, bool isActive)
    {
        const auto p = readFilterParams (idx, true);
        if (! p.enabled)
            return;

        juce::Path stroke;
        const int steps = std::max (48, static_cast<int> (graphBounds.getWidth() * 0.5f));
        for (int i = 0; i <= steps; ++i)
        {
            const float x =
                graphBounds.getX() + graphBounds.getWidth() * static_cast<float> (i) / static_cast<float> (steps);
            const float hz = xToFreq (x, graphBounds);
            const float y = dbToY (dsp::BassFilter::responseDb (p, hz));
            if (i == 0)
                stroke.startNewSubPath (x, y);
            else
                stroke.lineTo (x, y);
        }

        if (isActive)
        {
            juce::Path fill (stroke);
            fill.lineTo (graphBounds.getRight(), graphBounds.getBottom());
            fill.lineTo (graphBounds.getX(), graphBounds.getBottom());
            fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.28f), 0.0f, graphBounds.getY(),
                                                     col.withAlpha (0.01f), 0.0f, graphBounds.getBottom(), false));
            g.fillPath (fill);

            g.setColour (col.withAlpha (0.30f));
            g.strokePath (stroke,
                          juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (col.brighter (0.25f));
            g.strokePath (stroke,
                          juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setColour (col.withAlpha (0.55f));
            g.strokePath (stroke,
                          juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Draggable cutoff/resonance puck
        const float px = freqToX (p.cutoffHz, graphBounds);
        const float py =
            juce::jlimit (graphBounds.getY() + 8.0f, graphBounds.getBottom() - 8.0f,
                          graphBounds.getBottom() - p.resonance * (graphBounds.getHeight() - 18.0f) - 9.0f);
        if (isActive)
            theme::drawGlow (g, { px, py }, 16.0f, col, 0.45f);
        g.setColour (theme::bg0);
        g.fillEllipse (px - 5.5f, py - 5.5f, 11.0f, 11.0f);
        g.setColour (isActive ? theme::textPrimary : col);
        g.drawEllipse (px - 5.5f, py - 5.5f, 11.0f, 11.0f, isActive ? 2.0f : 1.3f);
    };

    // Draw inactive curve behind active curve
    const int other = activeFilter == 0 ? 1 : 0;
    drawCurve (other, other == 0 ? theme::cyan : theme::violet, false);
    drawCurve (activeFilter, activeAccent, true);

    // Subtle labels
    g.setFont (theme::monoFont (9.5f));
    g.setColour (theme::lime.withAlpha (0.65f));
    g.drawText ("SUB", static_cast<int> (graphBounds.getX() + 5.0f), static_cast<int> (graphBounds.getBottom() - 15.0f),
                32, 13, juce::Justification::centredLeft);
    g.setColour (theme::textSecondary.withAlpha (0.65f));
    g.drawText ("100", static_cast<int> (freqToX (100.0f, graphBounds) - 12.0f),
                static_cast<int> (graphBounds.getBottom() - 15.0f), 28, 13, juce::Justification::centred);
    g.drawText ("1k", static_cast<int> (freqToX (1000.0f, graphBounds) - 12.0f),
                static_cast<int> (graphBounds.getBottom() - 15.0f), 24, 13, juce::Justification::centred);
    g.drawText ("10k", static_cast<int> (freqToX (10000.0f, graphBounds) - 14.0f),
                static_cast<int> (graphBounds.getBottom() - 15.0f), 28, 13, juce::Justification::centred);
}

void FilterView::mouseDown (const juce::MouseEvent& e)
{
    if (! graphBounds.contains (e.position))
        return;

    draggingGraph = true;
    const auto pre = activeFilter == 0 ? juce::String ("flt1") : juce::String ("flt2");
    if (auto* cut = state.getParameter (pre + "_cutoff"))
        cut->beginChangeGesture();
    if (auto* res = state.getParameter (pre + "_res"))
        res->beginChangeGesture();
    mouseDrag (e);
}

void FilterView::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingGraph)
        return;

    const auto pre = activeFilter == 0 ? juce::String ("flt1") : juce::String ("flt2");
    const float hz = xToFreq (e.position.x, graphBounds);
    const float resVal = juce::jlimit (
        0.0f, 0.98f, 1.0f - (e.position.y - graphBounds.getY()) / std::max (1.0f, graphBounds.getHeight()));

    if (auto* cut = state.getParameter (pre + "_cutoff"))
        cut->setValueNotifyingHost (cut->convertTo0to1 (hz));
    if (auto* res = state.getParameter (pre + "_res"))
        res->setValueNotifyingHost (res->convertTo0to1 (resVal));
    repaint();
}

void FilterView::mouseUp (const juce::MouseEvent&)
{
    if (! draggingGraph)
        return;

    draggingGraph = false;
    const auto pre = activeFilter == 0 ? juce::String ("flt1") : juce::String ("flt2");
    if (auto* cut = state.getParameter (pre + "_cutoff"))
        cut->endChangeGesture();
    if (auto* res = state.getParameter (pre + "_res"))
        res->endChangeGesture();
}
} // namespace subforge
