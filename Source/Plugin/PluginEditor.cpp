#include "PluginEditor.h"

#include "AcnaTheme.h"

AcnaAudioProcessorEditor::AcnaAudioProcessorEditor (AcnaAudioProcessor& processor)
    : AudioProcessorEditor (&processor),
      main (processor)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (main);

    setSize (1440, 900);
    setResizable (true, true);
    setResizeLimits (1240, 820, 2200, 1400);
}

AcnaAudioProcessorEditor::~AcnaAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void AcnaAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (acna::theme::background);
}

void AcnaAudioProcessorEditor::resized()
{
    main.setBounds (getLocalBounds());
}

void AcnaAudioProcessorEditor::showEngine (int engineIndex)
{
    main.showEngine (engineIndex);
}

void AcnaAudioProcessorEditor::showViewMode (int mode)
{
    main.setViewMode (mode);
}

void AcnaAudioProcessorEditor::showGrainPage (int page)
{
    main.showGrainPage (page);
}

void AcnaAudioProcessorEditor::showMatrixPage (int page)
{
    main.showMatrixPage (page);
}

void AcnaAudioProcessorEditor::showSourcePage (int page)
{
    main.showSourcePage (page);
}

bool AcnaAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    return main.keyPressed (key);
}
