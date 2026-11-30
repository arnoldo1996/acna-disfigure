#include "LabeledKnob.h"

#include "AcnaTheme.h"

namespace acna
{

LabeledKnob::LabeledKnob (const juce::String& knobName, double minimum, double maximum,
                          double interval, double defaultValue)
    : name (knobName), accent (theme::violet), defaultVal (defaultValue)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (minimum, maximum, interval);
    slider.setValue (defaultValue, juce::dontSendNotification);
    slider.setDoubleClickReturnValue (true, defaultValue);
    slider.setMouseDragSensitivity (180);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, theme::edge);
    slider.setWantsKeyboardFocus (false);

    addAndMakeVisible (slider);
}

void LabeledKnob::setReadout (std::function<juce::String (double)> formatter)
{
    readout = std::move (formatter);
    repaint();
}

void LabeledKnob::setAccentColour (juce::Colour colour)
{
    accent = colour;
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    repaint();
}

void LabeledKnob::paint (juce::Graphics& g)
{
    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText (name.toUpperCase(), getLocalBounds().removeFromTop (11), juce::Justification::centred);

    g.setFont (theme::mono (10.0f, true));
    g.setColour (accent.withAlpha (0.95f));

    const auto text = readout != nullptr ? readout (slider.getValue())
                                         : juce::String (slider.getValue(), 2);

    g.drawText (text, getLocalBounds().removeFromBottom (13), juce::Justification::centred);
}

void LabeledKnob::resized()
{
    auto bounds = getLocalBounds();
    bounds.removeFromTop (11);
    bounds.removeFromBottom (13);
    slider.setBounds (bounds);
}

} // namespace acna
