#include "gui/FxRackView.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
namespace
{
juce::String fmtPct (float v)
{
    return juce::String (juce::roundToInt (v * 100.0f)) + "%";
}
juce::String fmtDb (float v)
{
    return (v >= 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
}
juce::String fmtHz (float v)
{
    if (v < 1.0f)
        return "OFF";
    if (v >= 1000.0f)
        return juce::String (v * 0.001f, 2) + " kHz";
    return juce::String (juce::roundToInt (v)) + " Hz";
}
juce::String fmtRate (float v)
{
    return juce::String (v, 2) + " Hz";
}
juce::String fmtMs (float v)
{
    return juce::String (juce::roundToInt (v * 1000.0f)) + " ms";
}

std::size_t slotIdx (dsp::FxSlotId id)
{
    return static_cast<std::size_t> (id);
}

juce::Colour accentFor (dsp::FxSlotId id)
{
    switch (id)
    {
        case dsp::FxSlotId::distortion:
            return theme::coral;
        case dsp::FxSlotId::ott:
            return theme::lime;
        case dsp::FxSlotId::hyperDimension:
            return theme::cyan;
        case dsp::FxSlotId::flanger:
            return theme::amber;
        case dsp::FxSlotId::phaser:
            return theme::violet;
        case dsp::FxSlotId::delay:
            return theme::cyan;
        case dsp::FxSlotId::reverb:
            return theme::violet;
        case dsp::FxSlotId::eq:
            return theme::lime;
        case dsp::FxSlotId::fxFilter:
            return theme::amber;
        case dsp::FxSlotId::trueChorus:
            return theme::cyanBright;
        case dsp::FxSlotId::count:
            break;
    }
    return theme::cyan;
}
} // namespace

ModKnob* FxRackView::addKnob (Slot& slot, const juce::String& id, const juce::String& label, juce::Colour col,
                              bool bipolar, std::function<juce::String (float)> fmt)
{
    auto k = std::make_unique<ModKnob> (state, engine.getModMatrix(), id, label, col, bipolar, std::move (fmt));
    addAndMakeVisible (*k);
    auto* raw = k.get();
    slot.knobs.push_back (raw);
    allKnobs.push_back (raw);
    ownedKnobs.push_back (std::move (k));
    return raw;
}

void FxRackView::addCombo (juce::ComboBox& box,
                           std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att,
                           const juce::String& id, const juce::StringArray& items)
{
    box.addItemList (items, 1);
    addAndMakeVisible (box);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, box);
}

void FxRackView::addToggle (juce::ToggleButton& btn,
                            std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& att,
                            const juce::String& id)
{
    addAndMakeVisible (btn);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, btn);
}

FxRackView::FxRackView (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& synthEngine)
    : state (apvts)
    , engine (synthEngine)
{
    shownOrder = engine.getFxOrder();

    using Id = dsp::FxSlotId;
    auto slotOf = [this] (Id id) -> Slot& { return slots[slotIdx (id)]; };

    const std::array<const char*, dsp::kNumFxSlots> powerIds { "fx_distOn",      "fx_ottOn",    "fx_chorusOn",
                                                               "fx_flangerOn",   "fx_phaserOn", "fx_delayOn",
                                                               "fx_reverbOn",    "fx_eqOn",     "fxFlt_on",
                                                               "fx_trueChorusOn" };
    for (int i = 0; i < dsp::kNumFxSlots; ++i)
    {
        auto& s = slots[static_cast<std::size_t> (i)];
        addToggle (s.power, s.powerAtt, powerIds[static_cast<std::size_t> (i)]);

        auto move = [this, i] (int delta)
        {
            for (int pos = 0; pos < dsp::kNumFxSlots; ++pos)
                if (static_cast<int> (shownOrder[static_cast<std::size_t> (pos)]) == i)
                {
                    moveSlot (pos, delta);
                    break;
                }
        };
        s.moveLeft.onClick = [move] { move (-1); };
        s.moveRight.onClick = [move] { move (+1); };
        s.moveLeft.setTooltip ("Move earlier in the FX chain");
        s.moveRight.setTooltip ("Move later in the FX chain");
        addAndMakeVisible (s.moveLeft);
        addAndMakeVisible (s.moveRight);
    }

    // 1. Distortion
    addCombo (distModeBox, distModeAtt, "fx_distMode", dsp::distModeNames());
    addToggle (distPreBtn, distPreAtt, "fx_distPreFlt");
    addKnob (slotOf (Id::distortion), "fx_distDrive", "DRIVE", theme::coral, false, fmtPct);
    addKnob (slotOf (Id::distortion), "fx_distTone", "TONE", theme::coral, false, fmtPct);
    addKnob (slotOf (Id::distortion), "fx_distQ", "Q", theme::amber, false, fmtPct);
    addKnob (slotOf (Id::distortion), "fx_distMix", "MIX", theme::coral, false, fmtPct);

    // 2. Compressor / Multiband OTT
    addToggle (compMbBtn, compMbAtt, "fx_compMb");
    compMbBtn.setTooltip ("Multiband OTT (on) vs Single-Band Studio Compressor (off)");
    addKnob (slotOf (Id::ott), "fx_ottDepth", "MIX", theme::lime, false, fmtPct);
    addKnob (slotOf (Id::ott), "fx_ottTime", "TIME", theme::lime, false, fmtPct);
    addKnob (slotOf (Id::ott), "fx_compThresh", "THR", theme::amber, false, fmtDb);
    addKnob (slotOf (Id::ott), "fx_compRatio", "RAT", theme::cyan, false,
             [] (float v) { return juce::String (v, 1) + ":1"; });
    addKnob (slotOf (Id::ott), "fx_compGain", "GAIN", theme::lime, true, fmtDb);
    addKnob (slotOf (Id::ott), "fx_ottLow", "LOW", theme::lime, true, fmtDb);
    addKnob (slotOf (Id::ott), "fx_ottMid", "MID", theme::amber, true, fmtDb);
    addKnob (slotOf (Id::ott), "fx_ottHigh", "HIGH", theme::cyan, true, fmtDb);

    // 3. Hyper / Dimension
    addKnob (slotOf (Id::hyperDimension), "fx_chorusRate", "RATE", theme::cyan, false, fmtRate);
    addKnob (slotOf (Id::hyperDimension), "fx_chorusDepth", "DETUNE", theme::cyan, false, fmtPct);
    addKnob (slotOf (Id::hyperDimension), "fx_chorusMix", "HYPER", theme::cyan, false, fmtPct);
    addKnob (slotOf (Id::hyperDimension), "fx_dimSize", "DIM SZ", theme::violet, false, fmtPct);
    addKnob (slotOf (Id::hyperDimension), "fx_dimMix", "DIM", theme::violet, false, fmtPct);

    // 4. Dedicated Serum Stereo Chorus
    addKnob (slotOf (Id::trueChorus), "fx_trueChorusRate", "RATE", theme::cyanBright, false, fmtRate);
    addKnob (slotOf (Id::trueChorus), "fx_trueChorusD1", "DLY 1", theme::cyanBright, false,
             [] (float v) { return juce::String (v, 1) + "ms"; });
    addKnob (slotOf (Id::trueChorus), "fx_trueChorusD2", "DLY 2", theme::cyanBright, false,
             [] (float v) { return juce::String (v, 1) + "ms"; });
    addKnob (slotOf (Id::trueChorus), "fx_trueChorusDepth", "DEPTH", theme::cyanBright, false, fmtPct);
    addKnob (slotOf (Id::trueChorus), "fx_trueChorusFb", "FEED", theme::cyan, false, fmtPct);
    addKnob (slotOf (Id::trueChorus), "fx_trueChorusLpf", "LPF", theme::lime, false, fmtHz);
    addKnob (slotOf (Id::trueChorus), "fx_trueChorusMix", "MIX", theme::cyanBright, false, fmtPct);

    // 5. Flanger
    addKnob (slotOf (Id::flanger), "fx_flangerRate", "RATE", theme::amber, false, fmtRate);
    addKnob (slotOf (Id::flanger), "fx_flangerDepth", "DEPTH", theme::amber, false, fmtPct);
    addKnob (slotOf (Id::flanger), "fx_flangerFb", "FEEDBK", theme::amber, false, fmtPct);
    addKnob (slotOf (Id::flanger), "fx_flangerPhase", "PHASE", theme::amber, false, fmtPct);
    addKnob (slotOf (Id::flanger), "fx_flangerMix", "MIX", theme::amber, false, fmtPct);

    // 6. Phaser
    addKnob (slotOf (Id::phaser), "fx_phaserRate", "RATE", theme::violet, false, fmtRate);
    addKnob (slotOf (Id::phaser), "fx_phaserDepth", "DEPTH", theme::violet, false, fmtPct);
    addKnob (slotOf (Id::phaser), "fx_phaserFb", "FEEDBK", theme::violet, false, fmtPct);
    addKnob (slotOf (Id::phaser), "fx_phaserMix", "MIX", theme::violet, false, fmtPct);

    // 7. Delay
    addCombo (delayModeBox, delayModeAtt, "fx_delayMode", dsp::delayModeNames());
    addCombo (delaySyncLBox, delaySyncLAtt, "fx_delaySyncL", dsp::lfoSyncNames());
    addCombo (delaySyncRBox, delaySyncRAtt, "fx_delaySyncR", dsp::lfoSyncNames());
    addKnob (slotOf (Id::delay), "fx_delayFb", "FEEDBK", theme::cyan, false, fmtPct);
    addKnob (slotOf (Id::delay), "fx_delayFilter", "FILTER", theme::cyan, false, fmtPct);
    addKnob (slotOf (Id::delay), "fx_delayMix", "MIX", theme::cyan, false, fmtPct);

    // 8. Reverb (Plate / Hall + Spin)
    addToggle (reverbHallBtn, reverbHallAtt, "fx_reverbHall");
    reverbHallBtn.setTooltip ("Hall (on) vs Plate (off)");
    addKnob (slotOf (Id::reverb), "fx_reverbSize", "SIZE", theme::violet, false, fmtPct);
    addKnob (slotOf (Id::reverb), "fx_reverbDecay", "DECAY", theme::violet, false, fmtPct);
    addKnob (slotOf (Id::reverb), "fx_reverbPreDelay", "PRE", theme::violet, false, fmtMs);
    addKnob (slotOf (Id::reverb), "fx_reverbDamp", "DAMP", theme::violet, false, fmtPct);
    addKnob (slotOf (Id::reverb), "fx_reverbLowCut", "LO CUT", theme::cyan, false, fmtHz);
    addKnob (slotOf (Id::reverb), "fx_reverbSpin", "SPIN", theme::cyan, false, fmtPct);
    addKnob (slotOf (Id::reverb), "fx_reverbSpinDepth", "SPN DP", theme::cyan, false, fmtPct);
    addKnob (slotOf (Id::reverb), "fx_reverbMix", "MIX", theme::violet, false, fmtPct);

    // 9. Parametric EQ + Mono Maker + Limiter
    addToggle (limiterBtn, limiterAtt, "fx_limiterOn");
    addCombo (eqLowModeBox, eqLowModeAtt, "fx_eqLowMode", dsp::eqLowModeNames());
    addCombo (eqHighModeBox, eqHighModeAtt, "fx_eqHighMode", dsp::eqHighModeNames());
    addKnob (slotOf (Id::eq), "fx_eqLowFreq", "LO HZ", theme::lime, false, fmtHz);
    addKnob (slotOf (Id::eq), "fx_eqLow", "LOW", theme::lime, true, fmtDb);
    addKnob (slotOf (Id::eq), "fx_eqMidFreq", "MID HZ", theme::cyan, false, fmtHz);
    addKnob (slotOf (Id::eq), "fx_eqMid", "MID", theme::cyan, true, fmtDb);
    addKnob (slotOf (Id::eq), "fx_eqHighFreq", "HI HZ", theme::cyan, false, fmtHz);
    addKnob (slotOf (Id::eq), "fx_eqHigh", "HIGH", theme::cyan, true, fmtDb);
    addKnob (slotOf (Id::eq), "fx_monoBelow", "MONO<", theme::lime, false, fmtHz);

    // 10. FX Filter
    addCombo (fxFilterTypeBox, fxFilterTypeAtt, "fxFlt_type", dsp::filterTypeNames());
    addKnob (slotOf (Id::fxFilter), "fxFlt_cutoff", "CUTOFF", theme::amber, false, fmtHz);
    addKnob (slotOf (Id::fxFilter), "fxFlt_res", "RES", theme::amber, false, fmtPct);
    addKnob (slotOf (Id::fxFilter), "fxFlt_drive", "DRIVE", theme::coral, false, fmtPct);
    addKnob (slotOf (Id::fxFilter), "fxFlt_morph", "MORPH", theme::lime, false, fmtPct);
    addKnob (slotOf (Id::fxFilter), "fxFlt_mix", "MIX", theme::amber, false, fmtPct);
}

void FxRackView::moveSlot (int fromPos, int delta)
{
    const int toPos = fromPos + delta;
    if (! juce::isPositiveAndBelow (toPos, dsp::kNumFxSlots))
        return;
    std::swap (shownOrder[static_cast<std::size_t> (fromPos)], shownOrder[static_cast<std::size_t> (toPos)]);
    engine.setFxOrder (shownOrder);
    resized();
    repaint();
}

void FxRackView::refreshTelemetry() noexcept
{
    const auto current = engine.getFxOrder();
    if (current != shownOrder)
    {
        shownOrder = current;
        resized();
        repaint();
    }

    for (auto* k : allKnobs)
        k->refreshTelemetry();

    bool changed = false;
    for (int b = 0; b < 3; ++b)
    {
        const auto u = static_cast<std::size_t> (b);
        const float target = engine.getFxRack().getOttBandLevel (b);
        const float next = ottLevels[u] + 0.35f * (target - ottLevels[u]);
        if (std::abs (next - ottLevels[u]) > 0.004f)
        {
            ottLevels[u] = next;
            changed = true;
        }
    }
    if (changed)
        repaint (ottMeterRect.toNearestInt().expanded (4));
}

void FxRackView::layoutSlot (dsp::FxSlotId id, juce::Rectangle<int> card)
{
    using Id = dsp::FxSlotId;
    auto& s = slots[slotIdx (id)];
    auto c = card.reduced (9, 8);

    auto hdr = c.removeFromTop (22);
    s.moveRight.setBounds (hdr.removeFromRight (20));
    hdr.removeFromRight (2);
    s.moveLeft.setBounds (hdr.removeFromRight (20));
    hdr.removeFromRight (4);
    s.power.setBounds (hdr.removeFromRight (38));
    if (id == Id::eq)
    {
        hdr.removeFromRight (3);
        limiterBtn.setBounds (hdr.removeFromRight (38));
    }
    else if (id == Id::distortion)
    {
        hdr.removeFromRight (3);
        distPreBtn.setBounds (hdr.removeFromRight (40));
    }
    else if (id == Id::ott)
    {
        hdr.removeFromRight (3);
        compMbBtn.setBounds (hdr.removeFromRight (36));
    }
    else if (id == Id::reverb)
    {
        hdr.removeFromRight (3);
        reverbHallBtn.setBounds (hdr.removeFromRight (44));
    }

    c.removeFromTop (5);

    if (id == Id::distortion)
    {
        distModeBox.setBounds (c.removeFromTop (24));
        c.removeFromTop (5);
    }
    else if (id == Id::delay)
    {
        delayModeBox.setBounds (c.removeFromTop (22));
        c.removeFromTop (4);
        auto syncRow = c.removeFromTop (22);
        const int hw = syncRow.getWidth() / 2;
        delaySyncLBox.setBounds (syncRow.removeFromLeft (hw).withTrimmedRight (2));
        delaySyncRBox.setBounds (syncRow.withTrimmedLeft (2));
        c.removeFromTop (4);
    }
    else if (id == Id::eq)
    {
        auto modeRow = c.removeFromTop (22);
        const int hw = modeRow.getWidth() / 2;
        eqLowModeBox.setBounds (modeRow.removeFromLeft (hw).withTrimmedRight (2));
        eqHighModeBox.setBounds (modeRow.withTrimmedLeft (2));
        c.removeFromTop (4);
    }
    else if (id == Id::fxFilter)
    {
        fxFilterTypeBox.setBounds (c.removeFromTop (24));
        c.removeFromTop (5);
    }
    else if (id == Id::ott)
    {
        ottMeterRect = c.removeFromTop (42).toFloat();
        c.removeFromTop (4);
    }

    if (s.knobs.empty())
        return;
    const int n = static_cast<int> (s.knobs.size());
    if (n <= 4)
    {
        const int kw = c.getWidth() / n;
        auto row = c.removeFromTop (std::min (c.getHeight(), 86));
        for (int i = 0; i < n; ++i)
            s.knobs[static_cast<std::size_t> (i)]->setBounds (i == n - 1 ? row : row.removeFromLeft (kw));
    }
    else
    {
        // Clean 2-row knob grid for dense modules (Compressor, Chorus, Reverb, EQ, Flanger, Hyper, FX Filter)
        const int topN = (n + 1) / 2;
        const int botN = n - topN;
        const int rowH = std::min (c.getHeight() / 2, 76);
        auto r1 = c.removeFromTop (rowH);
        const int kw1 = r1.getWidth() / topN;
        for (int i = 0; i < topN; ++i)
            s.knobs[static_cast<std::size_t> (i)]->setBounds (i == topN - 1 ? r1 : r1.removeFromLeft (kw1));
        auto r2 = c.removeFromTop (rowH);
        const int kw2 = r2.getWidth() / std::max (1, botN);
        for (int i = 0; i < botN; ++i)
            s.knobs[static_cast<std::size_t> (topN + i)]->setBounds (i == botN - 1 ? r2 : r2.removeFromLeft (kw2));
    }
}

void FxRackView::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    constexpr int gap = 7;
    constexpr int cols = 5;
    constexpr int rows = 2;
    const int cardW = (area.getWidth() - gap * (cols - 1)) / cols;
    const int cardH = (area.getHeight() - gap * (rows - 1)) / rows;

    for (int pos = 0; pos < dsp::kNumFxSlots; ++pos)
    {
        const int r = pos / cols;
        const int c = pos % cols;
        const auto rect =
            juce::Rectangle<int> (area.getX() + c * (cardW + gap), area.getY() + r * (cardH + gap), cardW, cardH);
        const auto id = shownOrder[static_cast<std::size_t> (pos)];
        slots[slotIdx (id)].rect = rect.toFloat();
        layoutSlot (id, rect);
    }
}

void FxRackView::paint (juce::Graphics& g)
{
    for (int pos = 0; pos < dsp::kNumFxSlots; ++pos)
    {
        const auto id = shownOrder[static_cast<std::size_t> (pos)];
        const auto& s = slots[slotIdx (id)];
        const auto accent = accentFor (id);
        theme::drawCard (g, s.rect, theme::radius, accent);

        auto hdr = s.rect.toNearestInt().reduced (9, 8).removeFromTop (22);
        g.setFont (theme::monoFont (10.0f, true));
        g.setColour (theme::textSecondary);
        g.drawText (juce::String (pos + 1).paddedLeft ('0', 2), hdr.removeFromLeft (18),
                    juce::Justification::centredLeft);
        g.setFont (theme::semiBoldFont (11.5f));
        g.setColour (accent);
        g.drawText (dsp::fxSlotName (id), hdr.removeFromLeft (112), juce::Justification::centredLeft);
    }

    if (ottMeterRect.getWidth() > 20.0f)
    {
        theme::drawWell (g, ottMeterRect, 6.0f);
        const std::array<juce::String, 3> bandNames { "LOW", "MID", "HIGH" };
        const std::array<juce::Colour, 3> bandCols { theme::lime, theme::amber, theme::cyan };
        auto inner = ottMeterRect.reduced (8.0f, 5.0f);
        const float rowH = inner.getHeight() / 3.0f;
        for (int b = 0; b < 3; ++b)
        {
            const auto u = static_cast<std::size_t> (b);
            auto row = juce::Rectangle<float> (inner.getX(), inner.getY() + static_cast<float> (b) * rowH,
                                               inner.getWidth(), rowH - 2.0f);
            auto lbl = row.removeFromLeft (36.0f);
            g.setFont (theme::monoFont (9.0f, true));
            g.setColour (bandCols[u]);
            g.drawText (bandNames[u], lbl.toNearestInt(), juce::Justification::centredLeft);

            auto track = row.reduced (0.0f, 2.0f);
            g.setColour (theme::bg2);
            g.fillRoundedRectangle (track, 2.5f);
            const float fillW = track.getWidth() * juce::jlimit (0.0f, 1.0f, ottLevels[u]);
            if (fillW > 1.5f)
            {
                g.setColour (bandCols[u].withAlpha (0.88f));
                g.fillRoundedRectangle (track.withWidth (fillW), 2.5f);
            }
        }
    }
}
} // namespace subforge
