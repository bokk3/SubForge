#include "gui/WavetableEditorView.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
WavetableEditorView::WavetableEditorView (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& synthEngine)
    : state (apvts)
    , engine (synthEngine)
{
    targetBox.addItemList ({ "OSC A", "OSC B", "OSC C" }, 1);
    targetBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (targetBox);

    loadBtn.onClick = [this] { loadFromOsc(); };
    sendBtn.onClick = [this] { (void)sendToOscillator(); };
    addAndMakeVisible (loadBtn);
    addAndMakeVisible (sendBtn);

    frameSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    frameSlider.setRange (0.0, static_cast<double> (dsp::kDefaultFrames - 1), 1.0);
    frameSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 22);
    frameSlider.onValueChange = [this] { selectFrame (static_cast<int> (frameSlider.getValue())); };
    addAndMakeVisible (frameSlider);

    formulaEdit.setMultiLine (false);
    formulaEdit.setText (dsp::WavetableEditorEngine::presetFormulas()[0], false);
    formulaEdit.setFont (theme::monoFont (12.5f));
    formulaEdit.setColour (juce::TextEditor::backgroundColourId, theme::bg0);
    formulaEdit.setColour (juce::TextEditor::textColourId, theme::lime);
    formulaEdit.setColour (juce::TextEditor::outlineColourId, theme::line);
    formulaEdit.setTooltip ("Variables: x (phase -1..1), z (frame 0..1), pi, e. Functions: sin cos tan tanh abs sign "
                            "sqrt exp log pow min max clamp saw tri sqr");
    addAndMakeVisible (formulaEdit);

    formulaPresetBox.addItemList (dsp::WavetableEditorEngine::presetFormulas(), 1);
    formulaPresetBox.setTextWhenNothingSelected ("Formula presets...");
    formulaPresetBox.onChange = [this]
    {
        const auto list = dsp::WavetableEditorEngine::presetFormulas();
        const int i = formulaPresetBox.getSelectedItemIndex();
        if (i >= 0 && i < list.size())
            formulaEdit.setText (list[i], false);
    };
    addAndMakeVisible (formulaPresetBox);

    applyAllBtn.onClick = [this]
    {
        const auto err = applyFormulaText (formulaEdit.getText(), true);
        reportStatus (err.isEmpty() ? "Formula applied to all 64 frames" : "Formula error: " + err, err.isNotEmpty());
    };
    applyFrameBtn.onClick = [this]
    {
        const auto err = applyFormulaText (formulaEdit.getText(), false);
        reportStatus (err.isEmpty() ? "Formula applied to frame " + juce::String (currentFrame + 1)
                                    : "Formula error: " + err,
                      err.isNotEmpty());
    };
    addAndMakeVisible (applyAllBtn);
    addAndMakeVisible (applyFrameBtn);

    auto& ed = engine.getWavetableEditor();
    normalizeBtn.onClick = [this, &ed]
    {
        ed.normalizeFrame (currentFrame);
        refreshHarmonics();
        repaint();
    };
    dcBtn.onClick = [this, &ed]
    {
        ed.removeDcFrame (currentFrame);
        refreshHarmonics();
        repaint();
    };
    mirrorBtn.onClick = [this, &ed]
    {
        ed.mirrorFrame (currentFrame);
        refreshHarmonics();
        repaint();
    };
    reverseBtn.onClick = [this, &ed]
    {
        ed.reverseFrame (currentFrame);
        refreshHarmonics();
        repaint();
    };
    morphLinBtn.onClick = [this, &ed]
    {
        ed.morphFrames (0, currentFrame, false);
        reportStatus ("Linear morph frame 1 > " + juce::String (currentFrame + 1), false);
        repaint();
    };
    morphSpecBtn.onClick = [this, &ed]
    {
        ed.morphFrames (0, currentFrame, true);
        reportStatus ("Spectral morph frame 1 > " + juce::String (currentFrame + 1), false);
        repaint();
    };
    for (auto* b : { &normalizeBtn, &dcBtn, &mirrorBtn, &reverseBtn, &morphLinBtn, &morphSpecBtn })
        addAndMakeVisible (*b);

    loadFromOsc();
}

juce::String WavetableEditorView::targetPrefix() const
{
    switch (targetBox.getSelectedId())
    {
        case 2:
            return "oscB";
        case 3:
            return "oscC";
        default:
            return "oscA";
    }
}

void WavetableEditorView::reportStatus (const juce::String& message, bool isError)
{
    statusText = message;
    statusIsError = isError;
    repaint();
}

void WavetableEditorView::loadFromOsc()
{
    const auto prefix = targetPrefix();
    int tableIdx = 0;
    if (auto* p = state.getRawParameterValue (prefix + "_table"))
        tableIdx = juce::roundToInt (p->load());
    if (const auto wt = engine.getWavetableBank().getTable (tableIdx))
    {
        engine.getWavetableEditor().loadFromWavetable (*wt);
        reportStatus ("Loaded '" + wt->name + "' from " + prefix.replace ("osc", "OSC "), false);
    }
    selectFrame (currentFrame);
}

void WavetableEditorView::selectFrame (int frame)
{
    currentFrame = juce::jlimit (0, dsp::kDefaultFrames - 1, frame);
    if (static_cast<int> (frameSlider.getValue()) != currentFrame)
        frameSlider.setValue (currentFrame, juce::dontSendNotification);
    refreshHarmonics();
    repaint();
}

void WavetableEditorView::refreshHarmonics()
{
    engine.getWavetableEditor().extractHarmonics (currentFrame, mags, phases);
}

juce::String WavetableEditorView::applyFormulaText (const juce::String& text, bool allFrames)
{
    const auto err = engine.getWavetableEditor().applyFormula (text, allFrames, currentFrame);
    if (err.isEmpty())
    {
        refreshHarmonics();
        repaint();
    }
    return err;
}

int WavetableEditorView::sendToOscillator()
{
    const auto name = "User WT " + juce::String (customCounter++);
    auto wt = engine.getWavetableEditor().buildWavetable (name);
    const int idx = engine.getWavetableBank().addOrReplaceCustomTable (std::move (wt));

    const auto prefix = targetPrefix();
    if (auto* p = state.getParameter (prefix + "_table"))
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (idx)));
    if (onTableListChanged)
        onTableListChanged();
    reportStatus (
        "Sent '" + name + "' to " + prefix.replace ("osc", "OSC ") + " (table #" + juce::String (idx + 1) + ")", false);
    return idx;
}

void WavetableEditorView::resized()
{
    auto b = getLocalBounds().reduced (12, 10);

    auto top = b.removeFromTop (26);
    targetBox.setBounds (top.removeFromLeft (84));
    top.removeFromLeft (6);
    loadBtn.setBounds (top.removeFromLeft (130));
    top.removeFromLeft (6);
    sendBtn.setBounds (top.removeFromRight (120));
    top.removeFromRight (8);
    frameSlider.setBounds (top.withTrimmedLeft (50));

    b.removeFromTop (8);
    auto bottom = b.removeFromBottom (68);
    auto fRow = bottom.removeFromTop (28);
    applyFrameBtn.setBounds (fRow.removeFromRight (168));
    fRow.removeFromRight (4);
    applyAllBtn.setBounds (fRow.removeFromRight (178));
    fRow.removeFromRight (6);
    formulaPresetBox.setBounds (fRow.removeFromRight (190));
    fRow.removeFromRight (6);
    formulaEdit.setBounds (fRow);

    bottom.removeFromTop (6);
    auto tRow = bottom.removeFromTop (26);
    const int tw = 96;
    for (auto* btn : { &normalizeBtn, &dcBtn, &mirrorBtn, &reverseBtn })
    {
        btn->setBounds (tRow.removeFromLeft (tw));
        tRow.removeFromLeft (4);
    }
    tRow.removeFromLeft (10);
    morphLinBtn.setBounds (tRow.removeFromLeft (170));
    tRow.removeFromLeft (4);
    morphSpecBtn.setBounds (tRow.removeFromLeft (176));

    b.removeFromBottom (8);
    const int harmH = static_cast<int> (static_cast<float> (b.getHeight()) * 0.34f);
    harmArea = b.removeFromBottom (harmH).toFloat();
    b.removeFromBottom (8);
    auto left = b.removeFromLeft (static_cast<int> (static_cast<float> (b.getWidth()) * 0.64f));
    waveArea = left.toFloat();
    b.removeFromLeft (8);
    previewArea = b.toFloat();
}

void WavetableEditorView::paint (juce::Graphics& g)
{
    theme::drawCard (g, getLocalBounds().toFloat().reduced (2.0f), theme::radius, theme::cyan);

    g.setFont (theme::monoFont (10.5f, true));
    g.setColour (theme::textSecondary);
    g.drawText ("FRAME", 12 + 84 + 6 + 130 + 6, 10, 48, 26, juce::Justification::centredLeft);

    auto& ed = engine.getWavetableEditor();
    const auto& frame = ed.frame (currentFrame);

    // --- Waveform editor
    theme::drawWell (g, waveArea, 7.0f);
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (waveArea.reduced (1.5f).toNearestInt());
        const float midY = waveArea.getCentreY();
        g.setColour (theme::line.withAlpha (0.5f));
        g.drawHorizontalLine (juce::roundToInt (midY), waveArea.getX(), waveArea.getRight());
        for (int i = 1; i < 8; ++i)
            g.drawVerticalLine (
                juce::roundToInt (waveArea.getX() + waveArea.getWidth() * static_cast<float> (i) / 8.0f),
                waveArea.getY(), waveArea.getBottom());

        juce::Path p;
        const int cols = std::max (64, static_cast<int> (waveArea.getWidth()));
        for (int i = 0; i < cols; ++i)
        {
            const int si = std::min (dsp::kTableSize - 1, i * dsp::kTableSize / cols);
            const float x =
                waveArea.getX() + waveArea.getWidth() * static_cast<float> (i) / static_cast<float> (cols - 1);
            const float y = midY - frame[static_cast<std::size_t> (si)] * waveArea.getHeight() * 0.44f;
            if (i == 0)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }
        juce::Path fill (p);
        fill.lineTo (waveArea.getRight(), midY);
        fill.lineTo (waveArea.getX(), midY);
        fill.closeSubPath();
        g.setColour (theme::cyan.withAlpha (0.12f));
        g.fillPath (fill);
        g.setColour (theme::cyan.withAlpha (0.3f));
        g.strokePath (p, juce::PathStrokeType (4.0f));
        g.setColour (theme::cyanBright);
        g.strokePath (p, juce::PathStrokeType (1.8f));

        g.setFont (theme::monoFont (9.5f));
        g.setColour (theme::textSecondary.withAlpha (0.8f));
        g.drawText ("DRAW WAVEFORM  |  frame " + juce::String (currentFrame + 1) + " / 64",
                    waveArea.toNearestInt().reduced (6, 3), juce::Justification::topLeft);
    }

    // --- Wavetable preview (stacked frames)
    theme::drawWell (g, previewArea, 7.0f);
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (previewArea.reduced (1.5f).toNearestInt());
        const int slices = 24;
        const float sliceH = previewArea.getHeight() * 0.50f;
        for (int s = slices - 1; s >= 0; --s)
        {
            const int f = s * (dsp::kDefaultFrames - 1) / (slices - 1);
            const auto& fr = ed.frame (f);
            const float depth = static_cast<float> (s) / static_cast<float> (slices - 1);
            const float baseY = previewArea.getBottom() - 42.0f - depth * (previewArea.getHeight() - sliceH - 18.0f);
            const float xOff = depth * 26.0f;
            juce::Path p;
            const int cols = 96;
            for (int i = 0; i < cols; ++i)
            {
                const int si = std::min (dsp::kTableSize - 1, i * dsp::kTableSize / cols);
                const float x =
                    previewArea.getX() + 8.0f + xOff +
                    (previewArea.getWidth() - 46.0f) * static_cast<float> (i) / static_cast<float> (cols - 1);
                const float y = baseY - fr[static_cast<std::size_t> (si)] * sliceH * 0.28f;
                if (i == 0)
                    p.startNewSubPath (x, y);
                else
                    p.lineTo (x, y);
            }
            const bool active = std::abs (f - currentFrame) <= (dsp::kDefaultFrames / slices) / 2 + 1;
            g.setColour (active ? theme::lime : theme::cyan.withAlpha (0.18f + 0.35f * (1.0f - depth)));
            g.strokePath (p, juce::PathStrokeType (active ? 2.0f : 1.0f));
        }
        g.setFont (theme::monoFont (9.5f));
        g.setColour (theme::textSecondary.withAlpha (0.8f));
        g.drawText ("WAVETABLE PREVIEW", previewArea.toNearestInt().reduced (6, 3), juce::Justification::topLeft);
    }

    // --- Harmonic editor
    theme::drawWell (g, harmArea, 7.0f);
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (harmArea.reduced (1.5f).toNearestInt());
        const float bw = harmArea.getWidth() / static_cast<float> (dsp::kNumHarmonics);
        for (int h = 0; h < dsp::kNumHarmonics; ++h)
        {
            const float m = juce::jlimit (0.0f, 1.0f, mags[static_cast<std::size_t> (h)]);
            const float barH = m * (harmArea.getHeight() - 26.0f);
            const auto r = juce::Rectangle<float> (harmArea.getX() + static_cast<float> (h) * bw + 1.0f,
                                                   harmArea.getBottom() - 4.0f - barH, bw - 2.0f, barH);
            g.setColour ((h % 2 == 0 ? theme::lime : theme::cyan).withAlpha (0.35f + 0.55f * m));
            g.fillRoundedRectangle (r, 1.5f);
        }
        g.setFont (theme::monoFont (9.5f));
        g.setColour (theme::textSecondary.withAlpha (0.8f));
        g.drawText ("HARMONICS 1-64 (drag to sculpt)", harmArea.toNearestInt().reduced (6, 3),
                    juce::Justification::topLeft);
    }

    if (statusText.isNotEmpty())
    {
        g.setFont (theme::font (11.0f));
        g.setColour (statusIsError ? theme::coral : theme::lime);
        g.drawText (statusText, getLocalBounds().reduced (14, 8).removeFromBottom (14),
                    juce::Justification::centredRight);
    }
}

void WavetableEditorView::setWaveAt (juce::Point<float> p, bool isStart)
{
    const float nx = juce::jlimit (0.0f, 1.0f, (p.x - waveArea.getX()) / std::max (1.0f, waveArea.getWidth()));
    const float val = juce::jlimit (-1.0f, 1.0f, (waveArea.getCentreY() - p.y) / (waveArea.getHeight() * 0.44f));
    const int idx = juce::jlimit (0, dsp::kTableSize - 1, static_cast<int> (nx * static_cast<float> (dsp::kTableSize)));

    auto& frame = engine.getWavetableEditor().frame (currentFrame);
    if (isStart || lastWaveIdx < 0)
    {
        frame[static_cast<std::size_t> (idx)] = val;
    }
    else
    {
        const int a = std::min (lastWaveIdx, idx);
        const int b = std::max (lastWaveIdx, idx);
        const float va = lastWaveIdx <= idx ? lastWaveVal : val;
        const float vb = lastWaveIdx <= idx ? val : lastWaveVal;
        for (int i = a; i <= b; ++i)
        {
            const float t = b == a ? 1.0f : static_cast<float> (i - a) / static_cast<float> (b - a);
            frame[static_cast<std::size_t> (i)] = va + (vb - va) * t;
        }
    }
    lastWaveIdx = idx;
    lastWaveVal = val;
}

void WavetableEditorView::setHarmonicAt (juce::Point<float> p)
{
    const float nx = juce::jlimit (0.0f, 0.9999f, (p.x - harmArea.getX()) / std::max (1.0f, harmArea.getWidth()));
    const int h = static_cast<int> (nx * static_cast<float> (dsp::kNumHarmonics));
    const float m = juce::jlimit (0.0f, 1.0f, (harmArea.getBottom() - 4.0f - p.y) / (harmArea.getHeight() - 26.0f));
    mags[static_cast<std::size_t> (h)] = m;
    engine.getWavetableEditor().applyHarmonics (currentFrame, mags, phases);
}

void WavetableEditorView::mouseDown (const juce::MouseEvent& e)
{
    lastWaveIdx = -1;
    if (waveArea.contains (e.position))
    {
        dragKind = 1;
        setWaveAt (e.position, true);
        repaint();
    }
    else if (harmArea.contains (e.position))
    {
        dragKind = 2;
        setHarmonicAt (e.position);
        repaint();
    }
    else
    {
        dragKind = 0;
    }
}

void WavetableEditorView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragKind == 1)
        setWaveAt (e.position, false);
    else if (dragKind == 2)
        setHarmonicAt (e.position);
    else
        return;
    repaint();
}

void WavetableEditorView::mouseUp (const juce::MouseEvent&)
{
    if (dragKind != 0)
    {
        dragKind = 0;
        lastWaveIdx = -1;
        refreshHarmonics();
        repaint();
    }
}
} // namespace subforge
