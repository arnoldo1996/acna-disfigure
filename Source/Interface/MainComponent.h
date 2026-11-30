#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

#include "EnginePanel.h"
#include "EngineTabs.h"
#include "HeaderBar.h"
#include "TransportBar.h"
#include "VoiceBar.h"
#include "WaveformView.h"
#include "Plugin/PluginProcessor.h"

namespace acna
{

//==============================================================================
/** Editor shell: header, engine tabs, source workspace, parameter panel, output. */
class MainComponent final : public juce::Component,
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    explicit MainComponent (AcnaAudioProcessor&);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void showEngine (int engineIndex);
    void setViewMode (int mode);
    void showMatrixPage (int page);
    void showSourcePage (int page);
    void showGrainPage (int page);

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void importAudio();
    void savePreset();
    void loadPreset();
    void showInfo();

    AcnaAudioProcessor& processor;

    HeaderBar header;
    EngineTabs tabs;
    WaveformView waveform;
    EnginePanel panel;
    VoiceBar voiceBar;
    TransportBar transport;
    juce::TooltipWindow tooltip;

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::unique_ptr<juce::FileChooser> presetChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

} // namespace acna
