#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace acna
{

//==============================================================================
/** A rotary control with a technical label above and a live readout below. */
class LabeledKnob final : public juce::Component
{
public:
    LabeledKnob (const juce::String& knobName, double minimum, double maximum,
                 double interval, double defaultValue);

    juce::Slider& getSlider() noexcept { return slider; }
    const juce::Slider& getSlider() const noexcept { return slider; }

    void setReadout (std::function<juce::String (double)> formatter);
    void setAccentColour (juce::Colour colour);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Slider slider;
    juce::String name;
    juce::Colour accent;
    std::function<juce::String (double)> readout;
    double defaultVal = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabeledKnob)
};

} // namespace acna
