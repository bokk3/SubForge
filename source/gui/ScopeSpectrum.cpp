#include "gui/ScopeSpectrum.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace subforge
{
ScopeSpectrum::ScopeSpectrum (const dsp::SynthEngine& synthEngine)
    : engine (synthEngine)
{
    smoothedDb.fill (-90.0f);

    constexpr int N = dsp::kScopeSize;
    constexpr float twoPi = 2.0f * std::numbers::pi_v<float>;
    for (int i = 0; i < N; ++i)
        hannWindow[static_cast<std::size_t> (i)] =
            0.5f * (1.0f - std::cos (twoPi * static_cast<float> (i) / static_cast<float> (N - 1)));

    dualBtn.onClick = [this] { setDisplayMode (DisplayMode::dual); };
    scopeBtn.onClick = [this] { setDisplayMode (DisplayMode::scopeOnly); };
    specBtn.onClick = [this] { setDisplayMode (DisplayMode::spectrumOnly); };

    addAndMakeVisible (dualBtn);
    addAndMakeVisible (scopeBtn);
    addAndMakeVisible (specBtn);
    setDisplayMode (DisplayMode::dual);
}

void ScopeSpectrum::setDisplayMode (DisplayMode m)
{
    mode = m;
    dualBtn.setToggleState (mode == DisplayMode::dual, juce::dontSendNotification);
    scopeBtn.setToggleState (mode == DisplayMode::scopeOnly, juce::dontSendNotification);
    specBtn.setToggleState (mode == DisplayMode::spectrumOnly, juce::dontSendNotification);
    repaint();
}

void ScopeSpectrum::refresh()
{
    engine.copyScopeSamples (scopeSamples);

    float maxAbs = 0.0f;
    for (const float s : scopeSamples)
        maxAbs = std::max (maxAbs, std::abs (s));

    const float prevCorr = smoothedCorr;
    smoothedCorr += 0.22f * (engine.getCorrelation() - smoothedCorr);
    const bool corrChanged = std::abs (smoothedCorr - prevCorr) > 0.005f;

    if (maxAbs < 1.0e-5f && spectrumSettled && ! corrChanged)
        return;

    constexpr int N = dsp::kScopeSize;
    if (maxAbs < 1.0e-5f)
    {
        bool stillDecaying = false;
        for (float& db : smoothedDb)
        {
            db += 0.18f * (-90.0f - db);
            if (db > -89.5f)
                stillDecaying = true;
            else
                db = -90.0f;
        }
        spectrumSettled = ! stillDecaying;
        repaint();
        return;
    }

    spectrumSettled = false;

    // Window and compute 1024-pt real FFT
    for (int i = 0; i < N; ++i)
    {
        const auto u = static_cast<std::size_t> (i);
        fftWork[u] = scopeSamples[u] * hannWindow[u];
    }
    std::fill (fftWork.begin() + N, fftWork.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (fftWork.data());

    const float normScale = 2.0f / static_cast<float> (N);
    for (int bin = 0; bin < N / 2; ++bin)
    {
        const auto u = static_cast<std::size_t> (bin);
        const float mag = fftWork[u] * normScale;
        const float db = juce::jlimit (-90.0f, 6.0f, 20.0f * std::log10 (mag + 1.0e-5f));
        const float coeff = db > smoothedDb[u] ? 0.45f : 0.14f;
        smoothedDb[u] += coeff * (db - smoothedDb[u]);
    }
    repaint();
}

void ScopeSpectrum::resized()
{
    auto b = getLocalBounds().reduced (10, 8);
    auto top = b.removeFromTop (22);
    auto right = top.removeFromRight (166);
    specBtn.setBounds (right.removeFromRight (52));
    right.removeFromRight (4);
    scopeBtn.setBounds (right.removeFromRight (56));
    right.removeFromRight (4);
    dualBtn.setBounds (right.removeFromRight (50));

    b.removeFromTop (6);
    displayArea = b.toFloat();
}

void ScopeSpectrum::paint (juce::Graphics& g)
{
    theme::drawCard (g, getLocalBounds().toFloat(), theme::radius, theme::lime);

    // Card header title + live correlation badge
    auto header = getLocalBounds().reduced (10, 8).removeFromTop (22);
    g.setFont (theme::semiBoldFont (11.5f));
    g.setColour (theme::textPrimary);
    g.drawText ("LIVE ANALYZER", header.removeFromLeft (105), juce::Justification::centredLeft);

    // Stereo phase correlation mini-bar
    auto corrArea = header.removeFromLeft (120).reduced (4, 5).toFloat();
    if (corrArea.getWidth() > 40.0f)
    {
        g.setColour (theme::bg0);
        g.fillRoundedRectangle (corrArea, 3.0f);
        g.setColour (theme::line);
        g.drawRoundedRectangle (corrArea, 3.0f, 1.0f);
        const float midX = corrArea.getCentreX();
        const float cVal = juce::jlimit (-1.0f, 1.0f, smoothedCorr);
        const float fillW = std::abs (cVal) * (corrArea.getWidth() * 0.5f - 2.0f);
        const auto barCol = cVal >= 0.4f ? theme::lime : (cVal >= 0.0f ? theme::amber : theme::coral);
        g.setColour (barCol.withAlpha (0.85f));
        if (cVal >= 0.0f)
            g.fillRoundedRectangle (midX, corrArea.getY() + 2.0f, fillW, corrArea.getHeight() - 4.0f, 2.0f);
        else
            g.fillRoundedRectangle (midX - fillW, corrArea.getY() + 2.0f, fillW, corrArea.getHeight() - 4.0f, 2.0f);
    }

    theme::drawWell (g, displayArea, 7.0f);
    if (displayArea.getWidth() < 20.0f || displayArea.getHeight() < 20.0f)
        return;

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (displayArea.reduced (1.5f).toNearestInt());

    if (mode == DisplayMode::dual)
    {
        auto left = displayArea;
        auto right = left.removeFromRight (displayArea.getWidth() * 0.52f);
        paintScope (g, left.reduced (2.0f, 2.0f));
        g.setColour (theme::line);
        g.drawVerticalLine (juce::roundToInt (right.getX()), displayArea.getY() + 4.0f, displayArea.getBottom() - 4.0f);
        paintSpectrum (g, right.reduced (3.0f, 2.0f));
    }
    else if (mode == DisplayMode::scopeOnly)
    {
        paintScope (g, displayArea.reduced (2.0f, 2.0f));
    }
    else
    {
        paintSpectrum (g, displayArea.reduced (2.0f, 2.0f));
    }
}

void ScopeSpectrum::paintScope (juce::Graphics& g, juce::Rectangle<float> area) const
{
    const float midY = area.getCentreY();
    g.setColour (theme::line.withAlpha (0.45f));
    g.drawHorizontalLine (juce::roundToInt (midY), area.getX(), area.getRight());
    for (int i = 1; i < 4; ++i)
    {
        const float gx = area.getX() + area.getWidth() * static_cast<float> (i) * 0.25f;
        g.drawVerticalLine (juce::roundToInt (gx), area.getY(), area.getBottom());
    }

    // Find rising zero crossing in first half for rock-solid phase-locked waveform display
    constexpr int viewLen = 512;
    int start = 0;
    for (int i = 1; i < dsp::kScopeSize - viewLen; ++i)
    {
        const float prev = scopeSamples[static_cast<std::size_t> (i - 1)];
        const float curr = scopeSamples[static_cast<std::size_t> (i)];
        if (prev <= 0.0f && curr > 0.0f)
        {
            start = i;
            break;
        }
    }

    juce::Path trace;
    const float amp = area.getHeight() * 0.43f;
    for (int i = 0; i < viewLen; ++i)
    {
        const float x = area.getX() + area.getWidth() * static_cast<float> (i) / static_cast<float> (viewLen - 1);
        const float s = juce::jlimit (-1.15f, 1.15f, scopeSamples[static_cast<std::size_t> (start + i)]);
        const float y = midY - s * amp;
        if (i == 0)
            trace.startNewSubPath (x, y);
        else
            trace.lineTo (x, y);
    }

    g.setColour (theme::cyan.withAlpha (0.28f));
    g.strokePath (trace, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (theme::cyanBright);
    g.strokePath (trace, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setFont (theme::monoFont (9.0f));
    g.setColour (theme::textSecondary.withAlpha (0.7f));
    g.drawText ("SCOPE", area.toNearestInt().reduced (4, 2), juce::Justification::topLeft);
}

void ScopeSpectrum::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> area) const
{
    constexpr float logMin = 1.30103f; // 20 Hz
    constexpr float logMax = 4.30103f; // 20 kHz
    auto freqToX = [&] (float hz) noexcept
    {
        const float t = (std::log10 (juce::jlimit (20.0f, 20000.0f, hz)) - logMin) / (logMax - logMin);
        return area.getX() + t * area.getWidth();
    };

    // Highlight <120 Hz Sub Bass power zone
    const float subX = freqToX (120.0f);
    g.setColour (theme::lime.withAlpha (0.06f));
    g.fillRect (juce::Rectangle<float> (area.getX(), area.getY(), subX - area.getX(), area.getHeight()));

    // Grid lines
    g.setColour (theme::line.withAlpha (0.4f));
    for (float hz : { 60.0f, 120.0f, 300.0f, 1000.0f, 4000.0f, 10000.0f })
        g.drawVerticalLine (juce::roundToInt (freqToX (hz)), area.getY(), area.getBottom());

    juce::Path spec;
    const int numBins = dsp::kScopeSize / 2;
    const float binHz = static_cast<float> (currentSampleRate) / static_cast<float> (dsp::kScopeSize);
    constexpr int cols = 96;
    for (int i = 0; i <= cols; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (cols);
        const float hz = std::pow (10.0f, logMin + t * (logMax - logMin));
        const float exactBin = hz / std::max (1.0f, binHz);
        const int b0 = juce::jlimit (1, numBins - 2, static_cast<int> (exactBin));
        const float frac = exactBin - static_cast<float> (b0);
        const float db = smoothedDb[static_cast<std::size_t> (b0)] * (1.0f - frac) +
                         smoothedDb[static_cast<std::size_t> (b0 + 1)] * frac;
        const float norm = juce::jlimit (0.0f, 1.0f, (db + 78.0f) / 78.0f);
        const float x = area.getX() + t * area.getWidth();
        const float y = area.getBottom() - norm * (area.getHeight() - 6.0f) - 2.0f;
        if (i == 0)
            spec.startNewSubPath (x, y);
        else
            spec.lineTo (x, y);
    }

    juce::Path fill (spec);
    fill.lineTo (area.getRight(), area.getBottom());
    fill.lineTo (area.getX(), area.getBottom());
    fill.closeSubPath();

    juce::ColourGradient grad (theme::lime.withAlpha (0.34f), area.getX(), area.getY(), theme::cyan.withAlpha (0.04f),
                               area.getRight(), area.getBottom(), false);
    grad.addColour (0.28, theme::cyan.withAlpha (0.28f));
    g.setGradientFill (grad);
    g.fillPath (fill);

    g.setColour (theme::lime.withAlpha (0.85f));
    g.strokePath (spec, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setFont (theme::monoFont (9.0f));
    g.setColour (theme::lime.withAlpha (0.75f));
    g.drawText ("SUB <120Hz", area.toNearestInt().reduced (4, 2), juce::Justification::topLeft);
    g.setColour (theme::textSecondary.withAlpha (0.7f));
    g.drawText ("FFT", area.toNearestInt().reduced (4, 2), juce::Justification::topRight);
}
} // namespace subforge
