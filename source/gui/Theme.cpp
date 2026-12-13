#include "gui/Theme.h"

#include "SubForgeAssets.h"

#include <cmath>
#include <numbers>

namespace subforge::theme
{
juce::Typeface::Ptr uiTypeface (bool bold, bool semiBold)
{
    if (bold)
    {
        static const juce::Typeface::Ptr face =
            juce::Typeface::createSystemTypefaceFor (assets::InterBold_ttf, assets::InterBold_ttfSize);
        return face;
    }
    if (semiBold)
    {
        static const juce::Typeface::Ptr face =
            juce::Typeface::createSystemTypefaceFor (assets::InterSemiBold_ttf, assets::InterSemiBold_ttfSize);
        return face;
    }
    static const juce::Typeface::Ptr face =
        juce::Typeface::createSystemTypefaceFor (assets::InterRegular_ttf, assets::InterRegular_ttfSize);
    return face;
}

juce::Typeface::Ptr monoTypeface (bool semiBold)
{
    if (semiBold)
    {
        static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (
            assets::JetBrainsMonoSemiBold_ttf, assets::JetBrainsMonoSemiBold_ttfSize);
        return face;
    }
    static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (
        assets::JetBrainsMonoRegular_ttf, assets::JetBrainsMonoRegular_ttfSize);
    return face;
}

juce::FontOptions font (float size, bool bold)
{
    return juce::FontOptions (uiTypeface (bold, false)).withHeight (size);
}

juce::FontOptions semiBoldFont (float size)
{
    return juce::FontOptions (uiTypeface (false, true)).withHeight (size);
}

juce::FontOptions monoFont (float size, bool semiBold)
{
    return juce::FontOptions (monoTypeface (semiBold)).withHeight (size);
}

void drawCard (juce::Graphics& g, juce::Rectangle<float> bounds, float cornerRadius, juce::Colour accentRim)
{
    const auto r = bounds.reduced (0.5f);
    juce::ColourGradient fill (bg1Top, r.getX(), r.getY(), bg1, r.getX(), r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (r, cornerRadius);

    // Subtle top ambient sheen if accentRim is supplied.
    if (! accentRim.isTransparent())
    {
        juce::ColourGradient wash (accentRim.withAlpha (0.09f), r.getX(), r.getY(), accentRim.withAlpha (0.0f),
                                   r.getX(), r.getY() + 42.0f, false);
        g.setGradientFill (wash);
        g.fillRoundedRectangle (r.withHeight (std::min (42.0f, r.getHeight())), cornerRadius);
    }

    // Razor-thin 1 px glass top specular catch.
    g.setColour (specular);
    g.drawHorizontalLine (juce::roundToInt (r.getY() + 1.0f), r.getX() + cornerRadius * 0.7f,
                          r.getRight() - cornerRadius * 0.7f);

    g.setColour (accentRim.isTransparent() ? line : accentRim.withAlpha (0.72f));
    g.drawRoundedRectangle (r, cornerRadius, accentRim.isTransparent() ? 1.0f : 1.3f);
}

void drawWell (juce::Graphics& g, juce::Rectangle<float> bounds, float cornerRadius)
{
    const auto r = bounds.reduced (0.5f);
    juce::ColourGradient well (bg0.darker (0.25f), r.getX(), r.getY(), bg0.brighter (0.04f), r.getX(), r.getBottom(),
                               false);
    g.setGradientFill (well);
    g.fillRoundedRectangle (r, cornerRadius);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r.reduced (0.5f), std::max (1.0f, cornerRadius - 0.5f), 1.0f);
    g.setColour (line.withAlpha (0.75f));
    g.drawRoundedRectangle (r, cornerRadius, 1.0f);
}

void drawGlow (juce::Graphics& g, juce::Point<float> centre, float glowRadius, juce::Colour colour, float peakAlpha)
{
    if (glowRadius <= 0.5f || peakAlpha <= 0.001f)
        return;
    juce::ColourGradient glow (colour.withAlpha (peakAlpha), centre.x, centre.y, colour.withAlpha (0.0f),
                               centre.x + glowRadius, centre.y, true);
    glow.addColour (0.42, colour.withAlpha (peakAlpha * 0.35f));
    g.setGradientFill (glow);
    g.fillEllipse (centre.x - glowRadius, centre.y - glowRadius, glowRadius * 2.0f, glowRadius * 2.0f);
}

void drawSubForgeLogo (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const auto c = bounds.getCentre();
    const auto r = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    drawGlow (g, c, r * 1.65f, cyan, 0.32f);

    // Hexagonal cyber-obsidian emblem with Cyan->Lime gradient rim.
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const auto a = static_cast<float> (i) * (std::numbers::pi_v<float> / 3.0f) - std::numbers::pi_v<float> * 0.5f;
        const auto pt = c.getPointOnCircumference (r - 1.0f, a);
        if (i == 0)
            hex.startNewSubPath (pt);
        else
            hex.lineTo (pt);
    }
    hex.closeSubPath();

    juce::ColourGradient fill (bg2Top, bounds.getX(), bounds.getY(), bg0, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (hex);

    juce::ColourGradient rim (cyanBright, bounds.getX(), bounds.getY(), lime, bounds.getRight(), bounds.getBottom(),
                              false);
    g.setGradientFill (rim);
    g.strokePath (hex, juce::PathStrokeType (1.7f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));

    // Stylized seismic sub-wave pulse inside the hexagon.
    juce::Path wave;
    wave.startNewSubPath (c.x - r * 0.56f, c.y);
    wave.lineTo (c.x - r * 0.28f, c.y);
    wave.lineTo (c.x - r * 0.12f, c.y - r * 0.42f);
    wave.lineTo (c.x + r * 0.14f, c.y + r * 0.44f);
    wave.lineTo (c.x + r * 0.30f, c.y);
    wave.lineTo (c.x + r * 0.56f, c.y);
    g.setColour (cyanBright);
    g.strokePath (wave, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace subforge::theme
