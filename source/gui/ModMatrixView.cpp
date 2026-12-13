#include "gui/ModMatrixView.h"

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

    amountSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    amountSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 22);
    amountSlider.setRange (-1.0, 1.0, 0.01);
    amountSlider.setNumDecimalPlacesToDisplay (2);
    amountSlider.setDoubleClickReturnValue (true, 0.0);
    amountSlider.onValueChange = [this] { pushToMatrix(); };
    addAndMakeVisible (amountSlider);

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
    amountSlider.setValue (static_cast<double> (s.amount), juce::dontSendNotification);
    bipolarBtn.setToggleState (s.bipolar, juce::dontSendNotification);
    syncing = false;
    repaint();
}

void ModMatrixView::SlotRow::pushToMatrix()
{
    if (syncing)
        return;

    dsp::ModSlot s;
    s.enabled = enableBtn.getToggleState();
    const int srcId = std::max (0, srcBox.getSelectedId() - 1);
    const int dstId = std::max (0, dstBox.getSelectedId() - 1);
    s.source = static_cast<dsp::ModSource> (juce::jlimit (0, static_cast<int> (dsp::ModSource::count) - 1, srcId));
    s.dest = static_cast<dsp::ModDest> (juce::jlimit (0, static_cast<int> (dsp::ModDest::count) - 1, dstId));
    s.amount = static_cast<float> (amountSlider.getValue());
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
    b.removeFromLeft (28); // slot number
    enableBtn.setBounds (b.removeFromLeft (28));
    b.removeFromLeft (6);
    srcBox.setBounds (b.removeFromLeft (130));
    b.removeFromLeft (18); // arrow glyph
    dstBox.setBounds (b.removeFromLeft (175));
    b.removeFromLeft (8);

    clearBtn.setBounds (b.removeFromRight (28));
    b.removeFromRight (6);
    meterRect = b.removeFromRight (68).reduced (0, 6).toFloat();
    b.removeFromRight (8);
    bipolarBtn.setBounds (b.removeFromRight (40));
    b.removeFromRight (8);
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

    // Slot index
    g.setFont (theme::monoFont (10.5f, true));
    g.setColour (active ? theme::cyan : theme::textSecondary);
    g.drawText (juce::String (index + 1).paddedLeft ('0', 2), 8, 0, 24, getHeight(), juce::Justification::centredLeft);

    // Arrow between source and destination
    g.setColour (active ? theme::lime : theme::textSecondary.withAlpha (0.5f));
    g.drawText ("->", srcBox.getRight(), 0, 18, getHeight(), juce::Justification::centred);

    // Live modulation activity bar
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
ModMatrixView::ModMatrixView (dsp::ModMatrix& modMatrix)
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
                matrix.setSlot (i, { dsp::ModSource::lfo1, dsp::ModDest::filter1Cutoff, 0.35f, false, true });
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
    const std::array<BadgeSpec, 15> specs { { { dsp::ModSource::env1, "ENV 1", theme::cyan },
                                              { dsp::ModSource::env2, "ENV 2", theme::lime },
                                              { dsp::ModSource::env3, "ENV 3", theme::violet },
                                              { dsp::ModSource::lfo1, "LFO 1", theme::lime },
                                              { dsp::ModSource::lfo2, "LFO 2", theme::cyan },
                                              { dsp::ModSource::lfo3, "LFO 3", theme::violet },
                                              { dsp::ModSource::lfo4, "LFO 4", theme::amber },
                                              { dsp::ModSource::macro1, "MACRO 1", theme::cyan },
                                              { dsp::ModSource::macro2, "MACRO 2", theme::lime },
                                              { dsp::ModSource::macro3, "MACRO 3", theme::violet },
                                              { dsp::ModSource::macro4, "MACRO 4", theme::coral },
                                              { dsp::ModSource::velocity, "VELOCITY", theme::amber },
                                              { dsp::ModSource::modWheel, "MOD WHEEL", theme::cyan },
                                              { dsp::ModSource::keytrack, "KEYTRACK", theme::violet },
                                              { dsp::ModSource::chaos, "CHAOS", theme::coral } } };

    for (const auto& sp : specs)
    {
        auto b = std::make_unique<ModSourceBadge> (sp.src, sp.label, sp.col);
        addAndMakeVisible (*b);
        sourceBadges.push_back (std::move (b));
        badgeSources.push_back (sp.src);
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
    auto right = area.removeFromRight (224);
    area.removeFromRight (10);

    leftCard = area.toFloat();
    rightCard = right.toFloat();

    auto innerLeft = area.reduced (12, 10);
    auto hdr = innerLeft.removeFromTop (28);
    clearAllBtn.setBounds (hdr.removeFromRight (88));
    hdr.removeFromRight (6);
    addBtn.setBounds (hdr.removeFromRight (92));

    innerLeft.removeFromTop (8);
    viewport.setBounds (innerLeft);

    constexpr int rowH = 34;
    const int contentW = std::max (540, innerLeft.getWidth() - 14);
    rowsContainer.setSize (contentW, dsp::kMaxModSlots * rowH);
    for (int i = 0; i < dsp::kMaxModSlots; ++i)
        rows[static_cast<std::size_t> (i)]->setBounds (0, i * rowH, contentW, rowH);

    auto innerRight = right.reduced (12, 10);
    innerRight.removeFromTop (36);
    const int badgeH = 26;
    const int gap = 6;
    for (auto& badge : sourceBadges)
    {
        if (innerRight.getHeight() >= badgeH)
        {
            badge->setBounds (innerRight.removeFromTop (badgeH));
            innerRight.removeFromTop (gap);
        }
    }
}

void ModMatrixView::paint (juce::Graphics& g)
{
    theme::drawCard (g, leftCard, theme::radius, theme::cyan);
    theme::drawCard (g, rightCard, theme::radius, theme::lime);

    auto lh = leftCard.toNearestInt().reduced (12, 10).removeFromTop (28);
    g.setFont (theme::semiBoldFont (13.0f));
    g.setColour (theme::cyan);
    g.drawText ("MODULATION MATRIX (32 SLOTS)", lh.removeFromLeft (280), juce::Justification::centredLeft);

    auto rh = rightCard.toNearestInt().reduced (12, 10).removeFromTop (28);
    g.setFont (theme::semiBoldFont (12.5f));
    g.setColour (theme::lime);
    g.drawText ("LIVE MOD SOURCES", rh, juce::Justification::centredLeft);
}
} // namespace subforge
