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
} // namespace

FxRackView::FxRackView (juce::AudioProcessorValueTreeState& apvts, dsp::SynthEngine& synthEngine)
    : engine (synthEngine)
{
    auto& mod = engine.getModMatrix();

    distModeBox.addItemList (dsp::distModeNames(), 1);
    addAndMakeVisible (distModeBox);
    distModeAtt =
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "fx_distMode", distModeBox);

    auto setupBtn = [&] (juce::ToggleButton& b, const juce::String& id,
                         std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& att)
    {
        addAndMakeVisible (b);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id, b);
    };
    setupBtn (distOn, "fx_distOn", distOnAtt);
    setupBtn (ottOn, "fx_ottOn", ottOnAtt);
    setupBtn (chorusOn, "fx_chorusOn", chorusOnAtt);
    setupBtn (phaserOn, "fx_phaserOn", phaserOnAtt);
    setupBtn (eqOn, "fx_eqOn", eqOnAtt);
    setupBtn (limiterOn, "fx_limiterOn", limiterOnAtt);
    setupBtn (spaceOn, "fx_spaceOn", spaceOnAtt);

    auto makeKnob = [&] (const juce::String& id, const juce::String& label, juce::Colour col, bool bi,
                         std::function<juce::String (float)> fmt)
    {
        auto k = std::make_unique<ModKnob> (apvts, mod, id, label, col, bi, std::move (fmt));
        addAndMakeVisible (*k);
        allKnobs.push_back (k.get());
        return k;
    };

    // 1. Distortion
    distDrive = makeKnob ("fx_distDrive", "DRIVE", theme::coral, false, fmtPct);
    distTone = makeKnob ("fx_distTone", "TONE", theme::coral, false, fmtPct);
    distMix = makeKnob ("fx_distMix", "MIX", theme::coral, false, fmtPct);

    // 2. Multiband OTT
    ottDepth = makeKnob ("fx_ottDepth", "DEPTH", theme::lime, false, fmtPct);
    ottTime = makeKnob ("fx_ottTime", "TIME", theme::lime, false, fmtPct);
    ottLow = makeKnob ("fx_ottLow", "LOW", theme::lime, true, fmtDb);
    ottMid = makeKnob ("fx_ottMid", "MID", theme::amber, true, fmtDb);
    ottHigh = makeKnob ("fx_ottHigh", "HIGH", theme::cyan, true, fmtDb);

    // 3. Hyper Chorus
    chorusRate = makeKnob ("fx_chorusRate", "RATE", theme::cyan, false, fmtRate);
    chorusDepth = makeKnob ("fx_chorusDepth", "DEPTH", theme::cyan, false, fmtPct);
    chorusMix = makeKnob ("fx_chorusMix", "MIX", theme::cyan, false, fmtPct);

    // 4. 6-Stage Phaser
    phaserRate = makeKnob ("fx_phaserRate", "RATE", theme::violet, false, fmtRate);
    phaserDepth = makeKnob ("fx_phaserDepth", "DEPTH", theme::violet, false, fmtPct);
    phaserFb = makeKnob ("fx_phaserFb", "FEEDBK", theme::violet, false, fmtPct);
    phaserMix = makeKnob ("fx_phaserMix", "MIX", theme::violet, false, fmtPct);

    // 5. Bass EQ + Sub Mono Maker
    eqLow = makeKnob ("fx_eqLow", "LOW", theme::lime, true, fmtDb);
    eqMidFreq = makeKnob ("fx_eqMidFreq", "MID HZ", theme::cyan, false, fmtHz);
    eqMid = makeKnob ("fx_eqMid", "MID", theme::cyan, true, fmtDb);
    eqHigh = makeKnob ("fx_eqHigh", "HIGH", theme::cyan, true, fmtDb);
    monoBelow = makeKnob ("fx_monoBelow", "MONO <", theme::lime, false, fmtHz);

    // 6. High-Passed Space
    spaceSize = makeKnob ("fx_spaceSize", "SIZE", theme::cyan, false, fmtPct);
    spaceDecay = makeKnob ("fx_spaceDecay", "DECAY", theme::cyan, false, fmtPct);
    spaceMix = makeKnob ("fx_spaceMix", "MIX", theme::cyan, false, fmtPct);
}

void FxRackView::refreshTelemetry() noexcept
{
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

void FxRackView::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    constexpr int gap = 10;
    const int cardW = (area.getWidth() - gap * 2) / 3;
    const int cardH = (area.getHeight() - gap) / 2;

    for (int r = 0; r < 2; ++r)
    {
        for (int c = 0; c < 3; ++c)
        {
            const auto idx = static_cast<std::size_t> (r * 3 + c);
            cardRects[idx] =
                juce::Rectangle<int> (area.getX() + c * (cardW + gap), area.getY() + r * (cardH + gap), cardW, cardH)
                    .toFloat();
        }
    }

    auto layoutRow = [] (juce::Rectangle<int> row, std::initializer_list<ModKnob*> knobs)
    {
        const int n = static_cast<int> (knobs.size());
        if (n <= 0)
            return;
        const int w = row.getWidth() / n;
        for (auto* k : knobs)
            k->setBounds (row.removeFromLeft (w).reduced (2, 0));
    };

    // Card 0: Distortion
    {
        auto c = cardRects[0].toNearestInt().reduced (14, 12);
        auto hdr = c.removeFromTop (26);
        distOn.setBounds (hdr.removeFromRight (46));
        c.removeFromTop (10);
        distModeBox.setBounds (c.removeFromTop (28));
        c.removeFromTop (16);
        layoutRow (c.removeFromTop (96), { distDrive.get(), distTone.get(), distMix.get() });
    }

    // Card 1: Multiband OTT
    {
        auto c = cardRects[1].toNearestInt().reduced (14, 12);
        auto hdr = c.removeFromTop (26);
        ottOn.setBounds (hdr.removeFromRight (46));
        c.removeFromTop (8);
        ottMeterRect = c.removeFromTop (52).toFloat();
        c.removeFromTop (10);
        auto topKnobs = c.removeFromTop (82);
        layoutRow (topKnobs, { ottDepth.get(), ottTime.get() });
        c.removeFromTop (4);
        layoutRow (c.removeFromTop (82), { ottLow.get(), ottMid.get(), ottHigh.get() });
    }

    // Card 2: Hyper Chorus
    {
        auto c = cardRects[2].toNearestInt().reduced (14, 12);
        auto hdr = c.removeFromTop (26);
        chorusOn.setBounds (hdr.removeFromRight (46));
        c.removeFromTop (42);
        layoutRow (c.removeFromTop (96), { chorusRate.get(), chorusDepth.get(), chorusMix.get() });
    }

    // Card 3: 6-Stage Phaser
    {
        auto c = cardRects[3].toNearestInt().reduced (14, 12);
        auto hdr = c.removeFromTop (26);
        phaserOn.setBounds (hdr.removeFromRight (46));
        c.removeFromTop (38);
        layoutRow (c.removeFromTop (96), { phaserRate.get(), phaserDepth.get(), phaserFb.get(), phaserMix.get() });
    }

    // Card 4: Bass EQ + Sub Mono Maker + Limiter
    {
        auto c = cardRects[4].toNearestInt().reduced (14, 12);
        auto hdr = c.removeFromTop (26);
        eqOn.setBounds (hdr.removeFromRight (46));
        hdr.removeFromRight (6);
        limiterOn.setBounds (hdr.removeFromRight (52));
        c.removeFromTop (12);
        layoutRow (c.removeFromTop (86), { eqLow.get(), eqMidFreq.get(), eqMid.get() });
        c.removeFromTop (6);
        layoutRow (c.removeFromTop (86), { eqHigh.get(), monoBelow.get() });
    }

    // Card 5: High-Passed Space
    {
        auto c = cardRects[5].toNearestInt().reduced (14, 12);
        auto hdr = c.removeFromTop (26);
        spaceOn.setBounds (hdr.removeFromRight (46));
        c.removeFromTop (42);
        layoutRow (c.removeFromTop (96), { spaceSize.get(), spaceDecay.get(), spaceMix.get() });
    }
}

void FxRackView::paint (juce::Graphics& g)
{
    const std::array<juce::String, 6> titles { "01 // DISTORTION",     "02 // MULTIBAND OTT",  "03 // HYPER CHORUS",
                                               "04 // 6-STAGE PHASER", "05 // BASS EQ & MONO", "06 // HP SPACE" };
    const std::array<juce::String, 6> subtitles {
        "6-mode harmonic saturation & bitcrush",   "3-band upward/downward bass glue",
        "High-passed stereo dimension widening",   "Sweeping 6-pole analog phase notches",
        "Sub-safe mono maker (<120 Hz) + limiter", "High-passed bass room & slap tail"
    };
    const std::array<juce::Colour, 6> accents { theme::coral,  theme::lime, theme::cyan,
                                                theme::violet, theme::lime, theme::cyan };

    for (std::size_t i = 0; i < 6; ++i)
    {
        theme::drawCard (g, cardRects[i], theme::radius, accents[i]);
        auto hdr = cardRects[i].toNearestInt().reduced (14, 12);
        g.setFont (theme::semiBoldFont (12.5f));
        g.setColour (accents[i]);
        g.drawText (titles[i], hdr.removeFromTop (18), juce::Justification::centredLeft);
        g.setFont (theme::font (10.5f));
        g.setColour (theme::textSecondary);
        g.drawText (subtitles[i], cardRects[i].toNearestInt().reduced (14, 10).removeFromBottom (16),
                    juce::Justification::centredLeft);
    }

    // Live 3-Band OTT Meters
    if (ottMeterRect.getWidth() > 20.0f)
    {
        theme::drawWell (g, ottMeterRect, 6.0f);
        const std::array<juce::String, 3> bandNames { "LOW", "MID", "HIGH" };
        const std::array<juce::Colour, 3> bandCols { theme::lime, theme::amber, theme::cyan };
        auto inner = ottMeterRect.reduced (8.0f, 6.0f);
        const float rowH = inner.getHeight() / 3.0f;
        for (int b = 0; b < 3; ++b)
        {
            const auto u = static_cast<std::size_t> (b);
            auto row = juce::Rectangle<float> (inner.getX(), inner.getY() + static_cast<float> (b) * rowH,
                                               inner.getWidth(), rowH - 2.0f);
            auto lbl = row.removeFromLeft (36.0f);
            g.setFont (theme::monoFont (9.5f, true));
            g.setColour (bandCols[u]);
            g.drawText (bandNames[u], lbl.toNearestInt(), juce::Justification::centredLeft);

            auto track = row.reduced (0.0f, 3.0f);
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
