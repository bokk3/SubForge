#include "gui/ModMatrixView.h"

#include "dsp/Modulators.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
ModMatrixView::SlotRow::SlotRow (dsp::ModMatrix& m, int slotIdx, std::function<void()> onChangeCb)
    : matrix (m)
    , index (slotIdx)
    , onChanged (std::move (onChangeCb))
{
    enableBtn.setToggleState (true, juce::dontSendNotification);
    enableBtn.onClick = [this] { pushToMatrix(); };
    addAndMakeVisible (enableBtn);

    srcBox.addItemList (dsp::allModSourceNames(), 1);
    srcBox.onChange = [this] { pushToMatrix(); };
    addAndMakeVisible (srcBox);

    dstBox.addItemList (dsp::allModDestNames(), 1);
    dstBox.onChange = [this] { pushToMatrix(); };
    addAndMakeVisible (dstBox);

    auxBox.addItemList (dsp::allModSourceNames(), 1);
    auxBox.setTooltip ("AUX source: multiplies the modulation depth (Serum-style)");
    auxBox.onChange = [this] { pushToMatrix(); };
    addAndMakeVisible (auxBox);

    amountSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    amountSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 22);
    amountSlider.setRange (-1.0, 1.0, 0.01);
    amountSlider.setNumDecimalPlacesToDisplay (2);
    amountSlider.setDoubleClickReturnValue (true, 0.0);
    amountSlider.onValueChange = [this] { pushToMatrix(); };
    addAndMakeVisible (amountSlider);

    curveSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    curveSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    curveSlider.setRange (-1.0, 1.0, 0.01);
    curveSlider.setDoubleClickReturnValue (true, 0.0);
    curveSlider.setTooltip ("Remap curve (-1 = exponential, +1 = logarithmic)");
    curveSlider.onValueChange = [this] { pushToMatrix(); };
    addAndMakeVisible (curveSlider);

    bipolarBtn.onClick = [this] { pushToMatrix(); };
    addAndMakeVisible (bipolarBtn);

    clearBtn.onClick = [this]
    {
        matrix.clearSlot (index);
        syncFromMatrix();
        if (onChanged)
            onChanged();
    };
    addAndMakeVisible (clearBtn);

    syncFromMatrix();
}

void ModMatrixView::SlotRow::syncFromMatrix()
{
    syncing = true;
    const auto s = matrix.getSlot (index);
    enableBtn.setToggleState (s.enabled, juce::dontSendNotification);
    srcBox.setSelectedId (static_cast<int> (s.source) + 1, juce::dontSendNotification);
    dstBox.setSelectedId (static_cast<int> (s.dest) + 1, juce::dontSendNotification);
    auxBox.setSelectedId (static_cast<int> (s.auxSource) + 1, juce::dontSendNotification);
    amountSlider.setValue (static_cast<double> (s.amount), juce::dontSendNotification);
    curveSlider.setValue (static_cast<double> (s.curve), juce::dontSendNotification);
    bipolarBtn.setToggleState (s.bipolar, juce::dontSendNotification);
    syncing = false;
    repaint();
}

void ModMatrixView::SlotRow::pushToMatrix()
{
    if (syncing)
        return;

    dsp::ModSlot s = matrix.getSlot (index);
    s.enabled = enableBtn.getToggleState();
    const int srcId = std::max (0, srcBox.getSelectedId() - 1);
    const int dstId = std::max (0, dstBox.getSelectedId() - 1);
    const int auxId = std::max (0, auxBox.getSelectedId() - 1);
    s.source = static_cast<dsp::ModSource> (juce::jlimit (0, static_cast<int> (dsp::ModSource::count) - 1, srcId));
    s.dest = static_cast<dsp::ModDest> (juce::jlimit (0, static_cast<int> (dsp::ModDest::count) - 1, dstId));
    s.auxSource = static_cast<dsp::ModSource> (juce::jlimit (0, static_cast<int> (dsp::ModSource::count) - 1, auxId));
    s.amount = static_cast<float> (amountSlider.getValue());
    s.curve = static_cast<float> (curveSlider.getValue());
    s.bipolar = bipolarBtn.getToggleState();
    matrix.setSlot (index, s);
    repaint();
}

void ModMatrixView::SlotRow::refreshActivity() noexcept
{
    const auto s = matrix.getSlot (index);
    float target = 0.0f;
    if (s.enabled && s.source != dsp::ModSource::none && s.dest != dsp::ModDest::none)
        target = std::abs (matrix.getSourceLevel (s.source) * s.amount);
    const float next = liveActivity + 0.3f * (target - liveActivity);
    if (std::abs (next - liveActivity) > 0.005f)
    {
        liveActivity = next;
        repaint (meterRect.toNearestInt().expanded (2));
    }
}

void ModMatrixView::SlotRow::resized()
{
    auto b = getLocalBounds().reduced (6, 3);
    b.removeFromLeft (28);
    enableBtn.setBounds (b.removeFromLeft (28));
    b.removeFromLeft (4);
    srcBox.setBounds (b.removeFromLeft (118));
    b.removeFromLeft (18);
    dstBox.setBounds (b.removeFromLeft (158));
    b.removeFromLeft (6);
    auxBox.setBounds (b.removeFromLeft (100));
    b.removeFromLeft (8);

    clearBtn.setBounds (b.removeFromRight (28));
    b.removeFromRight (6);
    meterRect = b.removeFromRight (56).reduced (0, 6).toFloat();
    b.removeFromRight (6);
    bipolarBtn.setBounds (b.removeFromRight (40));
    b.removeFromRight (6);
    curveSlider.setBounds (b.removeFromRight (64));
    b.removeFromRight (6);
    amountSlider.setBounds (b);
}

void ModMatrixView::SlotRow::paint (juce::Graphics& g)
{
    const auto s = matrix.getSlot (index);
    const bool active = s.enabled && s.source != dsp::ModSource::none && s.dest != dsp::ModDest::none;
    auto b = getLocalBounds().reduced (2, 1).toFloat();

    g.setColour (active ? theme::bg2.withAlpha (0.82f) : theme::bg0.withAlpha (0.55f));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (active ? theme::cyan.withAlpha (0.35f) : theme::line.withAlpha (0.45f));
    g.drawRoundedRectangle (b, 5.0f, 1.0f);

    g.setFont (theme::monoFont (10.5f, true));
    g.setColour (active ? theme::cyan : theme::textSecondary);
    g.drawText (juce::String (index + 1).paddedLeft ('0', 2), 8, 0, 24, getHeight(), juce::Justification::centredLeft);

    g.setColour (active ? theme::lime : theme::textSecondary.withAlpha (0.5f));
    g.drawText ("->", srcBox.getRight(), 0, 18, getHeight(), juce::Justification::centred);

    g.setColour (theme::bg0);
    g.fillRoundedRectangle (meterRect, 3.0f);
    const float w = meterRect.getWidth() * juce::jlimit (0.0f, 1.0f, liveActivity);
    if (w > 1.5f)
    {
        g.setColour (s.amount >= 0.0f ? theme::lime : theme::coral);
        g.fillRoundedRectangle (meterRect.withWidth (w), 3.0f);
    }
}

// =====================================================================================================================
ModMatrixView::ModMatrixView (juce::AudioProcessorValueTreeState& apvts, dsp::ModMatrix& modMatrix)
    : matrix (modMatrix)
{
    for (int i = 0; i < dsp::kMaxModSlots; ++i)
    {
        rows[static_cast<std::size_t> (i)] = std::make_unique<SlotRow> (matrix, i, [this] { repaint(); });
        rowsContainer.addAndMakeVisible (*rows[static_cast<std::size_t> (i)]);
    }

    viewport.setViewedComponent (&rowsContainer, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    addBtn.onClick = [this]
    {
        for (int i = 0; i < dsp::kMaxModSlots; ++i)
        {
            const auto s = matrix.getSlot (i);
            if (s.source == dsp::ModSource::none || s.dest == dsp::ModDest::none)
            {
                dsp::ModSlot created;
                created.source = dsp::ModSource::lfo1;
                created.dest = dsp::ModDest::filter1Cutoff;
                created.amount = 0.35f;
                matrix.setSlot (i, created);
                rows[static_cast<std::size_t> (i)]->syncFromMatrix();
                viewport.setViewPosition (0, std::max (0, i * 34 - 100));
                break;
            }
        }
    };
    clearAllBtn.onClick = [this]
    {
        matrix.clearAll();
        syncFromMatrix();
    };
    addAndMakeVisible (addBtn);
    addAndMakeVisible (clearAllBtn);

    struct BadgeSpec
    {
        dsp::ModSource src;
        const char* label;
        juce::Colour col;
    };
    const std::array<BadgeSpec, 25> specs { { { dsp::ModSource::env1, "ENV 1", theme::cyan },
                                              { dsp::ModSource::env2, "ENV 2", theme::lime },
                                              { dsp::ModSource::env3, "ENV 3", theme::violet },
                                              { dsp::ModSource::lfo1, "LFO 1", theme::lime },
                                              { dsp::ModSource::lfo2, "LFO 2", theme::cyan },
                                              { dsp::ModSource::lfo3, "LFO 3", theme::violet },
                                              { dsp::ModSource::lfo4, "LFO 4", theme::amber },
                                              { dsp::ModSource::lfo5, "LFO 5", theme::coral },
                                              { dsp::ModSource::lfo6, "LFO 6", theme::cyanBright },
                                              { dsp::ModSource::lfo7, "LFO 7", theme::lime },
                                              { dsp::ModSource::lfo8, "LFO 8", theme::violet },
                                              { dsp::ModSource::random1, "RAND 1", theme::amber },
                                              { dsp::ModSource::random2, "RAND 2", theme::coral },
                                              { dsp::ModSource::macro1, "MACRO 1", theme::cyan },
                                              { dsp::ModSource::macro2, "MACRO 2", theme::lime },
                                              { dsp::ModSource::macro3, "MACRO 3", theme::violet },
                                              { dsp::ModSource::macro4, "MACRO 4", theme::coral },
                                              { dsp::ModSource::velocity, "VELOCITY", theme::amber },
                                              { dsp::ModSource::modWheel, "MOD WHEEL", theme::cyan },
                                              { dsp::ModSource::aftertouch, "AFTERTCH", theme::lime },
                                              { dsp::ModSource::pitchBend, "PITCH BND", theme::violet },
                                              { dsp::ModSource::keytrack, "KEYTRACK", theme::violet },
                                              { dsp::ModSource::chaos, "NOTE RAND", theme::coral },
                                              { dsp::ModSource::noteOnAlt, "NOTE ALT", theme::amber },
                                              { dsp::ModSource::mpeSlide, "MPE SLIDE", theme::cyanBright } } };

    for (const auto& sp : specs)
    {
        auto b = std::make_unique<ModSourceBadge> (sp.src, sp.label, sp.col);
        addAndMakeVisible (*b);
        sourceBadges.push_back (std::move (b));
        badgeSources.push_back (sp.src);
    }

    // Vital-style Random / Chaos generator controls
    for (int r = 0; r < dsp::kNumRandoms; ++r)
    {
        auto& rc = randoms[static_cast<std::size_t> (r)];
        const auto pre = "rand" + juce::String (r + 1);
        rc.style.addItemList (dsp::randomStyleNames(), 1);
        rc.sync.addItemList (dsp::lfoSyncNames(), 1);
        rc.rate.setSliderStyle (juce::Slider::LinearHorizontal);
        rc.rate.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
        rc.rate.setNumDecimalPlacesToDisplay (2);
        rc.bipolar.setButtonText ("BI");
        addAndMakeVisible (rc.style);
        addAndMakeVisible (rc.sync);
        addAndMakeVisible (rc.rate);
        addAndMakeVisible (rc.bipolar);
        rc.styleAtt =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, pre + "_style", rc.style);
        rc.syncAtt =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, pre + "_sync", rc.sync);
        rc.rateAtt =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, pre + "_rate", rc.rate);
        rc.biAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, pre + "_bipolar",
                                                                                           rc.bipolar);
    }
}

void ModMatrixView::syncFromMatrix()
{
    for (auto& r : rows)
        r->syncFromMatrix();
    repaint();
}

void ModMatrixView::refreshTelemetry() noexcept
{
    for (auto& r : rows)
        r->refreshActivity();
    for (std::size_t i = 0; i < sourceBadges.size(); ++i)
        sourceBadges[i]->setActivity (matrix.getSourceLevel (badgeSources[i]));
}

void ModMatrixView::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    auto right = area.removeFromRight (240);
    area.removeFromRight (10);

    leftCard = area.toFloat();

    auto innerLeft = area.reduced (12, 10);
    auto hdr = innerLeft.removeFromTop (28);
    clearAllBtn.setBounds (hdr.removeFromRight (88));
    hdr.removeFromRight (6);
    addBtn.setBounds (hdr.removeFromRight (92));

    innerLeft.removeFromTop (8);
    viewport.setBounds (innerLeft);

    constexpr int rowH = 34;
    const int contentW = std::max (760, innerLeft.getWidth() - 14);
    rowsContainer.setSize (contentW, dsp::kMaxModSlots * rowH);
    for (int i = 0; i < dsp::kMaxModSlots; ++i)
        rows[static_cast<std::size_t> (i)]->setBounds (0, i * rowH, contentW, rowH);

    // Right column: source dock (2 columns) + random generators
    const int randH = 176;
    rightCard = right.withTrimmedBottom (randH + 8).toFloat();
    randomCard = right.removeFromBottom (randH).toFloat();

    auto dock = rightCard.toNearestInt().reduced (10, 8);
    dock.removeFromTop (24);
    constexpr int gap = 4;
    const int numRows = (static_cast<int> (sourceBadges.size()) + 1) / 2;
    const int badgeH = std::max (18, std::min (24, (dock.getHeight() - gap * (numRows - 1)) / std::max (1, numRows)));
    const int colW = (dock.getWidth() - gap) / 2;
    for (std::size_t i = 0; i < sourceBadges.size(); ++i)
    {
        const int col = static_cast<int> (i) % 2;
        const int row = static_cast<int> (i) / 2;
        sourceBadges[i]->setBounds (dock.getX() + col * (colW + gap), dock.getY() + row * (badgeH + gap), colW, badgeH);
    }

    auto rnd = randomCard.toNearestInt().reduced (10, 8);
    rnd.removeFromTop (22);
    const int blockH = rnd.getHeight() / 2;
    for (int r = 0; r < dsp::kNumRandoms; ++r)
    {
        auto& rc = randoms[static_cast<std::size_t> (r)];
        auto blk = rnd.removeFromTop (blockH);
        rc.area = blk;
        blk.removeFromLeft (46);
        auto line1 = blk.removeFromTop (24);
        rc.style.setBounds (line1.removeFromLeft (92));
        line1.removeFromLeft (4);
        rc.sync.setBounds (line1.removeFromLeft (58));
        line1.removeFromLeft (4);
        rc.bipolar.setBounds (line1);
        blk.removeFromTop (3);
        rc.rate.setBounds (blk.removeFromTop (24));
    }
}

void ModMatrixView::paint (juce::Graphics& g)
{
    theme::drawCard (g, leftCard, theme::radius, theme::cyan);
    theme::drawCard (g, rightCard, theme::radius, theme::lime);
    theme::drawCard (g, randomCard, theme::radius, theme::amber);

    auto lh = leftCard.toNearestInt().reduced (12, 10).removeFromTop (28);
    g.setFont (theme::semiBoldFont (13.0f));
    g.setColour (theme::cyan);
    g.drawText ("MODULATION MATRIX (64 SLOTS)", lh.removeFromLeft (280), juce::Justification::centredLeft);
    g.setFont (theme::monoFont (9.5f));
    g.setColour (theme::textSecondary);
    g.drawText ("SRC -> DEST | AUX SRC scales depth | AMOUNT | CURVE | BI", lh.removeFromLeft (420),
                juce::Justification::centredLeft);

    auto rh = rightCard.toNearestInt().reduced (12, 10).removeFromTop (28);
    g.setFont (theme::semiBoldFont (12.5f));
    g.setColour (theme::lime);
    g.drawText ("DRAG A SOURCE ONTO ANY KNOB", rh, juce::Justification::centredLeft);

    auto rt = randomCard.toNearestInt().reduced (12, 8).removeFromTop (22);
    g.setFont (theme::semiBoldFont (12.0f));
    g.setColour (theme::amber);
    g.drawText ("RANDOM / CHAOS GENERATORS", rt, juce::Justification::centredLeft);

    g.setFont (theme::monoFont (10.5f, true));
    g.setColour (theme::textSecondary);
    for (int r = 0; r < dsp::kNumRandoms; ++r)
        g.drawText ("RND " + juce::String (r + 1), randoms[static_cast<std::size_t> (r)].area.withWidth (44),
                    juce::Justification::topLeft);
}
} // namespace subforge
