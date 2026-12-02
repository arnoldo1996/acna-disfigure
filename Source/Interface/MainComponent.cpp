#include "MainComponent.h"

#include "AcnaTheme.h"

namespace acna
{

MainComponent::MainComponent (AcnaAudioProcessor& owner)
    : processor (owner),
      header (owner),
      waveform (owner),
      panel (owner),
      voiceBar (owner),
      transport (owner),
      tooltip (this, 500)
{
    addAndMakeVisible (header);
    addAndMakeVisible (tabs);
    addAndMakeVisible (waveform);
    addAndMakeVisible (panel);
    addAndMakeVisible (voiceBar);
    addAndMakeVisible (transport);

    header.onImport = [this] { importAudio(); };
    header.onSettings = [this] { showInfo(); };
    header.onSavePreset = [this] { savePreset(); };
    header.onLoadPreset = [this] { loadPreset(); };

    tabs.onEngineChanged = [this] (int engine) { showEngine (engine); };

    waveform.onSelectionChanged = [this] { panel.refresh(); };
    waveform.onViewChanged = [this] { panel.refresh(); };
    waveform.onStatus = [this] (const juce::String& message)
    {
        if (message.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                    "ACNA DISFIGURE", message, "OK");
    };

    processor.getChangeBroadcaster().addChangeListener (this);

    setWantsKeyboardFocus (true);
    showEngine (processor.getActiveEngine());
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    processor.getChangeBroadcaster().removeChangeListener (this);
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    theme::drawBackground (g, getLocalBounds().toFloat());
}

void MainComponent::resized()
{
    auto area = getLocalBounds();

    header.setBounds (area.removeFromTop (76));
    tabs.setBounds (area.removeFromTop (44));
    transport.setBounds (area.removeFromBottom (100));
    voiceBar.setBounds (area.removeFromBottom (64));

    auto content = area.reduced (10, 8);
    panel.setBounds (content.removeFromRight (330));
    content.removeFromRight (10);
    waveform.setBounds (content);
}

//==============================================================================
void MainComponent::showEngine (int engine)
{
    tabs.setActiveEngine (engine);
    panel.setEngine (engine);

    if (processor.getActiveEngine() != engine)
        processor.setActiveEngine (engine);

    if (engine == 2 && waveform.getViewMode() == 0)
        waveform.setViewMode (1);

    if (engine == 4)
        waveform.setViewMode (0);
}

void MainComponent::setViewMode (int mode)
{
    waveform.setViewMode (mode);
    waveform.repaint();
}

void MainComponent::showGrainPage (int page)
{
    panel.showGrainPage (page);
    panel.repaint();
}

void MainComponent::showMatrixPage (int page)
{
    panel.showMatrixPage (page);
}

void MainComponent::showSourcePage (int page)
{
    panel.showSourcePage (page);
    panel.repaint();
}

//==============================================================================
void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto engine = processor.getActiveEngine();

    if (tabs.getActiveEngine() != engine)
    {
        tabs.setActiveEngine (engine);
        panel.setEngine (engine);
    }

    header.refresh();
    panel.refresh();
    waveform.refresh();
}

void MainComponent::timerCallback()
{
    transport.refresh();
    voiceBar.refresh();
    waveform.repaint();

    if (processor.isRenderingStretch() || processor.isDecomposing())
        panel.refresh();

    if (processor.hasRenderMessage() && ! processor.isRenderingStretch())
    {
        const auto message = processor.consumeRenderMessage();

        if (message.containsIgnoreCase ("fail") || message.containsIgnoreCase ("limit")
            || message.containsIgnoreCase ("discard") || message.containsIgnoreCase ("cancel")
            || message.containsIgnoreCase ("too"))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                    "ACNA DISFIGURE / STRETCH", message, "OK");
        }
    }
}

//==============================================================================
void MainComponent::importAudio()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Import a recording into ACNA DISFIGURE",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory),
        "*.wav;*.aif;*.aiff;*.aifc;*.flac;*.ogg");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
    {
        const auto file = chooser.getResult();

        if (! file.existsAsFile())
            return;

        juce::String error;

        if (! processor.loadSourceFile (file, error))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                    "ACNA DISFIGURE / IMPORT", error, "OK");
        }

        waveform.refresh();
        panel.refresh();
        header.refresh();
    });
}

void MainComponent::savePreset()
{
    presetChooser = std::make_unique<juce::FileChooser> (
        "Save an ACNA preset",
        processor.getUserPresetDirectory().getChildFile ("New Preset.acnap"),
        "*.acnap");

    presetChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                    | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
                                [this] (const juce::FileChooser& chooser)
    {
        const auto file = chooser.getResult();

        if (file == juce::File())
            return;

        juce::String error;

        if (! processor.saveUserPreset (file, error))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                    "ACNA DISFIGURE / PRESET", error, "OK");

        header.refresh();
    });
}

void MainComponent::loadPreset()
{
    presetChooser = std::make_unique<juce::FileChooser> (
        "Load an ACNA preset",
        processor.getUserPresetDirectory(),
        "*.acnap");

    presetChooser->launchAsync (juce::FileBrowserComponent::openMode
                                    | juce::FileBrowserComponent::canSelectFiles,
                                [this] (const juce::FileChooser& chooser)
    {
        const auto file = chooser.getResult();

        if (! file.existsAsFile())
            return;

        juce::String error;

        if (! processor.loadUserPreset (file, error))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                    "ACNA DISFIGURE / PRESET", error, "OK");

        header.refresh();
        panel.refresh();
        waveform.refresh();
    });
}

void MainComponent::showInfo()
{
    const juce::String text =
        "ACNA DISFIGURE  " + processor.getBuildVersion() + "\n"
        "Drone instrument first, effect second / VST3 + standalone\n\n"
        "ENGINE 01  WAVEFORM    contact editing, destructive operations, undo\n"
        "ENGINE 02  STRETCH     phase-vocoder + randomised OLA offline renderer\n"
        "ENGINE 03  GRAIN       polyphonic grain cloud, the instrument body\n"
        "ENGINE 04  SPECTRAL    freeze, gate, shift, smear, harmonics\n"
        "ENGINE 05  MATRIX      filter, drive, delay, reverb, modulation\n\n"
        "MIDI notes play the working buffer. Hold latches notes, Drone sustains a "
        "root note, and the live input can be blended in for effect use.\n\n"
        "The source is immutable. Every edit produces a new immutable buffer, so "
        "undo is exact and the original recording is never overwritten.";

    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon,
                                            "ACNA DISFIGURE", text, "CLOSE");
}

//==============================================================================
bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    if (acna::brandtheme::handleThemeKey (key))
    {
        repaint();
        return true;
    }
    const bool command = key.getModifiers().isCommandDown();

    if (key == juce::KeyPress::spaceKey)
    {
        processor.togglePlayback();
        transport.refresh();
        return true;
    }

    if (command && key.getKeyCode() == 'Z')
    {
        if (key.getModifiers().isShiftDown())
            processor.redo();
        else
            processor.undo();

        return true;
    }

    if (command && key.getKeyCode() == 'Y')
    {
        processor.redo();
        return true;
    }

    if (key.getKeyCode() == juce::KeyPress::deleteKey
        || key.getKeyCode() == juce::KeyPress::backspaceKey)
    {
        processor.deleteSelection();
        return true;
    }

    if (key.getKeyCode() == juce::KeyPress::escapeKey)
    {
        processor.panic();
        return true;
    }

    if (! command)
    {
        switch (key.getKeyCode())
        {
            case 'P': waveform.setPaintMode (! waveform.isPaintMode()); return true;
            case 'H': processor.setHoldEnabled (! processor.isHoldEnabled()); return true;
            case 'D': processor.setDroneEnabled (! processor.isDroneEnabled()); return true;
            case 'R': processor.reverseSelection(); return true;
            case 'F': waveform.zoomToFit(); waveform.repaint(); return true;
            case '1': waveform.setViewMode (0); return true;
            case '2': waveform.setViewMode (1); return true;
            case '3': waveform.setViewMode (2); return true;
            default: break;
        }
    }

    return false;
}

} // namespace acna

