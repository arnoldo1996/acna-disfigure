#include "VoiceBar.h"

#include "AcnaTheme.h"

#include <cmath>

namespace acna
{

namespace
{
    constexpr int lowestNote = 36;   // C2
    constexpr int highestNote = 71;  // B4
    constexpr int whiteKeyCount = 21; // three octaves of white keys

    bool isBlackKey (int note) noexcept
    {
        const auto pitchClass = note % 12;
        return pitchClass == 1 || pitchClass == 3 || pitchClass == 6
            || pitchClass == 8 || pitchClass == 10;
    }

    juce::String noteName (int note)
    {
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (names[note % 12]) + juce::String (note / 12 - 1);
    }
}

//==============================================================================
VoiceBar::VoiceBar (AcnaAudioProcessor& owner)
    : processor (owner)
{
    auto configure = [this] (juce::TextButton& button, juce::Colour colour)
    {
        button.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
        button.setColour (juce::TextButton::textColourOffId, colour);
        button.setColour (juce::TextButton::textColourOnId, theme::background);
        addAndMakeVisible (button);
    };

    holdButton.setClickingTogglesState (true);
    droneButton.setClickingTogglesState (true);

    configure (holdButton, theme::cyan);
    configure (droneButton, theme::violetBright);
    configure (panicButton, theme::amber);
    configure (octaveDownButton, theme::muted);
    configure (octaveUpButton, theme::muted);

    holdAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.parameters, params::hold, holdButton);
    droneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.parameters, params::drone, droneButton);

    panicButton.onClick = [this] { processor.panic(); refresh(); };

    octaveDownButton.onClick = [this]
    {
        const auto current = processor.parameters.getRawParameterValue (params::octave)->load();
        processor.setParameterRealValue (params::octave, juce::jlimit (-3.0f, 3.0f, current - 1.0f));
    };

    octaveUpButton.onClick = [this]
    {
        const auto current = processor.parameters.getRawParameterValue (params::octave)->load();
        processor.setParameterRealValue (params::octave, juce::jlimit (-3.0f, 3.0f, current + 1.0f));
    };

    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

//==============================================================================
juce::Rectangle<int> VoiceBar::getKeyboardArea() const
{
    auto area = getLocalBounds().reduced (12, 6);
    area.removeFromLeft (322);
    area.removeFromRight (236);
    return area;
}

bool VoiceBar::isSounding (int note) const
{
    for (int voice = 0; voice < GranularEngine::maxVoices; ++voice)
        if (processor.getVoiceNote (voice) == note)
            return true;

    return false;
}

int VoiceBar::noteAt (juce::Point<int> position) const
{
    const auto area = getKeyboardArea();

    if (! area.contains (position))
        return -1;

    const auto whiteWidth = (float) area.getWidth() / (float) whiteKeyCount;
    const auto relative = (float) (position.x - area.getX());

    // Check the black keys first: they sit on top of the white keys.
    for (int note = lowestNote; note <= highestNote; ++note)
    {
        if (! isBlackKey (note))
            continue;

        int whiteBefore = 0;

        for (int n = lowestNote; n < note; ++n)
            if (! isBlackKey (n))
                ++whiteBefore;

        const auto centre = (float) whiteBefore * whiteWidth;
        const auto blackWidth = whiteWidth * 0.62f;
        const auto blackHeight = (float) area.getHeight() * 0.62f;

        juce::Rectangle<float> black (centre - blackWidth * 0.5f, 0.0f, blackWidth, blackHeight);
        black.translate ((float) area.getX(), (float) area.getY());

        if (black.contains (position.toFloat()))
            return note;
    }

    int whiteIndex = (int) (relative / whiteWidth);

    if (whiteIndex < 0 || whiteIndex >= whiteKeyCount)
        return -1;

    whiteIndex = juce::jlimit (0, whiteKeyCount - 1, whiteIndex);

    int note = lowestNote;
    int counted = 0;

    for (; note <= highestNote; ++note)
    {
        if (isBlackKey (note))
            continue;

        if (counted == whiteIndex)
            return note;

        ++counted;
    }

    return -1;
}

void VoiceBar::sendNoteOn (int note)
{
    if (note < 0 || note == currentNote)
        return;

    sendNoteOff();
    currentNote = note;
    processor.postMidiMessage (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100));
    repaint();
}

void VoiceBar::sendNoteOff()
{
    if (currentNote < 0)
        return;

    processor.postMidiMessage (juce::MidiMessage::noteOff (1, currentNote));
    currentNote = -1;
    repaint();
}

//==============================================================================
void VoiceBar::mouseDown (const juce::MouseEvent& event)
{
    const auto note = noteAt (event.getPosition());

    if (note >= 0)
        sendNoteOn (note);
}

void VoiceBar::mouseDrag (const juce::MouseEvent& event)
{
    const auto note = noteAt (event.getPosition());

    if (note >= 0 && note != currentNote)
        sendNoteOn (note);
    else if (note < 0)
        sendNoteOff();
}

void VoiceBar::mouseUp (const juce::MouseEvent&)
{
    sendNoteOff();
}

void VoiceBar::mouseExit (const juce::MouseEvent&)
{
    sendNoteOff();
}

//==============================================================================
void VoiceBar::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDeep.withAlpha (0.92f));
    g.fillRect (bounds);
    g.setColour (theme::edge);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    // Labels.
    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint);
    g.drawText ("INSTRUMENT", 14, 4, 120, 10, juce::Justification::centredLeft);

    const auto octave = (int) std::lround (processor.parameters.getRawParameterValue (params::octave)->load());
    g.setFont (theme::mono (9.0f, true));
    g.setColour (theme::cyan);
    g.drawText ("OCT " + juce::String (octave),
                214, 4, 64, 10, juce::Justification::centred);

    // Keyboard.
    const auto area = getKeyboardArea();
    const auto whiteWidth = (float) area.getWidth() / (float) whiteKeyCount;

    int whiteIndex = 0;

    for (int note = lowestNote; note <= highestNote; ++note)
    {
        if (isBlackKey (note))
            continue;

        juce::Rectangle<float> key ((float) area.getX() + (float) whiteIndex * whiteWidth,
                                    (float) area.getY(),
                                    whiteWidth - 1.0f,
                                    (float) area.getHeight());

        const bool held = note == currentNote || isSounding (note);

        g.setColour (held ? theme::cyan.withAlpha (0.55f) : juce::Colour (0xffdcd8ef));
        g.fillRoundedRectangle (key, 2.0f);
        g.setColour (theme::background.withAlpha (0.55f));
        g.drawRoundedRectangle (key.reduced (0.5f), 2.0f, 0.8f);

        ++whiteIndex;
    }

    // Black keys.
    whiteIndex = 0;

    for (int note = lowestNote; note <= highestNote; ++note)
    {
        if (isBlackKey (note))
        {
            const auto centre = (float) whiteIndex * whiteWidth;
            const auto blackWidth = whiteWidth * 0.62f;
            const auto blackHeight = (float) area.getHeight() * 0.62f;

            juce::Rectangle<float> key ((float) area.getX() + centre - blackWidth * 0.5f,
                                        (float) area.getY(),
                                        blackWidth,
                                        blackHeight);

            const bool held = note == currentNote || isSounding (note);

            g.setColour (held ? theme::violet : theme::background);
            g.fillRoundedRectangle (key, 2.0f);
            g.setColour (theme::edgeBright);
            g.drawRoundedRectangle (key.reduced (0.5f), 2.0f, 0.8f);
        }
        else
        {
            ++whiteIndex;
        }
    }

    // Octave markers on the white keys.
    g.setFont (theme::mono (6.0f));
    g.setColour (theme::background.withAlpha (0.6f));
    whiteIndex = 0;

    for (int note = lowestNote; note <= highestNote; ++note)
    {
        if (isBlackKey (note))
            continue;

        if (note % 12 == 0)
            g.drawText (noteName (note),
                        juce::Rectangle<float> ((float) area.getX() + (float) whiteIndex * whiteWidth,
                                                (float) area.getBottom() - 11.0f,
                                                whiteWidth, 10.0f).toNearestInt(),
                        juce::Justification::centred);

        ++whiteIndex;
    }

    // Voice LEDs.
    const auto voiceArea = juce::Rectangle<int> (getWidth() - 12 - 220, 10, 220, getHeight() - 20);
    const auto cellWidth = voiceArea.getWidth() / 8;

    g.setFont (theme::mono (6.5f, true));

    for (int i = 0; i < 8; ++i)
    {
        const auto note = processor.getVoiceNote (i);
        const auto level = processor.getVoiceLevel (i);

        auto cell = voiceArea.withX (voiceArea.getX() + i * cellWidth).withWidth (cellWidth).reduced (2, 3);

        g.setColour (theme::backgroundLow);
        g.fillRoundedRectangle (cell.toFloat(), 2.0f);
        g.setColour (note >= 0 ? theme::cyan.withAlpha (0.35f + 0.65f * juce::jlimit (0.0f, 1.0f, level))
                               : theme::edge);
        g.drawRoundedRectangle (cell.toFloat().reduced (0.5f), 2.0f, 1.0f);

        if (note >= 0)
        {
            g.setColour (theme::cyan.withAlpha (0.25f + 0.55f * juce::jlimit (0.0f, 1.0f, level * 4.0f)));
            g.fillRoundedRectangle (cell.toFloat().reduced (1.0f), 1.5f);

            g.setColour (theme::text.withAlpha (0.85f));
            g.drawText (noteName (note), cell, juce::Justification::centred);
        }
    }
}

void VoiceBar::resized()
{
    const int y = 21;
    holdButton.setBounds (14, y, 64, 26);
    droneButton.setBounds (82, y, 66, 26);
    panicButton.setBounds (152, y, 58, 26);

    octaveDownButton.setBounds (220, y + 2, 20, 22);
    octaveUpButton.setBounds (246, y + 2, 20, 22);
}

void VoiceBar::refresh()
{
    repaint();
}

} // namespace acna
