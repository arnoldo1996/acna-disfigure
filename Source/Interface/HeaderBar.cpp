#include "HeaderBar.h"

#include "AcnaTheme.h"

namespace acna
{

HeaderBar::HeaderBar (AcnaAudioProcessor& owner)
    : processor (owner)
{
    importButton.setColour (juce::TextButton::buttonColourId, theme::violetDeep.withAlpha (0.55f));
    importButton.setColour (juce::TextButton::textColourOffId, theme::text);
    importButton.onClick = [this]
    {
        if (onImport != nullptr)
            onImport();
    };
    addAndMakeVisible (importButton);

    settingsButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    settingsButton.setColour (juce::TextButton::textColourOffId, theme::muted);
    settingsButton.onClick = [this]
    {
        if (onSettings != nullptr)
            onSettings();
    };
    addAndMakeVisible (settingsButton);

    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.setTooltip ("Stretch patch");
    presetBox.onChange = [this]
    {
        const auto id = presetBox.getSelectedId();

        if (id >= 1 && id <= processor.getNumPrograms())
        {
            processor.setCurrentProgram (id - 1);
            processor.notifyStateChanged();
        }
        else if (id == 1000)
        {
            if (onSavePreset != nullptr)
                onSavePreset();
        }
        else if (id == 1001)
        {
            if (onLoadPreset != nullptr)
                onLoadPreset();
        }
        else if (id >= 2000 && id - 2000 < userPresets.size())
        {
            juce::String error;

            if (! processor.loadUserPreset (userPresets[id - 2000], error))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                        "ACNA DISFIGURE / PRESET", error, "OK");
        }

        presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    };

    addAndMakeVisible (presetBox);

    refresh();
}

void HeaderBar::refresh()
{
    const auto previous = presetBox.getSelectedId();
    presetBox.clear (juce::dontSendNotification);

    for (int i = 0; i < processor.getNumPrograms(); ++i)
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  "
                               + processor.getProgramName (i).toUpperCase(),
                           i + 1);

    presetBox.addSeparator();
    presetBox.addItem ("SAVE CURRENT PRESET...", 1000);
    presetBox.addItem ("LOAD PRESET...", 1001);

    userPresets = processor.getUserPresetFiles();

    if (! userPresets.isEmpty())
    {
        presetBox.addSeparator();

        for (int i = 0; i < userPresets.size(); ++i)
            presetBox.addItem ("USER  " + userPresets[i].getFileNameWithoutExtension().toUpperCase(),
                               2000 + i);
    }

    juce::ignoreUnused (previous);
    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    repaint();
}

void HeaderBar::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient gradient (theme::panelTop, 0.0f, 0.0f,
                                   theme::backgroundLow, 0.0f, bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRect (bounds);

    // Spectral rule along the top edge.
    juce::ColourGradient rule (theme::violetDeep.withAlpha (0.0f), 0.0f, 0.0f,
                               theme::violet, bounds.getWidth() * 0.45f, 0.0f, false);
    rule.addColour (0.75, theme::cyan);
    rule.addColour (1.0, theme::cyan.withAlpha (0.0f));
    g.setGradientFill (rule);
    g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, bounds.getWidth(), 1.4f));

    g.setColour (theme::edge);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    // Identity block.
    const juce::Rectangle<float> logoArea (16.0f, 12.0f, 46.0f, 46.0f);
    theme::drawLogo (g, logoArea);

    g.setFont (theme::mono (9.0f, true));
    g.setColour (theme::violet);
    g.drawText ("ACNA", 74, 10, 120, 12, juce::Justification::centredLeft);

    g.setFont (theme::display (25.0f));
    g.setColour (theme::text);
    g.drawText ("DISFIGURE", 74, 20, 300, 28, juce::Justification::centredLeft);

    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.35f));
    g.drawText ("SPECTRAL MANIPULATION ENVIRONMENT", 75, 48, 320, 10,
                juce::Justification::centredLeft);

    // Source readouts.
    const auto chipY = 20.0f;
    const auto chipHeight = 34.0f;
    float x = 400.0f;

    const auto rate = processor.getSource() != nullptr ? processor.getSource()->getSampleRate()
                                                       : processor.getWorkingSampleRate();
    const auto channels = processor.getSource() != nullptr ? processor.getSource()->getNumChannels() : 0;

    const auto length = processor.getWorkingLength();
    const auto rateText = juce::String (rate / 1000.0, 1) + " kHz";
    const auto channelText = channels == 1 ? juce::String ("MONO")
                                           : channels == 2 ? juce::String ("STEREO")
                                                           : juce::String ("--");
    const auto lengthText = formatTimecode (
        rate > 0.0 ? (double) length / rate : 0.0);

    const auto sourceWidth = juce::jlimit (120.0f, 210.0f,
                                           (float) presetBox.getX() - x - 12.0f - (104.0f + 78.0f + 104.0f + 24.0f));

    theme::drawChip (g, { x, chipY, sourceWidth, chipHeight }, "SOURCE",
                     processor.getSourceName().toUpperCase(), theme::cyan);
    x += sourceWidth + 8.0f;

    theme::drawChip (g, { x, chipY, 104.0f, chipHeight }, "FORMAT", rateText, theme::text);
    x += 104.0f + 8.0f;

    theme::drawChip (g, { x, chipY, 78.0f, chipHeight }, "LAYOUT", channelText, theme::text);
    x += 78.0f + 8.0f;

    theme::drawChip (g, { x, chipY, 104.0f, chipHeight }, "LENGTH", lengthText, theme::violetBright);

    // Patch label above the combo.
    const auto comboRight = (float) presetBox.getRight();

    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("PATCH / INSTRUMENT", comboRight - 190.0f, 8.0f, 190.0f, 10.0f,
                juce::Justification::centredLeft);

    g.setFont (theme::mono (7.0f));
    g.setColour (theme::faint);
    g.drawText ("BUILD " + processor.getBuildVersion(), comboRight - 190.0f, 54.0f, 190.0f, 10.0f,
                juce::Justification::centredLeft);
}

void HeaderBar::resized()
{
    const auto right = getWidth() - 16;

    settingsButton.setBounds (right - 44, 46, 44, 18);
    importButton.setBounds (right - 44 - 8 - 108, 42, 108, 24);
    presetBox.setBounds (right - 44 - 8 - 108 - 10 - 190, 18, 190, 24);
}

} // namespace acna
