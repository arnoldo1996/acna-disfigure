#include "EnginePanels.h"

#include "AcnaTheme.h"

#include <cmath>

namespace acna
{

namespace
{
    juce::String percentText (double value, int decimals = 0)
    {
        return juce::String (juce::roundToInt (value * 100.0)) + "%";
    }

    juce::String signedText (double value, int decimals, const juce::String& suffix)
    {
        const auto text = juce::String (std::abs (value), decimals);
        return (value > 0.0001 ? "+" + text : value < -0.0001 ? "-" + text : juce::String ("0"))
             + suffix;
    }

    juce::String noteLabel (int note)
    {
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

        if (note < 0)
            return "--";

        return juce::String (names[note % 12]) + juce::String (note / 12 - 1);
    }

    void drawSection (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title,
                      juce::Colour colour, juce::Colour textColour = theme::faint)
    {
        g.setFont (theme::mono (7.5f, true));
        g.setColour (textColour.brighter (0.3f));
        g.drawText (title, area, juce::Justification::centredLeft);

        g.setColour (colour.withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float> ((float) area.getX(), (float) area.getBottom() - 1.0f,
                                            (float) area.getWidth(), 1.0f));
    }

    void configureKnob (LabeledKnob& knob, juce::Colour accent,
                        std::function<juce::String (double)> readout)
    {
        knob.setAccentColour (accent);
        knob.setReadout (std::move (readout));
    }
}

//==============================================================================
PlayPanel::PlayPanel (AcnaAudioProcessor& owner)
    : EngineSubPanel (owner)
{
    configureKnob (morphKnob, theme::violetBright, [] (double v) { return percentText (v); });
    configureKnob (freezeKnob, theme::cyan, [] (double v) { return percentText (v); });
    configureKnob (toneKnob, theme::amber, [] (double v) { return percentText (v); });
    configureKnob (spaceKnob, theme::pink, [] (double v) { return percentText (v); });

    for (auto* knob : { &morphKnob, &freezeKnob, &toneKnob, &spaceKnob })
        addAndMakeVisible (knob);

    attach (morphKnob, params::macro1);
    attach (freezeKnob, params::macro2);
    attach (toneKnob, params::macro3);
    attach (spaceKnob, params::macro4);

    const auto voiceModes = voiceModeNames();
    const auto chords = chordModeNames();

    for (int i = 0; i < voiceModes.size(); ++i)
        voiceModeBox.addItem (voiceModes[i], i + 1);

    for (int i = 0; i < chords.size(); ++i)
        chordBox.addItem (chords[i], i + 1);

    voiceModeBox.setSelectedId (1, juce::dontSendNotification);
    chordBox.setSelectedId (1, juce::dontSendNotification);

    addAndMakeVisible (voiceModeBox);
    addAndMakeVisible (chordBox);
    attach (voiceModeBox, params::voiceMode);
    attach (chordBox, params::chordMode);

    configureKnob (unisonKnob, theme::pink, [] (double v) { return juce::String (juce::roundToInt (v)); });
    configureKnob (detuneKnob, theme::pink, [] (double v) { return juce::String (v, 1) + " ct"; });
    configureKnob (glideKnob, theme::cyan, [] (double v) { return juce::String (v, 2) + " s"; });
    configureKnob (bendKnob, theme::cyan, [] (double v) { return juce::String (v, 1) + " st"; });

    for (auto* knob : { &unisonKnob, &detuneKnob, &glideKnob, &bendKnob })
        addAndMakeVisible (knob);

    attach (unisonKnob, params::unison);
    attach (detuneKnob, params::unisonDetune);
    attach (glideKnob, params::glide);
    attach (bendKnob, params::bendRange);

    arpButton.setClickingTogglesState (true);
    arpButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    arpButton.setColour (juce::TextButton::textColourOffId, theme::amber);
    arpButton.setColour (juce::TextButton::textColourOnId, theme::background);
    addAndMakeVisible (arpButton);
    attach (arpButton, params::arpOn);

    const auto patterns = arpPatternNames();

    for (int i = 0; i < patterns.size(); ++i)
        arpPatternBox.addItem (patterns[i], i + 1);

    arpPatternBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (arpPatternBox);
    attach (arpPatternBox, params::arpPattern);

    arpLatchButton.setClickingTogglesState (true);
    arpLatchButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    arpLatchButton.setColour (juce::TextButton::textColourOffId, theme::violetBright);
    arpLatchButton.setColour (juce::TextButton::textColourOnId, theme::background);
    addAndMakeVisible (arpLatchButton);
    attach (arpLatchButton, params::arpLatch);

    configureKnob (arpRateKnob, theme::amber, [] (double v) { return juce::String (v, 1) + " Hz"; });
    configureKnob (arpOctavesKnob, theme::amber, [] (double v) { return juce::String (juce::roundToInt (v)); });
    configureKnob (arpGateKnob, theme::amber, [] (double v) { return percentText (v); });

    for (auto* knob : { &arpRateKnob, &arpOctavesKnob, &arpGateKnob })
        addAndMakeVisible (knob);

    attach (arpRateKnob, params::arpRate);
    attach (arpOctavesKnob, params::arpOctaves);
    attach (arpGateKnob, params::arpGate);

    freezeButton.setClickingTogglesState (true);
    freezeButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    freezeButton.setColour (juce::TextButton::textColourOffId, theme::violetBright);
    freezeButton.setColour (juce::TextButton::textColourOnId, theme::background);
    addAndMakeVisible (freezeButton);
    attach (freezeButton, params::spectralFreeze);

    {
        static const char* names[] { "M1", "M2", "M3", "M4", "OUT", "TIME" };

        for (int i = 0; i < 6; ++i)
        {
            auto& button = midiButtons[(size_t) i];
            button.setButtonText (names[i]);
            button.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
            button.setColour (juce::TextButton::textColourOffId, theme::cyan);
            button.setTooltip ("Click, then move a MIDI controller to map " + juce::String (names[i]));
            button.onClick = [this, i]
            {
                processor.beginMidiLearn (i + 1);
                refresh();
            };
            addAndMakeVisible (button);
        }
    }

    configureKnob (timeKnob, theme::violetBright, [] (double v) { return juce::String (v, 2) + "x"; });
    addAndMakeVisible (timeKnob);
    attach (timeKnob, params::timeStretch);

    configureKnob (inputKnob, theme::muted, [] (double v) { return percentText (v); });
    addAndMakeVisible (inputKnob);
    attach (inputKnob, params::inputLevel);
}

void PlayPanel::resized()
{
    auto area = getLocalBounds();

    area.removeFromTop (14);

    macroRect = area.removeFromTop (84);
    auto macroRow = macroRect;
    const int macroWidth = macroRow.getWidth() / 4;
    morphKnob.setBounds (macroRow.removeFromLeft (macroWidth));
    freezeKnob.setBounds (macroRow.removeFromLeft (macroWidth));
    toneKnob.setBounds (macroRow.removeFromLeft (macroWidth));
    spaceKnob.setBounds (macroRow.removeFromLeft (macroWidth));

    area.removeFromTop (14);

    voiceRect = area.removeFromTop (88);
    auto voiceContent = voiceRect.withTrimmedTop (14);
    auto voiceRow = voiceContent;
    auto modeArea = voiceRow.removeFromLeft (98).reduced (2, 0);
    voiceModeBox.setBounds (modeArea.removeFromTop (24));

    auto chordArea = voiceRow.removeFromLeft (128).reduced (2, 0);
    chordBox.setBounds (chordArea.removeFromTop (24));

    bendKnob.setBounds (voiceRow.reduced (2, 0));

    area.removeFromTop (4);

    voiceRow2Rect = area.removeFromTop (80);
    auto secondRow = voiceRow2Rect;
    const int knobWidth = secondRow.getWidth() / 3;
    unisonKnob.setBounds (secondRow.removeFromLeft (knobWidth));
    detuneKnob.setBounds (secondRow.removeFromLeft (knobWidth));
    glideKnob.setBounds (secondRow.removeFromLeft (knobWidth));

    area.removeFromTop (14);

    arpRowRect = area.removeFromTop (26);
    auto arpControls = arpRowRect;
    arpButton.setBounds (arpControls.removeFromLeft (54));
    arpControls.removeFromLeft (6);
    arpPatternBox.setBounds (arpControls.removeFromLeft (112).reduced (0, 1));
    arpControls.removeFromLeft (6);
    arpLatchButton.setBounds (arpControls.removeFromLeft (62));

    area.removeFromTop (4);

    arpRect = area.removeFromTop (80);
    auto arpKnobs = arpRect;
    const int arpWidth = arpKnobs.getWidth() / 3;
    arpRateKnob.setBounds (arpKnobs.removeFromLeft (arpWidth));
    arpOctavesKnob.setBounds (arpKnobs.removeFromLeft (arpWidth));
    arpGateKnob.setBounds (arpKnobs.removeFromLeft (arpWidth));

    area.removeFromTop (8);

    midiRect = area.removeFromTop (22);
    auto midiRow = midiRect.withTrimmedLeft (46);
    const int midiWidth = juce::jmax (28, midiRow.getWidth() / 6);

    for (int i = 0; i < 6; ++i)
        midiButtons[(size_t) i].setBounds (midiRow.removeFromLeft (midiWidth).reduced (1, 1));

    area.removeFromTop (8);

    freezeRect = area.removeFromTop (juce::jmax (48, area.getHeight()));
    auto freezeRow = freezeRect.reduced (8, 6);
    freezeButton.setBounds (freezeRow.removeFromLeft (126).removeFromTop (28));
    freezeRow.removeFromLeft (4);
    timeKnob.setBounds (freezeRow.removeFromLeft (66));

    inputKnob.setBounds (freezeRow.removeFromRight (66));
}

void PlayPanel::refresh()
{
    static const char* names[] { "M1", "M2", "M3", "M4", "OUT", "TIME" };
    const auto learning = processor.getMidiLearnTarget();

    for (int i = 0; i < 6; ++i)
    {
        const auto cc = processor.getMappedCc (i);
        juce::String text = names[i];

        if (learning == i + 1)
            text = "LEARN";
        else if (cc >= 0)
            text = juce::String (names[i]) + " " + juce::String (cc);

        midiButtons[(size_t) i].setButtonText (text);
        midiButtons[(size_t) i].setColour (juce::TextButton::textColourOffId,
                                           learning == i + 1 ? theme::amber : theme::cyan);
    }

    repaint();
}

void PlayPanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    auto title = area.removeFromTop (14);
    drawSection (g, title, "PERFORMANCE / MACROS", theme::violet);

    auto voiceTitle = voiceRect.withHeight (13);
    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("VOICE", voiceTitle, juce::Justification::centredLeft);

    g.setFont (theme::mono (6.5f, true));
    g.setColour (theme::faint);
    g.drawText ("MODE", voiceModeBox.getX(), voiceModeBox.getY() - 11, 90, 10,
                juce::Justification::centredLeft);
    g.drawText ("CHORD", chordBox.getX(), chordBox.getY() - 11, 100, 10,
                juce::Justification::centredLeft);

    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("ARPEGGIATOR", juce::Rectangle<int> (arpRowRect.getX(), arpRowRect.getY() - 13,
                                                     arpRowRect.getWidth(), 11),
                juce::Justification::centredLeft);

    g.setFont (theme::mono (6.5f, true));
    g.setColour (theme::faint);
    g.drawText ("LEARN", midiRect.getX(), midiRect.getY() + 5, 44, 12,
                juce::Justification::centredLeft);

    // Freeze card.
    g.setColour (theme::panelDeep.withAlpha (0.55f));
    g.fillRoundedRectangle (freezeRect.toFloat(), 3.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (freezeRect.toFloat().reduced (0.5f), 3.0f, 1.0f);

    auto helper = freezeRect.reduced (10, 8);
    helper.removeFromTop (32);
    helper.removeFromRight (80);

    g.setFont (theme::mono (6.5f));
    g.setColour (theme::faint);
    g.drawFittedText ("FREEZE CAPTURES THE SPECTRUM. MACROS DRIVE MORPH, SPECTRAL MIX, TONE AND SPACE.",
                      helper, juce::Justification::topLeft, 2);
}

//==============================================================================
LayersPanel::LayersPanel (AcnaAudioProcessor& owner)
    : EngineSubPanel (owner)
{
    static const juce::Colour colours[] { theme::cyan, theme::pink, theme::amber };

    for (int layer = 0; layer < 3; ++layer)
    {
        levelKnobs[(size_t) layer] = std::make_unique<LabeledKnob> ("LEVEL", 0.0, 1.0, 0.001,
                                                                    layer == 0 ? 0.85 : 0.55);
        densityKnobs[(size_t) layer] = std::make_unique<LabeledKnob> ("DENSITY", 0.1, 4.0, 0.001, 1.0);
        sizeKnobs[(size_t) layer] = std::make_unique<LabeledKnob> ("SIZE", 0.25, 4.0, 0.001, 1.0);
        pitchKnobs[(size_t) layer] = std::make_unique<LabeledKnob> ("PITCH", -24.0, 24.0, 0.01, 0.0);

        configureKnob (*levelKnobs[(size_t) layer], colours[layer], [] (double v) { return percentText (v); });
        configureKnob (*densityKnobs[(size_t) layer], colours[layer], [] (double v) { return juce::String (v, 2) + "x"; });
        configureKnob (*sizeKnobs[(size_t) layer], colours[layer], [] (double v) { return juce::String (v, 2) + "x"; });
        configureKnob (*pitchKnobs[(size_t) layer], colours[layer], [] (double v) { return signedText (v, 1, " st"); });

        for (auto* knob : { levelKnobs[(size_t) layer].get(), densityKnobs[(size_t) layer].get(),
                            sizeKnobs[(size_t) layer].get(), pitchKnobs[(size_t) layer].get() })
            addAndMakeVisible (*knob);

        attach (*levelKnobs[(size_t) layer], params::layerLevel[layer]);
        attach (*densityKnobs[(size_t) layer], params::layerDensity[layer]);
        attach (*sizeKnobs[(size_t) layer], params::layerSize[layer]);
        attach (*pitchKnobs[(size_t) layer], params::layerPitch[layer]);
    }

    decomposeButton.setColour (juce::TextButton::buttonColourId, theme::violetDeep.withAlpha (0.45f));
    decomposeButton.setColour (juce::TextButton::textColourOffId, theme::violetBright);
    decomposeButton.onClick = [this]
    {
        processor.startDecomposition();
        refresh();
    };
    addAndMakeVisible (decomposeButton);
}

void LayersPanel::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (54);
    decomposeButton.setBounds (header.removeFromLeft (120).removeFromTop (26));
    statusRect = header;

    area.removeFromTop (4);

    for (int layer = 0; layer < 3; ++layer)
    {
        rowRects[(size_t) layer] = area.removeFromTop (juce::jmin (100, area.getHeight() / (3 - layer)));
        auto row = rowRects[(size_t) layer].withTrimmedTop (14).withTrimmedLeft (4);

        const int width = row.getWidth() / 4;
        levelKnobs[(size_t) layer]->setBounds (row.removeFromLeft (width));
        densityKnobs[(size_t) layer]->setBounds (row.removeFromLeft (width));
        sizeKnobs[(size_t) layer]->setBounds (row.removeFromLeft (width));
        pitchKnobs[(size_t) layer]->setBounds (row.removeFromLeft (width));
    }
}

void LayersPanel::refresh()
{
    repaint();
}

void LayersPanel::paint (juce::Graphics& g)
{
    static const char* names[] { "HARMONIC", "NOISE", "TRANSIENT" };
    static const juce::Colour colours[] { theme::cyan, theme::pink, theme::amber };

    auto area = getLocalBounds();
    drawSection (g, area.removeFromTop (14), "RECOMBINATION / INDEPENDENT LAYERS", theme::violet);

    auto status = statusRect.withTrimmedLeft (juce::jmax (0, statusRect.getWidth() - 178));

    g.setFont (theme::mono (6.5f));
    g.setColour (processor.hasLayers() ? theme::cyan : theme::faint);

    juce::String text = processor.getLayerStatus();

    if (processor.isDecomposing())
        text = "DECOMPOSING " + juce::String (juce::roundToInt (processor.getDecomposeProgress() * 100.0f)) + "%";

    g.drawFittedText (text, status, juce::Justification::centredRight, 2);

    for (int layer = 0; layer < 3; ++layer)
    {
        const auto row = rowRects[(size_t) layer];

        g.setFont (theme::mono (7.0f, true));
        g.setColour (colours[layer].withAlpha (0.9f));
        g.drawText (names[layer], row.getX() + 4, row.getY() + 1, 120, 11,
                    juce::Justification::centredLeft);

        g.setColour (theme::edge);
        g.drawHorizontalLine (row.getBottom() - 1, (float) row.getX() + 2.0f, (float) row.getRight() - 2.0f);
    }

    g.setFont (theme::mono (6.5f));
    g.setColour (theme::faint);
    g.drawFittedText ("EACH LAYER IS ITS OWN GRAIN ENGINE. DENSITY/SIZE MULTIPLY THE GRAIN CONTROLS; "
                      "PITCH OFFSETS THE NOTE.",
                      getLocalBounds().removeFromBottom (28).reduced (6, 2),
                      juce::Justification::topLeft, 2);
}

//==============================================================================
GrainPanel::GrainPanel (AcnaAudioProcessor& owner)
    : EngineSubPanel (owner)
{
    configureKnob (sizeKnob, theme::pink, [] (double v) { return juce::String (v, 0) + " ms"; });
    configureKnob (densityKnob, theme::pink, [] (double v) { return juce::String (v, 1) + "/s"; });
    configureKnob (positionKnob, theme::cyan, [] (double v) { return percentText (v); });
    configureKnob (spreadKnob, theme::cyan, [] (double v) { return percentText (v); });
    configureKnob (scanKnob, theme::violetBright, [] (double v) { return signedText (v, 2, "x"); });
    configureKnob (pitchKnob, theme::violetBright, [] (double v) { return signedText (v, 1, " st"); });
    configureKnob (randomKnob, theme::pink, [] (double v) { return juce::String (v, 1) + " st"; });
    configureKnob (reverseKnob, theme::cyan, [] (double v) { return percentText (v); });
    configureKnob (widthKnob, theme::violetBright, [] (double v) { return percentText (v); });
    configureKnob (inputKnob, theme::amber, [] (double v) { return percentText (v); });

    for (auto* knob : { &sizeKnob, &densityKnob, &positionKnob, &spreadKnob,
                        &scanKnob, &pitchKnob, &randomKnob, &reverseKnob, &widthKnob, &inputKnob })
        addAndMakeVisible (knob);

    attach (sizeKnob, params::grainSize);
    attach (densityKnob, params::grainDensity);
    attach (positionKnob, params::grainPosition);
    attach (spreadKnob, params::grainSpread);
    attach (scanKnob, params::grainScan);
    attach (pitchKnob, params::grainPitch);
    attach (randomKnob, params::grainPitchRandom);
    attach (reverseKnob, params::grainReverse);
    attach (widthKnob, params::grainWidth);
    attach (inputKnob, params::inputLevel);

    const auto shapes = grainShapeNames();

    for (int i = 0; i < shapes.size(); ++i)
        shapeBox.addItem (shapes[i], i + 1);

    shapeBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (shapeBox);
    attach (shapeBox, params::grainShape);

    const auto layerNames = layerModeNames();

    for (int i = 0; i < layerNames.size(); ++i)
        layerBox.addItem (layerNames[i], i + 1);

    layerBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (layerBox);
    attach (layerBox, params::layerMode);

    configureKnob (layerBlendKnob, theme::cyan, [] (double v) { return percentText (v); });
    addAndMakeVisible (layerBlendKnob);
    attach (layerBlendKnob, params::layerBlend);

    decomposeButton.setColour (juce::TextButton::buttonColourId, theme::violetDeep.withAlpha (0.45f));
    decomposeButton.setColour (juce::TextButton::textColourOffId, theme::violetBright);
    decomposeButton.onClick = [this]
    {
        processor.startDecomposition();
        refresh();
    };
    addAndMakeVisible (decomposeButton);
}

void GrainPanel::resized()
{
    auto area = getLocalBounds();

    auto title = area.removeFromTop (14);
    juce::ignoreUnused (title);
    area.removeFromTop (2);

    const int knobWidth = area.getWidth() / 4;

    auto row1 = area.removeFromTop (86);
    sizeKnob.setBounds (row1.removeFromLeft (knobWidth));
    densityKnob.setBounds (row1.removeFromLeft (knobWidth));
    positionKnob.setBounds (row1.removeFromLeft (knobWidth));
    spreadKnob.setBounds (row1.removeFromLeft (knobWidth));

    area.removeFromTop (4);

    auto row2 = area.removeFromTop (86);
    scanKnob.setBounds (row2.removeFromLeft (knobWidth));
    pitchKnob.setBounds (row2.removeFromLeft (knobWidth));
    randomKnob.setBounds (row2.removeFromLeft (knobWidth));
    reverseKnob.setBounds (row2.removeFromLeft (knobWidth));

    area.removeFromTop (4);

    auto row3 = area.removeFromTop (86);
    inputKnob.setBounds (row3.removeFromLeft (knobWidth));
    widthKnob.setBounds (row3.removeFromLeft (knobWidth));
    auto shapeArea = row3.reduced (4, 0);
    shapeArea.removeFromTop (18);
    shapeBox.setBounds (shapeArea.removeFromTop (26).withTrimmedRight (4));

    area.removeFromTop (8);

    layerRowRect = area.removeFromTop (66);
    auto layerRow = layerRowRect;
    auto layerComboArea = layerRow.removeFromLeft (112).reduced (2, 0);
    layerComboArea.removeFromTop (18);
    layerBox.setBounds (layerComboArea.removeFromTop (24));

    layerRow.removeFromLeft (4);
    layerBlendKnob.setBounds (layerRow.removeFromLeft (66));

    layerRow.removeFromLeft (4);
    auto decomposeArea = layerRow.removeFromLeft (104).reduced (2, 0);
    decomposeArea.removeFromTop (20);
    decomposeButton.setBounds (decomposeArea.removeFromTop (26));

    area.removeFromTop (4);
    scopeRect = area.removeFromTop (juce::jmax (110, area.getHeight() - 2));
    juce::ignoreUnused (cloudRect);
}

void GrainPanel::refresh()
{
    repaint();
}

void GrainPanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    auto title = area.removeFromTop (14);
    drawSection (g, title, "GRAIN CLOUD / THE INSTRUMENT BODY", theme::pink);

    // Scope card.
    g.setColour (theme::panelDeep.withAlpha (0.55f));
    g.fillRoundedRectangle (scopeRect.toFloat(), 3.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (scopeRect.toFloat().reduced (0.5f), 3.0f, 1.0f);

    auto inner = scopeRect.reduced (9, 6);

    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.25f));
    g.drawText ("VOICES  /  " + juce::String (processor.getActiveVoiceCount()) + " ACTIVE",
                inner.removeFromTop (11), juce::Justification::centredLeft);

    const auto envelope = juce::jlimit (0.0f, 1.0f, processor.getEnvelopeLevel() * 3.0f);

    g.setColour (theme::edge);
    g.fillRect (juce::Rectangle<float> ((float) inner.getX(), (float) inner.getY(), (float) inner.getWidth(), 2.0f));
    g.setColour (theme::cyan);
    g.fillRect (juce::Rectangle<float> ((float) inner.getX(), (float) inner.getY(),
                                        (float) inner.getWidth() * envelope, 2.0f));

    inner.removeFromTop (6);

    const int rowHeight = juce::jmax (8, inner.getHeight() / GranularEngine::maxVoices);

    for (int voice = 0; voice < GranularEngine::maxVoices; ++voice)
    {
        auto row = inner.removeFromTop (rowHeight);
        const auto note = processor.getVoiceNote (voice);
        const auto level = juce::jlimit (0.0f, 1.0f, processor.getVoiceLevel (voice) * 3.0f);

        g.setFont (theme::mono (6.5f, true));
        g.setColour (note >= 0 ? theme::cyan : theme::faint.withAlpha (0.6f));
        g.drawText (noteLabel (note), row.removeFromLeft (24), juce::Justification::centredLeft);

        auto bar = row.reduced (0, 3).toFloat();

        g.setColour (theme::backgroundLow);
        g.fillRoundedRectangle (bar, 1.0f);

        if (note >= 0)
        {
            juce::ColourGradient gradient (theme::violet, bar.getX(), bar.getY(),
                                           theme::cyan, bar.getRight(), bar.getY(), false);
            g.setGradientFill (gradient);
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (2.0f, bar.getWidth() * level)), 1.0f);
        }
    }

    // Shape label above the combo.
    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.25f));
    g.drawText ("SHAPE", shapeBox.getBounds().translated (2, -15).withHeight (11),
                juce::Justification::centredLeft);

    // Recombination layer row.
    g.setFont (theme::mono (6.5f, true));
    g.setColour (theme::faint.brighter (0.25f));
    g.drawText ("LAYER", layerBox.getBounds().translated (2, -12).withHeight (10),
                juce::Justification::centredLeft);

    auto statusArea = juce::Rectangle<int> (decomposeButton.getX(), decomposeButton.getBottom() + 3,
                                            decomposeButton.getWidth() + 40, 24);

    g.setFont (theme::mono (6.2f));
    g.setColour (processor.hasLayers() ? theme::cyan : theme::faint);

    juce::String status = processor.getLayerStatus();

    if (processor.isDecomposing())
        status = "DECOMPOSING " + juce::String (juce::roundToInt (processor.getDecomposeProgress() * 100.0f)) + "%";

    g.drawFittedText (status, statusArea.removeFromTop (12), juce::Justification::centredLeft, 1);

    if (processor.isDecomposing())
    {
        auto bar = statusArea.removeFromTop (3).toFloat();
        g.setColour (theme::edge);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (theme::cyan);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * processor.getDecomposeProgress()), 1.5f);
    }

    // Short explanation under the scope.
    if (scopeRect.getBottom() + 20 < getHeight())
    {
        g.setFont (theme::mono (6.8f));
        g.setColour (theme::faint);
        g.drawFittedText ("GRAINS READ THE WORKING BUFFER. SCAN 0 FREEZES THE POSITION; "
                          "NEGATIVE SCAN PLAYS BACKWARDS. LIVE INPUT BLENDS THE HOST SIGNAL FOR EFFECT USE.",
                          juce::Rectangle<int> (scopeRect.getX(), scopeRect.getBottom() + 6,
                                                scopeRect.getWidth(), 28),
                          juce::Justification::topLeft, 2);
    }
}

//==============================================================================
SpectralPanel::SpectralPanel (AcnaAudioProcessor& owner)
    : EngineSubPanel (owner)
{
    onButton.setClickingTogglesState (true);
    freezeButton.setClickingTogglesState (true);
    onButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    onButton.setColour (juce::TextButton::textColourOffId, theme::cyan);
    onButton.setColour (juce::TextButton::textColourOnId, theme::background);
    freezeButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    freezeButton.setColour (juce::TextButton::textColourOffId, theme::violetBright);
    freezeButton.setColour (juce::TextButton::textColourOnId, theme::background);

    addAndMakeVisible (onButton);
    addAndMakeVisible (freezeButton);
    attach (onButton, params::spectralOn);
    attach (freezeButton, params::spectralFreeze);

    configureKnob (mixKnob, theme::cyan, [] (double v) { return percentText (v); });
    configureKnob (gateKnob, theme::cyan, [] (double v) { return juce::String (v, 0) + " dB"; });
    configureKnob (shiftKnob, theme::violetBright, [] (double v) { return juce::String (v, 0) + " Hz"; });
    configureKnob (smearKnob, theme::violetBright, [] (double v) { return percentText (v); });
    configureKnob (harmonicKnob, theme::cyan, [] (double v) { return percentText (v); });
    configureKnob (tiltKnob, theme::pink, [] (double v) { return signedText (v, 1, " dB"); });

    for (auto* knob : { &mixKnob, &gateKnob, &shiftKnob, &smearKnob, &harmonicKnob, &tiltKnob })
        addAndMakeVisible (knob);

    for (auto* button : { &isolateButton, &removeBandButton, &attenuateButton })
    {
        button->setColour (juce::TextButton::buttonColourId, theme::panelDeep);
        button->setColour (juce::TextButton::textColourOffId, theme::cyan);
        addAndMakeVisible (*button);
    }

    isolateButton.onClick = [this] { processor.applySpectralEdit (SpectralOperation::isolate); refresh(); };
    removeBandButton.onClick = [this] { processor.applySpectralEdit (SpectralOperation::remove); refresh(); };
    attenuateButton.onClick = [this] { processor.applySpectralEdit (SpectralOperation::attenuate, -12.0f); refresh(); };

    attach (mixKnob, params::spectralMix);
    attach (gateKnob, params::spectralGate);
    attach (shiftKnob, params::spectralShift);
    attach (smearKnob, params::spectralSmear);
    attach (harmonicKnob, params::spectralHarmonic);
    attach (tiltKnob, params::spectralTilt);
}

void SpectralPanel::resized()
{
    auto area = getLocalBounds();

    auto title = area.removeFromTop (14);
    juce::ignoreUnused (title);
    area.removeFromTop (2);

    auto toggles = area.removeFromTop (26);
    onButton.setBounds (toggles.removeFromLeft (112));
    toggles.removeFromLeft (6);
    freezeButton.setBounds (toggles.removeFromLeft (96));

    area.removeFromTop (8);

    const int knobWidth = area.getWidth() / 3;

    auto row1 = area.removeFromTop (88);
    mixKnob.setBounds (row1.removeFromLeft (knobWidth));
    gateKnob.setBounds (row1.removeFromLeft (knobWidth));
    shiftKnob.setBounds (row1.removeFromLeft (knobWidth));

    area.removeFromTop (4);

    auto row2 = area.removeFromTop (88);
    smearKnob.setBounds (row2.removeFromLeft (knobWidth));
    harmonicKnob.setBounds (row2.removeFromLeft (knobWidth));
    tiltKnob.setBounds (row2.removeFromLeft (knobWidth));

    area.removeFromTop (10);
    bandCard = area.removeFromTop (70);
    area.removeFromTop (6);
    freezeCard = area.removeFromTop (juce::jmin (92, juce::jmax (56, area.getHeight() - 76)));
    area.removeFromTop (8);
    infoCard = area.removeFromTop (juce::jmin (66, juce::jmax (0, area.getHeight())));

    auto bandRow = bandCard.withTrimmedTop (20).reduced (8, 0);
    bandRow.removeFromTop (16);
    const int buttonWidth = (bandRow.getWidth() - 12) / 3;
    isolateButton.setBounds (bandRow.removeFromLeft (buttonWidth).removeFromTop (24));
    bandRow.removeFromLeft (6);
    removeBandButton.setBounds (bandRow.removeFromLeft (buttonWidth).removeFromTop (24));
    bandRow.removeFromLeft (6);
    attenuateButton.setBounds (bandRow.removeFromLeft (buttonWidth).removeFromTop (24));
}

void SpectralPanel::refresh()
{
    const auto valid = processor.getSpectralSelection().isValid();

    isolateButton.setEnabled (valid);
    removeBandButton.setEnabled (valid);
    attenuateButton.setEnabled (valid);

    repaint();
}

void SpectralPanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    auto title = area.removeFromTop (14);
    drawSection (g, title, "SPECTRAL STAGE / STFT 2048", theme::cyan);

    // Band editing card.
    g.setColour (theme::panelDeep.withAlpha (0.55f));
    g.fillRoundedRectangle (bandCard.toFloat(), 3.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (bandCard.toFloat().reduced (0.5f), 3.0f, 1.0f);

    auto bandText = bandCard.reduced (9, 6);
    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::cyan.withAlpha (0.85f));
    g.drawText ("BAND EDIT / SPECTRAL SELECTION", bandText.removeFromTop (10),
                juce::Justification::centredLeft);

    const auto band = processor.getSpectralSelection();

    g.setFont (theme::mono (6.8f));
    g.setColour (band.isValid() ? theme::text : theme::faint);

    if (band.isValid())
    {
        const auto rate = juce::jmax (1.0, processor.getWorkingSampleRate());
        g.drawText (juce::String (band.lowHz, 0) + " - " + juce::String (band.highHz, 0) + " Hz   /   "
                        + formatTimecode ((double) band.length() / rate),
                    bandText.removeFromTop (11), juce::Justification::centredLeft);
    }
    else
    {
        g.drawText ("PAINT A BAND IN SPEC VIEW (TOOLBAR: PAINT)", bandText.removeFromTop (11),
                    juce::Justification::centredLeft);
    }

    g.setColour (theme::panelDeep.withAlpha (0.55f));
    g.fillRoundedRectangle (freezeCard.toFloat(), 3.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (freezeCard.toFloat().reduced (0.5f), 3.0f, 1.0f);

    auto inner = freezeCard.reduced (10, 8);

    const bool frozen = processor.parameters.getRawParameterValue (params::spectralFreeze)->load() > 0.5f;
    const auto energy = juce::jlimit (0.0f, 1.0f, processor.getSpectralFreezeEnergy() * 4.0f);

    g.setFont (theme::mono (7.0f, true));
    g.setColour (frozen ? theme::violetBright : theme::faint);
    g.drawText (frozen ? "FROZEN SPECTRUM" : "LIVE SPECTRUM", inner.removeFromTop (11),
                juce::Justification::centredLeft);

    auto bar = inner.removeFromTop (6).toFloat();

    g.setColour (theme::backgroundLow);
    g.fillRoundedRectangle (bar, 2.0f);

    if (frozen)
    {
        juce::ColourGradient gradient (theme::violet, bar.getX(), bar.getY(),
                                       theme::cyan, bar.getRight(), bar.getY(), false);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (3.0f, bar.getWidth() * energy)), 2.0f);
    }

    inner.removeFromTop (6);

    g.setFont (theme::mono (6.8f));
    g.setColour (theme::muted);
    g.drawFittedText ("FREEZE CAPTURES THE CURRENT FRAME AND REBUILDS IT WITH A CONTINUOUS PHASE. "
                      "IT TURNS A HELD CHORD INTO AN INFINITE DRONE.",
                      inner, juce::Justification::topLeft, 3);

    g.setColour (theme::panelDeep.withAlpha (0.4f));
    g.fillRoundedRectangle (infoCard.toFloat(), 3.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (infoCard.toFloat().reduced (0.5f), 3.0f, 1.0f);

    auto info = infoCard.reduced (10, 7);

    g.setFont (theme::mono (7.0f, true));
    g.setColour (theme::faint.brighter (0.25f));
    g.drawText ("STAGE", info.removeFromTop (10), juce::Justification::centredLeft);

    g.setFont (theme::mono (6.8f));
    g.setColour (theme::muted);
    g.drawText ("2048-pt FFT  /  75% overlap  /  latency 2048 smp", info.removeFromTop (11),
                juce::Justification::centredLeft);

    const auto shift = processor.parameters.getRawParameterValue (params::spectralShift)->load();
    g.setColour (theme::faint);
    g.drawText ("SHIFT " + juce::String (shift, 0) + " Hz    GATE "
                    + juce::String (processor.parameters.getRawParameterValue (params::spectralGate)->load(), 0) + " dB",
                info.removeFromTop (11), juce::Justification::centredLeft);
}

//==============================================================================
MatrixPanel::MatrixPanel (AcnaAudioProcessor& owner)
    : EngineSubPanel (owner)
{
    fxPageButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    fxPageButton.setColour (juce::TextButton::textColourOffId, theme::amber);
    modPageButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    modPageButton.setColour (juce::TextButton::textColourOffId, theme::amber);

    addAndMakeVisible (fxPageButton);
    addAndMakeVisible (modPageButton);
    addAndMakeVisible (graphPageButton);

    fxPageButton.onClick = [this] { setPage (0); };
    modPageButton.onClick = [this] { setPage (1); };
    graphPageButton.onClick = [this] { setPage (2); };

    // FX page.
    const auto modes = filterModeNames();

    for (int i = 0; i < modes.size(); ++i)
        filterBox.addItem (modes[i], i + 1);

    filterBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (filterBox);
    attach (filterBox, params::filterMode);

    configureKnob (cutoffKnob, theme::amber, [] (double v)
    {
        return v >= 1000.0 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String (v, 0) + " Hz";
    });
    configureKnob (resonanceKnob, theme::amber, [] (double v) { return percentText (v); });
    configureKnob (driveKnob, theme::pink, [] (double v) { return juce::String (v, 1) + " dB"; });
    configureKnob (chorusKnob, theme::violetBright, [] (double v) { return percentText (v); });
    configureKnob (delayTimeKnob, theme::cyan, [] (double v) { return juce::String (v, 2) + " s"; });
    configureKnob (delayFeedbackKnob, theme::cyan, [] (double v) { return percentText (v); });
    configureKnob (delayMixKnob, theme::cyan, [] (double v) { return percentText (v); });
    configureKnob (reverbSizeKnob, theme::violetBright, [] (double v) { return percentText (v); });
    configureKnob (reverbMixKnob, theme::violetBright, [] (double v) { return percentText (v); });
    configureKnob (widthKnob, theme::cyan, [] (double v) { return juce::String (v, 2); });
    configureKnob (compressionKnob, theme::pink, [] (double v) { return percentText (v); });
    configureKnob (fxMixKnob, theme::amber, [] (double v) { return percentText (v); });
    configureKnob (parallelKnob, theme::amber, [] (double v) { return percentText (v); });

    for (auto* knob : { &cutoffKnob, &resonanceKnob, &driveKnob, &chorusKnob,
                        &delayTimeKnob, &delayFeedbackKnob, &delayMixKnob,
                        &reverbSizeKnob, &reverbMixKnob, &widthKnob,
                        &compressionKnob, &fxMixKnob, &parallelKnob })
        addAndMakeVisible (knob);

    attach (cutoffKnob, params::filterCutoff);
    attach (resonanceKnob, params::filterResonance);
    attach (driveKnob, params::drive);
    attach (chorusKnob, params::chorus);
    attach (delayTimeKnob, params::delayTime);
    attach (delayFeedbackKnob, params::delayFeedback);
    attach (delayMixKnob, params::delayMix);
    attach (reverbSizeKnob, params::reverbSize);
    attach (reverbMixKnob, params::reverbMix);
    attach (widthKnob, params::stereoWidth);
    attach (compressionKnob, params::compression);
    attach (fxMixKnob, params::fxMix);
    attach (parallelKnob, params::parallelMix);

    limiterButton.setClickingTogglesState (true);
    limiterButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    limiterButton.setColour (juce::TextButton::textColourOffId, theme::amber);
    limiterButton.setColour (juce::TextButton::textColourOnId, theme::background);
    addAndMakeVisible (limiterButton);
    attach (limiterButton, params::limiter);

    // Mod page.
    configureKnob (lfo1RateKnob, theme::cyan, [] (double v) { return juce::String (v, 2) + " Hz"; });
    configureKnob (lfo2RateKnob, theme::cyan, [] (double v) { return juce::String (v, 2) + " Hz"; });
    addAndMakeVisible (lfo1RateKnob);
    addAndMakeVisible (lfo2RateKnob);
    attach (lfo1RateKnob, params::lfo1Rate);
    attach (lfo2RateKnob, params::lfo2Rate);

    const auto shapes = lfoShapeNames();

    for (int i = 0; i < shapes.size(); ++i)
    {
        lfo1ShapeBox.addItem (shapes[i], i + 1);
        lfo2ShapeBox.addItem (shapes[i], i + 1);
    }

    lfo1ShapeBox.setSelectedId (1, juce::dontSendNotification);
    lfo2ShapeBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (lfo1ShapeBox);
    addAndMakeVisible (lfo2ShapeBox);
    attach (lfo1ShapeBox, params::lfo1Shape);
    attach (lfo2ShapeBox, params::lfo2Shape);

    const auto sources = modSourceNames();
    const auto destinations = modDestinationNames();

    for (int slot = 0; slot < numModSlots; ++slot)
    {
        for (int i = 0; i < sources.size(); ++i)
            sourceBoxes[(size_t) slot].addItem (sources[i], i + 1);

        for (int i = 0; i < destinations.size(); ++i)
            destinationBoxes[(size_t) slot].addItem (destinations[i], i + 1);

        sourceBoxes[(size_t) slot].setSelectedId (1, juce::dontSendNotification);
        destinationBoxes[(size_t) slot].setSelectedId (1, juce::dontSendNotification);

        addAndMakeVisible (sourceBoxes[(size_t) slot]);
        addAndMakeVisible (destinationBoxes[(size_t) slot]);

        attach (sourceBoxes[(size_t) slot], params::modSource[slot]);
        attach (destinationBoxes[(size_t) slot], params::modDestination[slot]);

        depthKnobs[(size_t) slot] = std::make_unique<LabeledKnob> ("DEPTH", -1.0, 1.0, 0.001, 0.0);
        configureKnob (*depthKnobs[(size_t) slot], theme::amber, [] (double v)
        {
            return signedText (v, 2, "");
        });
        addAndMakeVisible (*depthKnobs[(size_t) slot]);
        attach (*depthKnobs[(size_t) slot], params::modDepth[slot]);
    }

    graphOnButton.setClickingTogglesState (true);
    graphOnButton.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
    graphOnButton.setColour (juce::TextButton::textColourOffId, theme::amber);
    graphOnButton.setColour (juce::TextButton::textColourOnId, theme::background);
    addAndMakeVisible (graphOnButton);
    attach (graphOnButton, params::graphOn);

    for (int node = 0; node < 4; ++node)
    {
        const auto effects = juce::StringArray { "BYPASS", "FILTER", "DRIVE", "DELAY", "REVERB", "WIDTH", "COMPRESS" };
        const auto sources = juce::StringArray { "INPUT", "A", "B", "C", "D" };

        for (int i = 0; i < effects.size(); ++i)
            graphEffectBoxes[(size_t) node].addItem (effects[i], i + 1);

        for (int i = 0; i < sources.size(); ++i)
            graphSourceBoxes[(size_t) node].addItem (sources[i], i + 1);

        graphEffectBoxes[(size_t) node].setSelectedId (node == 0 ? 2 : 1, juce::dontSendNotification);
        graphSourceBoxes[(size_t) node].setSelectedId (node + 1, juce::dontSendNotification);
        addAndMakeVisible (graphEffectBoxes[(size_t) node]);
        addAndMakeVisible (graphSourceBoxes[(size_t) node]);
        attach (graphEffectBoxes[(size_t) node], params::graphEffect[node]);
        attach (graphSourceBoxes[(size_t) node], params::graphSource[node]);

        graphInputKnobs[(size_t) node] = std::make_unique<LabeledKnob> ("INPUT", 0.0, 2.0, 0.001,
                                                                        node == 0 ? 1.0 : 0.0);
        graphFeedbackKnobs[(size_t) node] = std::make_unique<LabeledKnob> ("FB", 0.0, 0.85, 0.001, 0.0);
        graphLevelKnobs[(size_t) node] = std::make_unique<LabeledKnob> ("LEVEL", 0.0, 1.5, 0.001,
                                                                        node == 0 ? 1.0 : 0.0);

        configureKnob (*graphInputKnobs[(size_t) node], theme::amber, [] (double v) { return juce::String (v, 2); });
        configureKnob (*graphFeedbackKnobs[(size_t) node], theme::pink, [] (double v) { return percentText (v); });
        configureKnob (*graphLevelKnobs[(size_t) node], theme::cyan, [] (double v) { return juce::String (v, 2); });

        for (auto* knob : { graphInputKnobs[(size_t) node].get(),
                            graphFeedbackKnobs[(size_t) node].get(),
                            graphLevelKnobs[(size_t) node].get() })
            addAndMakeVisible (*knob);

        attach (*graphInputKnobs[(size_t) node], params::graphInput[node]);
        attach (*graphFeedbackKnobs[(size_t) node], params::graphFeedback[node]);
        attach (*graphLevelKnobs[(size_t) node], params::graphLevel[node]);
    }

    setPage (0);
}

void MatrixPanel::setPage (int pageIndex)
{
    page = juce::jlimit (0, 2, pageIndex);

    fxPageButton.setToggleState (page == 0, juce::dontSendNotification);
    modPageButton.setToggleState (page == 1, juce::dontSendNotification);
    graphPageButton.setToggleState (page == 2, juce::dontSendNotification);

    const bool fx = page == 0;
    const bool mod = page == 1;
    const bool graph = page == 2;

    graphOnButton.setVisible (graph);

    for (int node = 0; node < 4; ++node)
    {
        graphEffectBoxes[(size_t) node].setVisible (graph);
        graphSourceBoxes[(size_t) node].setVisible (graph);

        if (graphInputKnobs[(size_t) node] != nullptr)
        {
            graphInputKnobs[(size_t) node]->setVisible (graph);
            graphFeedbackKnobs[(size_t) node]->setVisible (graph);
            graphLevelKnobs[(size_t) node]->setVisible (graph);
        }
    }

    filterBox.setVisible (fx);
    limiterButton.setVisible (fx);

    for (auto* knob : { &cutoffKnob, &resonanceKnob, &driveKnob, &chorusKnob,
                        &delayTimeKnob, &delayFeedbackKnob, &delayMixKnob,
                        &reverbSizeKnob, &reverbMixKnob, &widthKnob,
                        &compressionKnob, &fxMixKnob, &parallelKnob })
        knob->setVisible (fx);

    lfo1RateKnob.setVisible (mod);
    lfo2RateKnob.setVisible (mod);
    lfo1ShapeBox.setVisible (mod);
    lfo2ShapeBox.setVisible (mod);

    for (int slot = 0; slot < numModSlots; ++slot)
    {
        sourceBoxes[(size_t) slot].setVisible (mod);
        destinationBoxes[(size_t) slot].setVisible (mod);

        if (depthKnobs[(size_t) slot] != nullptr)
            depthKnobs[(size_t) slot]->setVisible (mod);
    }

    resized();
    repaint();
}

void MatrixPanel::resized()
{
    auto area = getLocalBounds();

    pageRect = area.removeFromTop (26);
    area.removeFromTop (4);

    fxPageButton.setBounds (pageRect.removeFromLeft (86));
    modPageButton.setBounds (pageRect.removeFromLeft (104));
    graphPageButton.setBounds (pageRect.removeFromLeft (82));

    if (page == 0)
        layoutFx (area);
    else if (page == 1)
        layoutMod (area);
    else
        layoutGraph (area);
}

void MatrixPanel::layoutFx (juce::Rectangle<int> area)
{
    const int knobWidth = area.getWidth() / 4;

    auto row1 = area.removeFromTop (86);
    auto filterArea = row1.removeFromLeft (knobWidth).reduced (2, 0);
    filterArea.removeFromTop (18);
    filterBox.setBounds (filterArea.removeFromTop (24));
    cutoffKnob.setBounds (row1.removeFromLeft (knobWidth));
    resonanceKnob.setBounds (row1.removeFromLeft (knobWidth));
    driveKnob.setBounds (row1.removeFromLeft (knobWidth));

    area.removeFromTop (2);

    auto row2 = area.removeFromTop (86);
    chorusKnob.setBounds (row2.removeFromLeft (knobWidth));
    delayTimeKnob.setBounds (row2.removeFromLeft (knobWidth));
    delayFeedbackKnob.setBounds (row2.removeFromLeft (knobWidth));
    delayMixKnob.setBounds (row2.removeFromLeft (knobWidth));

    area.removeFromTop (2);

    auto row3 = area.removeFromTop (86);
    reverbSizeKnob.setBounds (row3.removeFromLeft (knobWidth));
    reverbMixKnob.setBounds (row3.removeFromLeft (knobWidth));
    widthKnob.setBounds (row3.removeFromLeft (knobWidth));
    compressionKnob.setBounds (row3.removeFromLeft (knobWidth));

    area.removeFromTop (2);

    auto row4 = area.removeFromTop (86);
    fxMixKnob.setBounds (row4.removeFromLeft (knobWidth));
    parallelKnob.setBounds (row4.removeFromLeft (knobWidth));

    auto limiterArea = row4.removeFromLeft (knobWidth).reduced (4, 0);
    limiterArea.removeFromTop (22);
    limiterButton.setBounds (limiterArea.removeFromTop (24));

    fxInfoRect = area;
}

void MatrixPanel::layoutMod (juce::Rectangle<int> area)
{
    auto lfoRow = area.removeFromTop (78);

    const int cellWidth = lfoRow.getWidth() / 2;
    auto leftCell = lfoRow.removeFromLeft (cellWidth);
    auto rightCell = lfoRow.removeFromLeft (cellWidth);

    auto leftKnob = leftCell.removeFromLeft (62);
    lfo1RateKnob.setBounds (leftKnob);
    auto leftCombo = leftCell.reduced (4, 0);
    leftCombo.removeFromTop (26);
    lfo1ShapeBox.setBounds (leftCombo.removeFromTop (24));

    auto rightKnob = rightCell.removeFromLeft (62);
    lfo2RateKnob.setBounds (rightKnob);
    auto rightCombo = rightCell.reduced (4, 0);
    rightCombo.removeFromTop (26);
    lfo2ShapeBox.setBounds (rightCombo.removeFromTop (24));

    area.removeFromTop (4);

    const int rowHeight = juce::jmax (52, area.getHeight() / numModSlots);

    for (int slot = 0; slot < numModSlots; ++slot)
    {
        auto row = area.removeFromTop (rowHeight).reduced (0, 2);

        sourceBoxes[(size_t) slot].setBounds (row.removeFromLeft (96).withTrimmedTop (8).withHeight (24));
        row.removeFromLeft (4);
        destinationBoxes[(size_t) slot].setBounds (row.removeFromLeft (124).withTrimmedTop (8).withHeight (24));
        row.removeFromLeft (4);

        if (depthKnobs[(size_t) slot] != nullptr)
            depthKnobs[(size_t) slot]->setBounds (row.removeFromLeft (62));
    }
}

void MatrixPanel::layoutGraph (juce::Rectangle<int> area)
{
    auto header = area.removeFromTop (30);
    graphOnButton.setBounds (header.removeFromLeft (96).reduced (0, 2));
    graphInfoRect = header;

    area.removeFromTop (4);

    const int rowHeight = juce::jmax (58, area.getHeight() / 4);

    for (int node = 0; node < 4; ++node)
    {
        auto row = area.removeFromTop (rowHeight).reduced (0, 2);
        row.removeFromLeft (14);

        graphEffectBoxes[(size_t) node].setBounds (row.removeFromLeft (86).withTrimmedTop (20).withHeight (22));
        row.removeFromLeft (4);
        graphSourceBoxes[(size_t) node].setBounds (row.removeFromLeft (66).withTrimmedTop (20).withHeight (22));
        row.removeFromLeft (4);

        const int width = row.getWidth() / 3;
        graphInputKnobs[(size_t) node]->setBounds (row.removeFromLeft (width));
        graphFeedbackKnobs[(size_t) node]->setBounds (row.removeFromLeft (width));
        graphLevelKnobs[(size_t) node]->setBounds (row);
    }
}

void MatrixPanel::refresh()
{
    repaint();
}

void MatrixPanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    auto title = area.removeFromTop (14);
    drawSection (g, title, page == 0 ? "MATRIX / SERIAL RACK"
                                   : page == 1 ? "MATRIX / MODULATION"
                                               : "MATRIX / ROUTING GRAPH", theme::amber);


    if (page == 0)
    {
        g.setFont (theme::mono (7.0f, true));
        g.setColour (theme::faint.brighter (0.25f));
        g.drawText ("FILTER", filterBox.getBounds().translated (2, -15).withHeight (11),
                    juce::Justification::centredLeft);

        if (fxInfoRect.getHeight() > 24)
        {
            g.setColour (theme::panelDeep.withAlpha (0.5f));
            g.fillRoundedRectangle (fxInfoRect.toFloat(), 3.0f);
            g.setColour (theme::edge);
            g.drawRoundedRectangle (fxInfoRect.toFloat().reduced (0.5f), 3.0f, 1.0f);

            auto info = fxInfoRect.reduced (9, 6);
            g.setFont (theme::mono (6.8f));
            g.setColour (theme::muted);
            g.drawFittedText ("PARALLEL BLENDS THE UNPROCESSED INSTRUMENT BACK UNDER THE RACK. "
                              "THE LIMITER IS THE LAST NODE BEFORE THE HOST.",
                              info, juce::Justification::topLeft, 3);
        }
    }
    else if (page == 1)
    {
        g.setFont (theme::mono (7.0f, true));
        g.setColour (theme::faint.brighter (0.25f));

        g.drawText ("LFO 1", lfo1RateKnob.getBounds().translated (-2, -12).withHeight (11),
                    juce::Justification::centredLeft);
        g.drawText ("LFO 2", lfo2RateKnob.getBounds().translated (-2, -12).withHeight (11),
                    juce::Justification::centredLeft);

        // Column headers for the slots.
        if (numModSlots > 0 && sourceBoxes[0].isVisible())
        {
            const auto firstRowY = sourceBoxes[0].getY() - 10;

            g.setColour (theme::faint);
            g.drawText ("SOURCE", sourceBoxes[0].getX(), firstRowY, 92, 10,
                        juce::Justification::centredLeft);
            g.drawText ("DESTINATION", destinationBoxes[0].getX(), firstRowY, 120, 10,
                        juce::Justification::centredLeft);
        }
    }
    else
    {
        g.setColour (theme::muted);
        g.setFont (theme::mono (6.2f));
        g.drawFittedText ("NODE -> SOURCE, EFFECT, INPUT, FEEDBACK, LEVEL. LATER-NODE SOURCES USE THE "
                          "PREVIOUS BLOCK (FEEDBACK).",
                          graphInfoRect.withTrimmedLeft (juce::jmax (0, graphInfoRect.getWidth() - 220)),
                          juce::Justification::centredRight, 2);

        static const char* letters[] { "A", "B", "C", "D" };
        static const char* names[] { "EFFECT", "SOURCE", "IN", "FB", "LEVEL" };

        g.setFont (theme::mono (6.2f, true));
        g.setColour (theme::faint);

        if (graphEffectBoxes[0].isVisible())
        {
            g.drawText (names[0], graphEffectBoxes[0].getX(), graphEffectBoxes[0].getY() - 9, 80, 8,
                        juce::Justification::centredLeft);
            g.drawText (names[1], graphSourceBoxes[0].getX(), graphSourceBoxes[0].getY() - 9, 60, 8,
                        juce::Justification::centredLeft);
            g.drawText (names[2], graphInputKnobs[0]->getX(), graphInputKnobs[0]->getY() - 9, 40, 8,
                        juce::Justification::centredLeft);
            g.drawText (names[3], graphFeedbackKnobs[0]->getX(), graphFeedbackKnobs[0]->getY() - 9, 40, 8,
                        juce::Justification::centredLeft);
            g.drawText (names[4], graphLevelKnobs[0]->getX(), graphLevelKnobs[0]->getY() - 9, 40, 8,
                        juce::Justification::centredLeft);
        }

        for (int node = 0; node < 4; ++node)
        {
            g.setColour (theme::amber);
            g.setFont (theme::mono (9.0f, true));
            g.drawText (letters[node], graphEffectBoxes[(size_t) node].getX() - 13,
                        graphEffectBoxes[(size_t) node].getY() + 2, 12, 18,
                        juce::Justification::centredLeft);
        }
    }
}

} // namespace acna
