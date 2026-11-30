#include "TransportBar.h"

#include "AcnaTheme.h"

#include <cmath>

namespace acna
{

namespace
{
    // Shared layout constants so paint() and resized() agree exactly.
    constexpr int buttonsWidth = 276;
    constexpr int timeWidth = 200;
    constexpr int selectionWidth = 294;
    constexpr int knobWidth = 70;
    constexpr int meterWidth = 176;
    constexpr int topInset = 12;
}

TransportBar::TransportBar (AcnaAudioProcessor& owner)
    : processor (owner)
{
    auto configure = [this] (juce::TextButton& button, juce::Colour colour)
    {
        button.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
        button.setColour (juce::TextButton::textColourOffId, colour);
        button.setColour (juce::TextButton::textColourOnId, theme::background);
        addAndMakeVisible (button);
    };

    configure (playButton, theme::cyan);
    configure (stopButton, theme::muted);
    configure (startButton, theme::muted);

    loopButton.setClickingTogglesState (true);
    configure (loopButton, theme::violetBright);
    loopAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.parameters, params::loop, loopButton);

    playButton.onClick = [this]
    {
        processor.togglePlayback();
        refresh();
    };

    stopButton.onClick = [this]
    {
        processor.stopPlayback();
        refresh();
    };

    startButton.onClick = [this]
    {
        processor.getAudioEngine().setPositionSamples (0);
        refresh();
    };

    addAndMakeVisible (outputKnob);
    outputKnob.setAccentColour (theme::cyan);
    outputKnob.setReadout ([] (double value)
    {
        if (value <= -59.9)
            return juce::String ("-INF");

        return (value > 0.05 ? "+" : "") + juce::String (value, 1) + " dB";
    });

    outputAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.parameters, params::masterGain, outputKnob.getSlider());
}

void TransportBar::refresh()
{
    const auto playing = processor.getAudioEngine().isPlaying();

    playButton.setButtonText (playing ? "PAUSE" : "PLAY");
    playButton.setColour (juce::TextButton::textColourOffId, playing ? theme::amber : theme::cyan);

    for (int channel = 0; channel < 2; ++channel)
    {
        const auto peak = processor.getAudioEngine().getPeakLevel (channel);
        level[channel] = juce::jmax (peak, level[channel] * 0.86f);
    }

    repaint();
}

//==============================================================================
void TransportBar::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient gradient (theme::panelDeep, 0.0f, (float) getHeight(),
                                   theme::panelTop, 0.0f, 0.0f, false);
    g.setGradientFill (gradient);
    g.fillRect (bounds);

    g.setColour (theme::edge);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());

    const auto rate = juce::jmax (1.0, processor.getWorkingSampleRate());
    const auto length = processor.getWorkingLength();
    const auto& engine = processor.getAudioEngine();
    const auto selection = processor.getSelection();

    int x = 14;
    const int y = topInset;

    x += buttonsWidth + 8;

    // ---- Position ----------------------------------------------------------
    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("POSITION", x, y, timeWidth, 10, juce::Justification::centredLeft);

    g.setFont (theme::mono (20.0f, true));
    g.setColour (engine.isPlaying() ? theme::cyan : theme::text);
    g.drawText (formatTimecode (engine.getPositionSeconds()), x, y + 11, timeWidth, 26,
                juce::Justification::centredLeft);

    g.setFont (theme::mono (8.0f));
    g.setColour (theme::faint.brighter (0.2f));
    g.drawText ("OF  " + formatTimecode (rate > 0.0 ? (double) length / rate : 0.0),
                x, y + 38, timeWidth, 12, juce::Justification::centredLeft);

    g.setFont (theme::mono (7.0f));
    g.setColour (theme::muted);
    g.drawText (juce::String ((juce::int64) engine.getPositionSamples()) + " SMP  /  "
                    + juce::String (rate / 1000.0, 1) + " kHz",
                x, y + 52, timeWidth, 11, juce::Justification::centredLeft);

    x += timeWidth;

    // ---- Selection ---------------------------------------------------------
    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("SELECTION", x, y, selectionWidth, 10, juce::Justification::centredLeft);

    const juce::StringArray labels { "IN", "OUT", "LEN" };
    const double values[] { (double) selection.start,
                            (double) selection.end,
                            (double) selection.length() };

    for (int i = 0; i < 3; ++i)
    {
        const int rowY = y + 11 + i * 15;

        g.setFont (theme::mono (7.0f));
        g.setColour (theme::faint);
        g.drawText (labels[i], x, rowY, 22, 13, juce::Justification::centredLeft);

        g.setFont (theme::mono (8.5f, true));
        g.setColour (selection.length() > 0 ? (i == 2 ? theme::cyan : theme::text) : theme::faint);
        g.drawText (selection.length() > 0 ? formatTimecode (values[i] / rate) : juce::String ("--:--.---"),
                    x + 22, rowY, 80, 13, juce::Justification::centredLeft);

        g.setFont (theme::mono (7.0f));
        g.setColour (theme::faint.brighter (0.1f));
        g.drawText (selection.length() > 0 ? juce::String ((juce::int64) values[i]) + " smp"
                                           : juce::String(),
                    x + 104, rowY, 96, 13, juce::Justification::centredLeft);
    }

    x += selectionWidth;

    // ---- Status ------------------------------------------------------------
    const int rightCluster = knobWidth + 8 + meterWidth;
    const int statusWidth = juce::jmax (80, getWidth() - 14 - rightCluster - 10 - x);

    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint);
    g.drawText ("STATUS", x + 2, y, statusWidth, 10, juce::Justification::centredLeft);

    g.setFont (theme::mono (7.5f));
    g.setColour (theme::muted.withAlpha (0.9f));
    g.drawFittedText (processor.getStatusMessage(), x + 2, y + 12, statusWidth, 48,
                      juce::Justification::topLeft, 3);

    // ---- Meter -------------------------------------------------------------
    paintLevelMeter (g, { getWidth() - 14 - meterWidth, y - 2, meterWidth, getHeight() - y - 4 });
}

void TransportBar::paintLevelMeter (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto inner = area;

    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint);
    g.drawText ("OUTPUT LEVEL", inner.removeFromTop (10), juce::Justification::centredLeft);

    for (int channel = 0; channel < 2; ++channel)
    {
        auto row = inner.removeFromTop (16);
        auto tag = row.removeFromLeft (12);

        g.setFont (theme::mono (7.0f, true));
        g.setColour (theme::faint.brighter (0.25f));
        g.drawText (channel == 0 ? "L" : "R", tag, juce::Justification::centredLeft);

        auto bar = row.removeFromTop (10).toFloat();

        g.setColour (theme::backgroundLow);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (theme::edgeBright.withAlpha (0.6f));
        g.drawRoundedRectangle (bar.reduced (0.5f), 1.5f, 1.0f);

        // dB grid.
        g.setColour (theme::edge.withAlpha (0.9f));

        for (auto fraction : { 0.25f, 0.5f, 0.75f })
            g.drawVerticalLine ((int) (bar.getX() + bar.getWidth() * fraction),
                                bar.getY(), bar.getBottom());

        const auto decibels = gainToDecibels (juce::jmax (0.00001f, level[channel]));
        const auto amount = juce::jlimit (0.0f, 1.0f, (decibels + 60.0f) / 60.0f);

        if (amount > 0.001f)
        {
            juce::ColourGradient gradient (theme::cyan, bar.getX(), bar.getY(),
                                           theme::violet, bar.getRight(), bar.getY(), false);
            gradient.addColour (0.84, theme::amber);
            g.setGradientFill (gradient);
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (2.0f, bar.getWidth() * amount)), 1.5f);
        }
    }

    g.setFont (theme::mono (6.5f));
    g.setColour (theme::faint);
    g.drawText ("-60          -24     -12    -6   0", inner.removeFromTop (10),
                juce::Justification::centredLeft);
}

void TransportBar::resized()
{
    auto buttons = juce::Rectangle<int> (14, 0, buttonsWidth, getHeight());
    buttons = buttons.withSizeKeepingCentre (buttonsWidth, 34).translated (0, 2);

    playButton.setBounds (buttons.removeFromLeft (74).reduced (0, 2));
    buttons.removeFromLeft (6);
    stopButton.setBounds (buttons.removeFromLeft (60).reduced (0, 2));
    buttons.removeFromLeft (6);
    startButton.setBounds (buttons.removeFromLeft (40).reduced (0, 2));
    buttons.removeFromLeft (12);
    loopButton.setBounds (buttons.removeFromLeft (62).reduced (0, 2));

    const auto right = getWidth() - 14;
    const auto meterX = right - meterWidth;
    const auto knobX = meterX - 8 - knobWidth;

    outputKnob.setBounds (knobX, 8, knobWidth, 68);
}

} // namespace acna
