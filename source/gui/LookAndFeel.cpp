#include "gui/LookAndFeel.h"

#include "gui/Theme.h"

namespace subforge
{
SubForgeLookAndFeel::SubForgeLookAndFeel()
{
    using namespace theme;
    setColourScheme ({ bg0, bg1, bg2, line, textPrimary, bg2, textPrimary, cyan, textPrimary });

    setColour (juce::ResizableWindow::backgroundColourId, bg0);
    setColour (juce::TextButton::buttonColourId, bg2);
    setColour (juce::TextButton::buttonOnColourId, cyan);
    setColour (juce::TextButton::textColourOffId, textPrimary);
    setColour (juce::TextButton::textColourOnId, onAccent);
    setColour (juce::ToggleButton::textColourId, textPrimary);
    setColour (juce::ComboBox::backgroundColourId, bg2);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::textColourId, textPrimary);
    setColour (juce::ComboBox::arrowColourId, cyan);
    setColour (juce::PopupMenu::backgroundColourId, bg1);
    setColour (juce::PopupMenu::textColourId, textPrimary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cyan.withAlpha (0.20f));
    setColour (juce::PopupMenu::highlightedTextColourId, cyanBright);
    setColour (juce::PopupMenu::headerTextColourId, textSecondary);
    setColour (juce::Label::textColourId, textPrimary);
    setColour (juce::TextEditor::backgroundColourId, bg0);
    setColour (juce::TextEditor::textColourId, textPrimary);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, cyan);
}

juce::Typeface::Ptr SubForgeLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName().containsIgnoreCase ("JetBrains"))
        return theme::monoTypeface (f.isBold());
    return theme::uiTypeface (f.isBold(), false);
}

void SubForgeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& background,
                                                bool highlighted, bool down)
{
    const auto b = button.getLocalBounds().toFloat().reduced (0.5f);
    const auto on = button.getToggleState();
    const auto enabled = button.isEnabled();
    const auto r = theme::controlRadius;

    juce::Path shape;
    shape.addRoundedRectangle (b.getX(), b.getY(), b.getWidth(), b.getHeight(), r, r,
                               ! (button.isConnectedOnLeft() || button.isConnectedOnTop()),
                               ! (button.isConnectedOnRight() || button.isConnectedOnTop()),
                               ! (button.isConnectedOnLeft() || button.isConnectedOnBottom()),
                               ! (button.isConnectedOnRight() || button.isConnectedOnBottom()));

    auto base = on ? button.findColour (juce::TextButton::buttonOnColourId) : background;
    if (! enabled)
        base = base.withMultipliedAlpha (0.4f);
    else if (down)
        base = base.brighter (0.14f);
    else if (highlighted)
        base = on ? base.brighter (0.10f) : theme::bg2Hover;

    juce::ColourGradient grad (base.brighter (0.10f), b.getX(), b.getY(), base.darker (0.10f), b.getX(), b.getBottom(),
                               false);
    g.setGradientFill (grad);
    g.fillPath (shape);

    if (enabled && b.getWidth() > 14.0f)
    {
        g.setColour (on ? juce::Colours::white.withAlpha (0.30f) : theme::specular);
        g.drawHorizontalLine (juce::roundToInt (b.getY() + 1.0f), b.getX() + 3.0f, b.getRight() - 3.0f);
    }

    g.setColour (on ? base.brighter (0.28f) : (highlighted && enabled ? theme::lineBright : theme::line));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
}

juce::Font SubForgeLookAndFeel::getTextButtonFont (juce::TextButton& button, int buttonHeight)
{
    const auto sz = std::min (theme::textBody, static_cast<float> (buttonHeight) * 0.56f);
    return juce::Font (button.getToggleState() ? theme::semiBoldFont (sz) : theme::font (sz));
}

void SubForgeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool)
{
    const auto box =
        juce::Rectangle<float> (2.0f, (static_cast<float> (button.getHeight()) - 14.0f) * 0.5f, 14.0f, 14.0f);
    const auto on = button.getToggleState();
    if (on)
    {
        theme::drawGlow (g, box.getCentre(), 10.0f, theme::lime, 0.35f);
        g.setColour (theme::lime);
        g.fillRoundedRectangle (box, 3.5f);
        juce::Path tick;
        tick.startNewSubPath (box.getX() + 3.0f, box.getCentreY());
        tick.lineTo (box.getX() + 6.0f, box.getBottom() - 3.5f);
        tick.lineTo (box.getRight() - 3.0f, box.getY() + 3.5f);
        g.setColour (theme::onAccent);
        g.strokePath (tick, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        g.setColour (highlighted ? theme::bg2Hover : theme::bg0);
        g.fillRoundedRectangle (box, 3.5f);
        g.setColour (highlighted ? theme::lineBright : theme::line);
        g.drawRoundedRectangle (box, 3.5f, 1.0f);
    }
    g.setColour (button.isEnabled() ? theme::textPrimary : theme::textSecondary);
    g.setFont (theme::font (theme::textSmall));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().withTrimmedLeft (20),
                      juce::Justification::centredLeft, 1);
}

void SubForgeLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int,
                                        juce::ComboBox& box)
{
    const auto b =
        juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (0.5f);
    const auto hovered = box.isMouseOver() && box.isEnabled();
    const auto base = hovered ? theme::bg2Hover : theme::bg2;
    juce::ColourGradient grad (base.brighter (0.06f), b.getX(), b.getY(), base.darker (0.08f), b.getX(), b.getBottom(),
                               false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (b, theme::controlRadius);
    g.setColour (theme::specular);
    g.drawHorizontalLine (1, b.getX() + 4.0f, b.getRight() - 4.0f);
    g.setColour (box.hasKeyboardFocus (true) ? theme::cyan : (hovered ? theme::lineBright : theme::line));
    g.drawRoundedRectangle (b, theme::controlRadius, 1.0f);

    const auto ax = static_cast<float> (width) - 11.0f;
    const auto ay = static_cast<float> (height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath (ax - 3.4f, ay - 1.5f);
    chevron.lineTo (ax, ay + 2.0f);
    chevron.lineTo (ax + 3.4f, ay - 1.5f);
    g.setColour (theme::cyan.withAlpha (0.85f));
    g.strokePath (chevron, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font SubForgeLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return juce::Font (theme::font (std::min (theme::textBody, static_cast<float> (box.getHeight()) * 0.58f)));
}

void SubForgeLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (7, 1, box.getWidth() - 22, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void SubForgeLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    theme::drawCard (g, { 0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height) }, 6.0f,
                     theme::cyan.withAlpha (0.4f));
}

void SubForgeLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                         bool vertical, int thumbStart, int thumbSize, bool over, bool down)
{
    const auto thumb = vertical ? juce::Rectangle<int> (x + 2, thumbStart + 1, width - 4, std::max (8, thumbSize - 2))
                                : juce::Rectangle<int> (thumbStart + 1, y + 2, std::max (8, thumbSize - 2), height - 4);
    g.setColour (over || down ? theme::cyan.withAlpha (0.8f) : theme::lineBright.withAlpha (0.75f));
    g.fillRoundedRectangle (thumb.toFloat(), 3.0f);
}
} // namespace subforge
