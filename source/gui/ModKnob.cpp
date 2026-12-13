#include "gui/ModKnob.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace subforge
{
ModSourceBadge::ModSourceBadge (dsp::ModSource src, juce::String text, juce::Colour col)
    : source (src)
    , label (std::move (text))
    , colour (col)
{
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ModSourceBadge::setActivity (float level01) noexcept
{
    const auto clamped = std::clamp (level01, 0.0f, 1.0f);
    if (std::abs (clamped - activity) > 0.015f)
    {
        activity = clamped;
        repaint();
    }
}

void ModSourceBadge::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const auto hovered = isMouseOver();
    if (activity > 0.05f || hovered)
        theme::drawGlow (g, b.getCentre(), b.getWidth() * 0.48f, colour, hovered ? 0.30f : 0.22f * activity);

    g.setColour (theme::bg2.interpolatedWith (colour, 0.14f + 0.16f * activity));
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (colour.withAlpha (hovered ? 0.95f : 0.65f));
    g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.1f);

    // Drag grip dot on left
    g.setColour (colour);
    g.fillEllipse (b.getX() + 6.0f, b.getCentreY() - 2.5f, 5.0f, 5.0f);

    g.setColour (theme::textPrimary);
    g.setFont (theme::monoFont (9.5f, true));
    g.drawText (label, b.withTrimmedLeft (12.0f).withTrimmedRight (4.0f), juce::Justification::centred, false);
}

void ModSourceBadge::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 3)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        juce::Array<juce::var> desc { "subforge_mod", static_cast<int> (source) };
        container->startDragging (desc, this);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
ModKnob::ModKnob (juce::AudioProcessorValueTreeState& apvts, dsp::ModMatrix& modMatrix, const juce::String& id,
                  const juce::String& labelText, juce::Colour accentColour, bool bipolar,
                  std::function<juce::String (float)> formatter)
    : parameter (apvts.getParameter (id))
    , matrix (modMatrix)
    , paramId (id)
    , label (labelText)
    , accent (accentColour)
    , modDest (dsp::modDestForParamId (id))
    , isBipolar (bipolar)
    , formatFn (std::move (formatter))
{
    setRepaintsOnMouseActivity (true);
    if (parameter != nullptr)
    {
        attachment = std::make_unique<juce::ParameterAttachment> (*parameter,
                                                                  [this] (float rawVal)
                                                                  {
                                                                      currentRaw = rawVal;
                                                                      currentNorm = parameter->convertTo0to1 (rawVal);
                                                                      repaint();
                                                                  });
        attachment->sendInitialUpdate();
    }
}

void ModKnob::refreshTelemetry() noexcept
{
    if (modDest == dsp::ModDest::none)
        return;
    const auto live = matrix.getDestModulation (modDest);
    if (std::abs (live - shownModOffset) > 0.004f)
    {
        shownModOffset = live;
        repaint();
    }
}

void ModKnob::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto hovered = isMouseOver() || dragging;

    const auto topH = macroStyle ? 16.0f : 13.0f;
    const auto botH = macroStyle ? 15.0f : 13.0f;
    auto dialArea = b.withTrimmedTop (topH).withTrimmedBottom (botH);
    const auto d = std::max (14.0f, std::min (dialArea.getWidth(), dialArea.getHeight()) - 4.0f);
    const auto r = dialArea.withSizeKeepingCentre (d, d);
    const auto centre = r.getCentre();
    const auto radius = d * 0.5f;

    const auto start = std::numbers::pi_v<float> * 1.25f;
    const auto end = std::numbers::pi_v<float> * 2.75f;
    const auto span = end - start;

    // Label (top)
    g.setColour (hovered || dropHighlight ? theme::textPrimary : theme::textSecondary);
    g.setFont (macroStyle ? theme::semiBoldFont (11.5f) : theme::font (10.5f));
    g.drawFittedText (label, b.withHeight (topH).toNearestInt(), juce::Justification::centred, 1);

    // Drop highlight aura when dragging a mod source onto this knob!
    if (dropHighlight)
    {
        theme::drawGlow (g, centre, radius * 1.45f, theme::lime, 0.50f);
        g.setColour (theme::lime);
        g.drawEllipse (r.expanded (2.0f), 1.8f);
    }

    // Outer recessed track arc
    juce::Path back;
    back.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, start, end, true);
    g.setColour (theme::bg0);
    g.strokePath (back, juce::PathStrokeType (macroStyle ? 4.2f : 3.2f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
    g.setColour (theme::line.withAlpha (0.8f));
    g.strokePath (back, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Machined obsidian dial cap
    const auto capR = std::max (4.0f, radius - (macroStyle ? 6.0f : 4.2f));
    const auto cap = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (centre);
    juce::ColourGradient capGrad (hovered ? theme::bg2Hover : theme::bg2Top, centre.x, cap.getY(),
                                  theme::bg0.brighter (0.05f), centre.x, cap.getBottom(), false);
    g.setGradientFill (capGrad);
    g.fillEllipse (cap);
    g.setColour (hovered ? theme::lineBright : theme::line);
    g.drawEllipse (cap, 1.0f);

    // Primary parameter value arc with soft bloom
    const auto fromA = isBipolar ? (start + span * 0.5f) : start;
    const auto valA = start + currentNorm * span;
    if (std::abs (valA - fromA) > 0.005f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, std::min (fromA, valA), std::max (fromA, valA),
                           true);
        g.setColour (accent.withAlpha (hovered ? 0.30f : 0.18f));
        g.strokePath (arc, juce::PathStrokeType (macroStyle ? 7.5f : 5.6f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
        g.setColour (accent.brighter (hovered ? 0.12f : 0.0f));
        g.strokePath (arc, juce::PathStrokeType (macroStyle ? 3.5f : 2.6f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    // Live animated Acid-Lime modulation arc (Vital / Serum signature!)
    if (std::abs (shownModOffset) > 0.005f)
    {
        const auto modNorm = std::clamp (currentNorm + shownModOffset, 0.0f, 1.0f);
        const auto modA = start + modNorm * span;
        juce::Path modArc;
        modArc.addCentredArc (centre.x, centre.y, radius + 2.5f, radius + 2.5f, 0.0f, std::min (valA, modA),
                              std::max (valA, modA), true);
        g.setColour (theme::lime.withAlpha (0.28f));
        g.strokePath (modArc, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (theme::lime);
        g.strokePath (modArc, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Pointer indicator on cap
    const auto p0 = centre.getPointOnCircumference (capR * 0.22f, valA);
    const auto p1 = centre.getPointOnCircumference (std::max (2.0f, capR - 2.0f), valA);
    g.setColour (hovered ? theme::cyanBright : theme::textPrimary);
    g.drawLine ({ p0, p1 }, macroStyle ? 2.2f : 1.7f);

    // Tabular mono value readout (bottom)
    juce::String txt;
    if (formatFn != nullptr)
        txt = formatFn (currentRaw);
    else if (parameter != nullptr)
        txt = parameter->getCurrentValueAsText();

    g.setColour (hovered ? theme::textPrimary : theme::textPrimary.withAlpha (0.82f));
    g.setFont (theme::monoFont (macroStyle ? 10.5f : 9.5f, macroStyle));
    g.drawFittedText (txt, b.withTop (b.getBottom() - botH).toNearestInt(), juce::Justification::centred, 1);
}

void ModKnob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showContextMenu();
        return;
    }
    if (attachment == nullptr)
        return;
    dragging = true;
    dragStartNorm = currentNorm;
    dragStartY = e.position.y;
    attachment->beginGesture();
    repaint();
}

void ModKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging || attachment == nullptr || parameter == nullptr)
        return;
    const auto scale = e.mods.isShiftDown() ? 0.0018f : 0.0065f;
    const auto next = std::clamp (dragStartNorm + (dragStartY - e.position.y) * scale, 0.0f, 1.0f);
    attachment->setValueAsPartOfGesture (parameter->convertFrom0to1 (next));
}

void ModKnob::mouseUp (const juce::MouseEvent&)
{
    if (dragging && attachment != nullptr)
    {
        dragging = false;
        attachment->endGesture();
        repaint();
    }
}

void ModKnob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (attachment != nullptr && parameter != nullptr)
        attachment->setValueAsCompleteGesture (parameter->convertFrom0to1 (parameter->getDefaultValue()));
}

void ModKnob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (attachment == nullptr || parameter == nullptr)
        return;
    const auto step = (e.mods.isShiftDown() ? 0.008f : 0.03f) * (wheel.deltaY >= 0.0f ? 1.0f : -1.0f);
    const auto next = std::clamp (currentNorm + step, 0.0f, 1.0f);
    attachment->setValueAsCompleteGesture (parameter->convertFrom0to1 (next));
}

bool ModKnob::isInterestedInDragSource (const SourceDetails& details)
{
    if (modDest == dsp::ModDest::none)
        return false;
    const auto* arr = details.description.getArray();
    return arr != nullptr && arr->size() == 2 && (*arr)[0].toString() == "subforge_mod";
}

void ModKnob::itemDragEnter (const SourceDetails&)
{
    dropHighlight = true;
    repaint();
}

void ModKnob::itemDragExit (const SourceDetails&)
{
    dropHighlight = false;
    repaint();
}

void ModKnob::itemDropped (const SourceDetails& details)
{
    dropHighlight = false;
    const auto* arr = details.description.getArray();
    if (arr != nullptr && arr->size() == 2 && modDest != dsp::ModDest::none)
    {
        const auto src = static_cast<dsp::ModSource> (static_cast<int> ((*arr)[1]));
        matrix.addOrUpdateConnection (src, modDest, 0.45f, false);
    }
    repaint();
}

void ModKnob::showContextMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (label);
    menu.addItem ("Reset to default",
                  [this]
                  {
                      if (attachment != nullptr && parameter != nullptr)
                          attachment->setValueAsCompleteGesture (
                              parameter->convertFrom0to1 (parameter->getDefaultValue()));
                  });
    if (modDest != dsp::ModDest::none)
    {
        menu.addSeparator();
        juce::PopupMenu assign;
        for (int s = 1; s < static_cast<int> (dsp::ModSource::count); ++s)
        {
            const auto src = static_cast<dsp::ModSource> (s);
            assign.addItem (dsp::modSourceName (src) + " (+50%)",
                            [this, src] { matrix.addOrUpdateConnection (src, modDest, 0.50f, false); });
        }
        menu.addSubMenu ("Modulate from...", assign);
        menu.addItem ("Clear all modulations on " + label, [this] { matrix.clearDestination (modDest); });
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}
} // namespace subforge
