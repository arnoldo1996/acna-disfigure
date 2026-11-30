#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "AcnaLookAndFeel.h"
#include "MainComponent.h"
#include "Plugin/PluginProcessor.h"

//==============================================================================
class AcnaAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AcnaAudioProcessorEditor (AcnaAudioProcessor&);
    ~AcnaAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Used by the headless preview renderer. */
    void showEngine (int engineIndex);
    void showViewMode (int mode);
    void showMatrixPage (int page);
    void showSourcePage (int page);
    void showGrainPage (int page);

private:
    acna::AcnaLookAndFeel lookAndFeel;
    acna::MainComponent main;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcnaAudioProcessorEditor)
};
