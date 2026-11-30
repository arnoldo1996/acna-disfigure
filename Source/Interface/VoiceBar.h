#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Plugin/PluginProcessor.h"

namespace acna
{

//==============================================================================
/** The instrument strip: latch, drone, panic, octave and a playable keyboard.

    Notes are posted through the processor's MIDI collector, so the on-screen
    keys and a hardware keyboard share exactly the same voice path.
*/
class VoiceBar final : public juce::Component
{
public:
    explicit VoiceBar (AcnaAudioProcessor&);
    ~VoiceBar() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::Rectangle<int> getKeyboardArea() const;
    int noteAt (juce::Point<int> position) const;
    bool isSounding (int note) const;
    void sendNoteOn (int note);
    void sendNoteOff();

    AcnaAudioProcessor& processor;

    juce::TextButton holdButton { "HOLD" };
    juce::TextButton droneButton { "DRONE" };
    juce::TextButton panicButton { "PANIC" };
    juce::TextButton octaveDownButton { "-" };
    juce::TextButton octaveUpButton { "+" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> holdAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> droneAttachment;

    int currentNote = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceBar)
};

} // namespace acna
