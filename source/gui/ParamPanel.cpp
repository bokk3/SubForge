#include "gui/ParamPanel.h"

namespace subforge
{
ParamPanel::ParamPanel (juce::AudioProcessorValueTreeState& apvts, const juce::String& title,
                        const std::vector<Item>& items)
    : panelTitle (title)
{
    for (const auto& it : items)
    {
        auto row = std::make_unique<Row>();
        row->kind = it.kind;
        row->label.setText (it.label, juce::dontSendNotification);
        row->label.setFont (theme::font (theme::textBody));
        row->label.setColour (juce::Label::textColourId, theme::textSecondary);
        addAndMakeVisible (row->label);

        switch (it.kind)
        {
            case Kind::slider:
                row->slider.setSliderStyle (juce::Slider::LinearHorizontal);
                row->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 20);
                row->slider.setColour (juce::Slider::trackColourId, theme::cyan);
                addAndMakeVisible (row->slider);
                row->sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, it.paramId,
                                                                                                    row->slider);
                break;
            case Kind::combo:
                if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (it.paramId)))
                    row->combo.addItemList (p->choices, 1);
                addAndMakeVisible (row->combo);
                row->cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, it.paramId,
                                                                                                      row->combo);
                break;
            case Kind::toggle:
                addAndMakeVisible (row->toggle);
                row->bAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, it.paramId,
                                                                                                    row->toggle);
                break;
            case Kind::action:
                row->actionBtn.setButtonText (it.paramId);
                row->actionBtn.onClick = it.onAction;
                addAndMakeVisible (row->actionBtn);
                break;
        }
        rows.push_back (std::move (row));
    }

    setSize (380, 44 + static_cast<int> (rows.size()) * 30 + 10);
}

void ParamPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg1);
    g.setColour (theme::cyan.withAlpha (0.7f));
    g.drawRect (getLocalBounds(), 1);
    g.setFont (theme::semiBoldFont (13.0f));
    g.setColour (theme::cyan);
    g.drawText (panelTitle, 14, 8, getWidth() - 28, 24, juce::Justification::centredLeft);
}

void ParamPanel::resized()
{
    auto b = getLocalBounds().reduced (14, 0);
    b.removeFromTop (40);
    for (auto& r : rows)
    {
        auto line = b.removeFromTop (30);
        r->label.setBounds (line.removeFromLeft (110));
        switch (r->kind)
        {
            case Kind::slider:
                r->slider.setBounds (line);
                break;
            case Kind::combo:
                r->combo.setBounds (line.reduced (0, 3));
                break;
            case Kind::toggle:
                r->toggle.setBounds (line.removeFromLeft (40));
                break;
            case Kind::action:
                r->actionBtn.setBounds (line.reduced (0, 2));
                break;
        }
    }
}

void ParamPanel::showAt (juce::Component& target, std::unique_ptr<ParamPanel> panel)
{
    juce::CallOutBox::launchAsynchronously (std::move (panel), target.getScreenBounds(), nullptr);
}
} // namespace subforge
