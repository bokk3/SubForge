#include "gui/WavetableView.h"

#include <algorithm>
#include <cmath>

namespace subforge
{
WavetableView::WavetableView (juce::AudioProcessorValueTreeState& apvts, const dsp::WavetableBank& bank,
                              const juce::String& oscPrefix, juce::Colour accentColour)
    : state (apvts)
    , wavetableBank (bank)
    , prefix (oscPrefix)
    , accent (accentColour)
    , tableParam (apvts.getRawParameterValue (oscPrefix + "_table"))
    , posParam (apvts.getRawParameterValue (oscPrefix + "_wtPos"))
    , warpModeParam (apvts.getRawParameterValue (oscPrefix + "_warpMode"))
    , warpParam (apvts.getRawParameterValue (oscPrefix + "_warp"))
    , specModeParam (apvts.getRawParameterValue (oscPrefix + "_specMode"))
    , specParam (apvts.getRawParameterValue (oscPrefix + "_spec"))
{
    setBufferedToImage (true);
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void WavetableView::setModulatedPos (float modOffset) noexcept
{
    const int tableIdx = tableParam != nullptr ? juce::roundToInt (tableParam->load (std::memory_order_relaxed)) : 0;
    const float basePos = posParam != nullptr ? posParam->load (std::memory_order_relaxed) : 0.0f;
    const int warpMode =
        warpModeParam != nullptr ? juce::roundToInt (warpModeParam->load (std::memory_order_relaxed)) : 0;
    const float warpAmt = warpParam != nullptr ? warpParam->load (std::memory_order_relaxed) : 0.0f;
    const int specMode =
        specModeParam != nullptr ? juce::roundToInt (specModeParam->load (std::memory_order_relaxed)) : 0;
    const float specAmt = specParam != nullptr ? specParam->load (std::memory_order_relaxed) : 0.0f;

    const bool changed = (tableIdx != lastTableIdx) || (warpMode != lastWarpMode) || (specMode != lastSpecMode) ||
                         (std::abs (basePos - lastBasePos) > 0.002f) || (std::abs (warpAmt - lastWarpAmt) > 0.002f) ||
                         (std::abs (specAmt - lastSpecAmt) > 0.002f) || (std::abs (modOffset - liveModPos) > 0.004f);

    if (changed)
    {
        lastTableIdx = tableIdx;
        lastBasePos = basePos;
        lastWarpMode = warpMode;
        lastWarpAmt = warpAmt;
        lastSpecMode = specMode;
        lastSpecAmt = specAmt;
        liveModPos = modOffset;
        repaint();
    }
}

void WavetableView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    theme::drawWell (g, bounds, 7.0f);

    const auto tableIdx = tableParam != nullptr ? juce::roundToInt (tableParam->load (std::memory_order_relaxed)) : 0;
    const auto wt = wavetableBank.getTable (tableIdx);
    if (wt == nullptr)
        return;

    const auto basePos = posParam != nullptr ? posParam->load (std::memory_order_relaxed) : 0.0f;
    const auto activePos = std::clamp (basePos + liveModPos, 0.0f, 1.0f);
    const auto warpMode = warpModeParam != nullptr
                              ? static_cast<dsp::WarpMode> (
                                    juce::jlimit (0, static_cast<int> (dsp::WarpMode::count) - 1,
                                                  juce::roundToInt (warpModeParam->load (std::memory_order_relaxed))))
                              : dsp::WarpMode::off;
    const auto warpAmt = warpParam != nullptr ? warpParam->load (std::memory_order_relaxed) : 0.0f;
    const auto specMode = specModeParam != nullptr
                              ? static_cast<dsp::SpectralMorph> (
                                    juce::jlimit (0, static_cast<int> (dsp::SpectralMorph::count) - 1,
                                                  juce::roundToInt (specModeParam->load (std::memory_order_relaxed))))
                              : dsp::SpectralMorph::off;
    const auto specAmt = specParam != nullptr ? specParam->load (std::memory_order_relaxed) : 0.0f;

    const auto inner = bounds.reduced (10.0f, 8.0f);

    // Subtle cyber grid floor inside the 3D viewport.
    g.setColour (theme::line.withAlpha (0.28f));
    for (int i = 1; i < 4; ++i)
    {
        const auto y = inner.getY() + inner.getHeight() * static_cast<float> (i) / 4.0f;
        g.drawHorizontalLine (juce::roundToInt (y), inner.getX(), inner.getRight());
    }

    // 3D perspective wireframe stack: 18 depth slices receding into the back-right!
    constexpr int numSlices = 18;
    constexpr int pts = 96;
    const auto activeSlice = juce::roundToInt (activePos * static_cast<float> (numSlices - 1));

    for (int s = numSlices - 1; s >= 0; --s)
    {
        const auto depth = static_cast<float> (s) / static_cast<float> (numSlices - 1); // 0 = front, 1 = back
        const auto framePos = depth;
        const auto isActive = (s == activeSlice);

        // Perspective projection: back slices shrink slightly and shift up & right.
        const auto scaleX = 1.0f - depth * 0.24f;
        const auto shiftX = depth * inner.getWidth() * 0.16f;
        const auto baseY = inner.getBottom() - 18.0f - depth * (inner.getHeight() - 40.0f);
        const auto ampH = (inner.getHeight() * 0.28f) * (1.0f - depth * 0.32f);
        const auto xStart = inner.getX() + shiftX;
        const auto width = inner.getWidth() * scaleX;

        juce::Path wave;
        juce::Path fill;
        for (int i = 0; i <= pts; ++i)
        {
            const auto ph = static_cast<float> (i) / static_cast<float> (pts);
            const auto warpedPh = dsp::WavetableOscillator::applyPhaseWarp (ph, warpMode, warpAmt);
            auto sample = dsp::WavetableOscillator::sampleSpectral (*wt, 0, framePos, warpedPh, specMode, specAmt);
            sample = dsp::WavetableOscillator::applyAmpWarp (sample, ph, warpMode, warpAmt);

            const auto px = xStart + ph * width;
            const auto py = baseY - sample * ampH;
            if (i == 0)
            {
                wave.startNewSubPath (px, py);
                fill.startNewSubPath (px, baseY);
                fill.lineTo (px, py);
            }
            else
            {
                wave.lineTo (px, py);
                fill.lineTo (px, py);
            }
        }
        fill.lineTo (xStart + width, baseY);
        fill.closeSubPath();

        if (isActive)
        {
            // Glowing front active slice with translucent plasma fill + double bloom stroke!
            juce::ColourGradient grad (accent.withAlpha (0.28f), xStart, baseY - ampH, accent.withAlpha (0.02f), xStart,
                                       baseY + ampH, false);
            g.setGradientFill (grad);
            g.fillPath (fill);

            g.setColour (accent.withAlpha (0.26f));
            g.strokePath (wave,
                          juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (accent.brighter (0.35f));
            g.strokePath (wave,
                          juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            const auto fade = 0.08f + (1.0f - depth) * 0.24f;
            const auto sliceCol = accent.interpolatedWith (theme::violet, depth * 0.45f).withAlpha (fade);
            g.setColour (sliceCol);
            g.strokePath (wave, juce::PathStrokeType (0.9f));
        }
    }

    // Subtle overlay readout badge in top-right (WT frame index + warp).
    const auto frameNum = juce::roundToInt (activePos * static_cast<float> (wt->numFrames - 1)) + 1;
    const auto badge = juce::String (frameNum) + "/" + juce::String (wt->numFrames);
    g.setColour (theme::textSecondary.withAlpha (0.8f));
    g.setFont (theme::monoFont (9.5f));
    g.drawText (badge, bounds.reduced (8.0f, 5.0f), juce::Justification::topRight, false);
}

void WavetableView::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    dragStart = e.position;
    dragStartPos = posParam != nullptr ? posParam->load (std::memory_order_relaxed) : 0.0f;
    dragStartWarp = warpParam != nullptr ? warpParam->load (std::memory_order_relaxed) : 0.0f;
    if (auto* p = state.getParameter (prefix + "_wtPos"))
        p->beginChangeGesture();
    if (auto* w = state.getParameter (prefix + "_warp"))
        w->beginChangeGesture();
}

void WavetableView::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    const auto dy = (dragStart.y - e.position.y) / std::max (40.0f, static_cast<float> (getHeight()));
    const auto dx = (e.position.x - dragStart.x) / std::max (60.0f, static_cast<float> (getWidth()));
    if (auto* p = state.getParameter (prefix + "_wtPos"))
        p->setValueNotifyingHost (std::clamp (dragStartPos + dy, 0.0f, 1.0f));
    if (auto* w = state.getParameter (prefix + "_warp"))
        if (std::abs (dx) > 0.02f)
            w->setValueNotifyingHost (std::clamp (dragStartWarp + dx, 0.0f, 1.0f));
    repaint();
}

void WavetableView::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;
    dragging = false;
    if (auto* p = state.getParameter (prefix + "_wtPos"))
        p->endChangeGesture();
    if (auto* w = state.getParameter (prefix + "_warp"))
        w->endChangeGesture();
}
} // namespace subforge
