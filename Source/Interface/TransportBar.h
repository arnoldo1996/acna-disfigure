#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

#include "LabeledKnob.h"
#include "Plugin/PluginProcessor.h"

namespace acna
{

//==============================================================================
/** Bottom bar: transport, position, selection readout, output level and CPU. */
class TransportBar final : public juce::Component
{
public:
    explicit TransportBar (AcnaAudioProcessor&);
    ~TransportBar() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();

private:
    void paintLevelMeter (juce::Graphics&, juce::Rectangle<int> area);

    AcnaAudioProcessor& processor;

    juce::TextButton playButton { "PLAY" };
    juce::TextButton stopButton { "STOP" };
    juce::TextButton startButton { "|<" };
    juce::TextButton loopButton { "LOOP" };

    LabeledKnob outputKnob { "OUTPUT", -60.0, 12.0, 0.1, 0.0 };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> loopAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAttachment;

    float level[2] { 0.0f, 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};

} // namespace acna
