#include "EnginePanel.h"

#include "AcnaTheme.h"

#include <cmath>

namespace acna
{

namespace
{
    constexpr int gap = 6;
    constexpr int rowHeight = 40;

    juce::Colour engineAccent (int engine)
    {
        switch (engine)
        {
            case 0:  return theme::violet;
            case 1:  return theme::cyan;
            case 2:  return theme::pink;
            case 3:  return theme::cyan;
            case 4:  return theme::amber;
            default: return theme::violet;
        }
    }

    juce::String ratioText (double value)
    {
        if (value >= 100.0)
            return juce::String (juce::roundToInt (value)) + "x";

        if (value >= 10.0)
            return juce::String (value, 1) + "x";

        return juce::String (value, 2) + "x";
    }
}

//==============================================================================
EnginePanel::EnginePanel (AcnaAudioProcessor& owner)
    : processor (owner)
{
    const juce::StringArray editNames
    {
        "REVERSE", "SILENCE", "FADE IN", "FADE OUT",
        "NORMALISE", "TRIM TO SEL", "DELETE SEL", "DUPLICATE"
    };

    for (int i = 0; i < (int) editButtons.size(); ++i)
    {
        auto& button = editButtons[(size_t) i];
        button.setButtonText (editNames[i]);
        configureButton (button, theme::text, theme::panelDeep);
        button.onClick = [this, i]
        {
            switch (i)
            {
                case 0: processor.reverseSelection(); break;
                case 1: processor.silenceSelection(); break;
                case 2: processor.fadeSelection (true); break;
                case 3: processor.fadeSelection (false); break;
                case 4: processor.normalizeSelection(); break;
                case 5: processor.trimToSelection(); break;
                case 6: processor.deleteSelection(); break;
                case 7: processor.duplicateSelection(); break;
                default: break;
            }

            refresh();
        };

        addChildComponent (button);
    }

    configureButton (undoButton, theme::violetBright);
    undoButton.onClick = [this] { processor.undo(); refresh(); };
    addChildComponent (undoButton);

    configureButton (redoButton, theme::violetBright);
    redoButton.onClick = [this] { processor.redo(); refresh(); };
    addChildComponent (redoButton);

    configureButton (regionButton, theme::cyan);
    regionButton.onClick = [this] { processor.addRegionFromSelection(); refresh(); };
    addChildComponent (regionButton);

    configureButton (resampleButton, theme::text);
    resampleButton.setButtonText ("APPLY");
    resampleButton.onClick = [this]
    {
        const auto rates = std::array<double, 4> { 44100.0, 48000.0, 88200.0, 96000.0 };
        const auto index = juce::jlimit (0, 3, resampleBox.getSelectedId() - 1);
        processor.resampleWorkingBuffer (rates[(size_t) index]);
        refresh();
    };
    addChildComponent (resampleButton);

    resampleBox.addItem ("44.1 kHz", 1);
    resampleBox.addItem ("48.0 kHz", 2);
    resampleBox.addItem ("88.2 kHz", 3);
    resampleBox.addItem ("96.0 kHz", 4);
    resampleBox.setSelectedId (2, juce::dontSendNotification);
    addChildComponent (resampleBox);

    for (int i = 0; i < params::numStretchFftChoices; ++i)
        fftBox.addItem (juce::String (params::stretchFftChoices[i]), i + 1);

    fftBox.setSelectedId (3, juce::dontSendNotification);
    addChildComponent (fftBox);

    configureButton (renderButton, theme::background, theme::violet);
    renderButton.setButtonText ("RENDER STRETCH");
    renderButton.onClick = [this]
    {
        if (processor.isRenderingStretch())
            processor.cancelStretchRender();
        else
            processor.startStretchRender();

        refresh();
    };
    addChildComponent (renderButton);

    addChildComponent (ratioKnob);
    addChildComponent (tonalityKnob);
    addChildComponent (pitchKnob);
    addChildComponent (spreadKnob);

    ratioKnob.setReadout ([] (double value) { return ratioText (value); });
    tonalityKnob.setReadout ([] (double value) { return juce::String (juce::roundToInt (value * 100.0)) + "%"; });
    pitchKnob.setReadout ([] (double value)
    {
        const auto text = juce::String (std::abs (value), 1);
        return (value > 0.05 ? "+" + text : value < -0.05 ? "-" + text : juce::String ("0.0")) + " st";
    });
    spreadKnob.setReadout ([] (double value) { return juce::String (juce::roundToInt (value * 100.0)) + "%"; });

    tonalityKnob.setAccentColour (theme::cyan);
    pitchKnob.setAccentColour (theme::pink);
    spreadKnob.setAccentColour (theme::cyanDeep.brighter (0.4f));

    ratioAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.parameters, params::stretchRatio, ratioKnob.getSlider());
    tonalityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.parameters, params::stretchTonality, tonalityKnob.getSlider());
    pitchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.parameters, params::stretchPitch, pitchKnob.getSlider());
    spreadAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.parameters, params::stretchSpread, spreadKnob.getSlider());
    fftAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.parameters, params::stretchFft, fftBox);

    grainPanel = std::make_unique<GrainPanel> (processor);
    layersPanel = std::make_unique<LayersPanel> (processor);
    spectralPanel = std::make_unique<SpectralPanel> (processor);
    matrixPanel = std::make_unique<MatrixPanel> (processor);
    playPanel = std::make_unique<PlayPanel> (processor);

    addChildComponent (*grainPanel);
    addChildComponent (*layersPanel);
    addChildComponent (*spectralPanel);
    addChildComponent (*matrixPanel);
    addChildComponent (*playPanel);

    for (auto* button : { &grainCloudButton, &grainLayersButton })
    {
        button->setColour (juce::TextButton::buttonColourId, theme::panelDeep);
        button->setColour (juce::TextButton::textColourOffId, theme::muted);
        button->setColour (juce::TextButton::textColourOnId, theme::background);
        addChildComponent (*button);
    }

    sourceWaveButton.onClick = [this] { showSourcePage (0); };
    sourceStretchButton.onClick = [this] { showSourcePage (1); };

    showSourcePage (0);

    setEngine (0);
    refresh();
}

//==============================================================================
void EnginePanel::configureButton (juce::TextButton& button, juce::Colour textColour,
                                   juce::Colour background)
{
    button.setColour (juce::TextButton::buttonColourId, background);
    button.setColour (juce::TextButton::textColourOffId, textColour);
    button.setColour (juce::TextButton::textColourOnId, theme::background);
}

void EnginePanel::setEngine (int engine)
{
    engineIndex = juce::jlimit (0, 4, engine);

    const bool source = engineIndex == 4;
    const bool wave = source && sourcePage == 0;
    const bool stretch = source && sourcePage == 1;

    for (auto& button : editButtons)
        button.setVisible (wave);

    undoButton.setVisible (wave);
    redoButton.setVisible (wave);
    regionButton.setVisible (wave);
    resampleButton.setVisible (wave);
    resampleBox.setVisible (wave);

    ratioKnob.setVisible (stretch);
    tonalityKnob.setVisible (stretch);
    pitchKnob.setVisible (stretch);
    spreadKnob.setVisible (stretch);
    fftBox.setVisible (stretch);
    renderButton.setVisible (stretch);

    sourceWaveButton.setVisible (source);
    sourceStretchButton.setVisible (source);
    sourceWaveButton.setToggleState (wave, juce::dontSendNotification);
    sourceStretchButton.setToggleState (stretch, juce::dontSendNotification);

    playPanel->setVisible (engineIndex == 0);
    grainPanel->setVisible (engineIndex == 1 && grainPage == 0);
    layersPanel->setVisible (engineIndex == 1 && grainPage == 1);
    spectralPanel->setVisible (engineIndex == 2);
    matrixPanel->setVisible (engineIndex == 3);

    grainCloudButton.setVisible (engineIndex == 1);
    grainLayersButton.setVisible (engineIndex == 1);
    grainCloudButton.setToggleState (grainPage == 0, juce::dontSendNotification);
    grainLayersButton.setToggleState (grainPage == 1, juce::dontSendNotification);

    resized();
    repaint();
}

void EnginePanel::showGrainPage (int page)
{
    grainPage = juce::jlimit (0, 1, page);

    if (engineIndex == 1)
        setEngine (1);
}

void EnginePanel::showSourcePage (int page)
{
    sourcePage = juce::jlimit (0, 1, page);

    if (engineIndex == 4)
        setEngine (4);
}

void EnginePanel::showMatrixPage (int page)
{
    if (matrixPanel != nullptr)
        matrixPanel->showPage (page);
}

void EnginePanel::refresh()
{
    const auto undoLabel = processor.getUndoLabel();
    const auto redoLabel = processor.getRedoLabel();

    undoButton.setButtonText (undoLabel.isNotEmpty() ? "UNDO  " + undoLabel : "UNDO");
    redoButton.setButtonText (redoLabel.isNotEmpty() ? "REDO  " + redoLabel : "REDO");
    undoButton.setEnabled (! undoLabel.isEmpty());
    redoButton.setEnabled (! redoLabel.isEmpty());

    regionButton.setButtonText ("MARK REGION  ("
                                + juce::String ((int) processor.getRegions().getRegions().size())
                                + ")");

    const auto rateIndex = processor.getWorkingSampleRate() > 90000.0 ? 4
                          : processor.getWorkingSampleRate() > 81000.0 ? 3
                          : processor.getWorkingSampleRate() > 46000.0 ? 2
                          : processor.getWorkingSampleRate() > 42000.0 ? 1 : 2;

    if (std::abs (processor.getWorkingSampleRate() - lastSampleRateShown) > 0.5)
    {
        lastSampleRateShown = processor.getWorkingSampleRate();
        resampleBox.setSelectedId (rateIndex, juce::dontSendNotification);
    }

    if (processor.isRenderingStretch())
    {
        renderButton.setButtonText ("RENDERING  " + juce::String (juce::roundToInt (
            processor.getRenderProgress() * 100.0f)) + "%   /   CANCEL");
        renderButton.setColour (juce::TextButton::buttonColourId, theme::violetDeep.withAlpha (0.7f));
        renderButton.setColour (juce::TextButton::textColourOffId, theme::text);
    }
    else
    {
        renderButton.setButtonText ("RENDER STRETCH");
        renderButton.setColour (juce::TextButton::buttonColourId, theme::violet);
        renderButton.setColour (juce::TextButton::textColourOffId, theme::background);
    }

    if (engineIndex == 2 && spectralPanel != nullptr)
        spectralPanel->refresh();
    else if (engineIndex == 3 && matrixPanel != nullptr)
        matrixPanel->refresh();
    else if (engineIndex == 1 && grainPanel != nullptr)
    {
        if (grainPage == 0)
            grainPanel->refresh();
        else
            layersPanel->refresh();
    }
    else if (engineIndex == 0 && playPanel != nullptr)
        playPanel->refresh();

    repaint();
}

//==============================================================================
juce::Rectangle<int> EnginePanel::getContentArea() const
{
    auto area = getLocalBounds().reduced (12, 10);
    area.removeFromTop (40);
    return area;
}

void EnginePanel::resized()
{
    auto area = getContentArea();

    if (engineIndex == 4)
    {
        sourceWaveButton.setBounds (getWidth() - 16 - 146, 8, 68, 20);
        sourceStretchButton.setBounds (getWidth() - 16 - 74, 8, 74, 20);
    }
    else if (engineIndex == 1)
    {
        grainCloudButton.setBounds (getWidth() - 16 - 140, 8, 62, 20);
        grainLayersButton.setBounds (getWidth() - 16 - 74, 8, 74, 20);
    }

    if (engineIndex == 4)
    {
        if (sourcePage == 0)
            layoutWavePanel (area);
        else
            layoutStretchPanel (area);
    }
    else
    {
        layoutInstrumentPanel (area);
    }
}

void EnginePanel::layoutWavePanel (juce::Rectangle<int> area)
{
    selectionRect = area.removeFromTop (58);
    area.removeFromTop (10);

    editTitleRect = area.removeFromTop (12);
    area.removeFromTop (gap);

    const int buttonWidth = (area.getWidth() - gap) / 2;

    for (int row = 0; row < 4; ++row)
    {
        auto rowArea = area.removeFromTop (rowHeight);
        area.removeFromTop (gap);

        for (int column = 0; column < 2; ++column)
        {
            auto cell = rowArea.removeFromLeft (buttonWidth);
            rowArea.removeFromLeft (gap);
            editButtons[(size_t) (row * 2 + column)].setBounds (cell);
        }
    }

    area.removeFromTop (4);
    resampleRect = area.removeFromTop (54);
    area.removeFromTop (10);
    historyRect = area.removeFromTop (78);

    auto resampleArea = resampleRect.withTrimmedTop (16);
    resampleBox.setBounds (resampleArea.removeFromLeft (128).removeFromTop (24));
    resampleArea.removeFromLeft (gap);
    resampleButton.setBounds (resampleArea.removeFromLeft (86).removeFromTop (24));

    auto historyArea = historyRect.withTrimmedTop (16);
    auto historyRow = historyArea.removeFromTop (24);
    const int historyWidth = (historyRow.getWidth() - gap) / 2;
    undoButton.setBounds (historyRow.removeFromLeft (historyWidth));
    historyRow.removeFromLeft (gap);
    redoButton.setBounds (historyRow.removeFromLeft (historyWidth));
    historyArea.removeFromTop (gap);
    regionButton.setBounds (historyArea.removeFromTop (24));
}

void EnginePanel::layoutStretchPanel (juce::Rectangle<int> area)
{
    selectionRect = area.removeFromTop (58);
    area.removeFromTop (10);

    knobRow1Rect = area.removeFromTop (96);
    auto row1 = knobRow1Rect;
    ratioKnob.setBounds (row1.removeFromLeft (112));
    row1.removeFromLeft (6);
    auto fftArea = row1.reduced (2, 0);
    fftArea.removeFromTop (22);
    fftBox.setBounds (fftArea.removeFromTop (26).withTrimmedRight (4));

    area.removeFromTop (6);
    knobRow2Rect = area.removeFromTop (92);

    const int knobWidth = (knobRow2Rect.getWidth() - gap * 2) / 3;
    auto row2 = knobRow2Rect;
    tonalityKnob.setBounds (row2.removeFromLeft (knobWidth));
    row2.removeFromLeft (gap);
    pitchKnob.setBounds (row2.removeFromLeft (knobWidth));
    row2.removeFromLeft (gap);
    spreadKnob.setBounds (row2.removeFromLeft (knobWidth));

    area.removeFromTop (12);
    renderRect = area.removeFromTop (44);
    renderButton.setBounds (renderRect.reduced (2));
    area.removeFromTop (4);
    renderNoteRect = area.removeFromTop (38);
}

void EnginePanel::layoutInstrumentPanel (juce::Rectangle<int> area)
{
    juce::Component* active = nullptr;

    if (engineIndex == 0)
    {
        playPanel->setBounds (area);
        return;
    }

    selectionRect = area.removeFromTop (58);
    area.removeFromTop (8);

    active = engineIndex == 1 ? (grainPage == 0 ? (juce::Component*) grainPanel.get()
                                                : (juce::Component*) layersPanel.get())
           : engineIndex == 2 ? (juce::Component*) spectralPanel.get()
                              : (juce::Component*) matrixPanel.get();

    if (active != nullptr)
        active->setBounds (area);
}

//==============================================================================
void EnginePanel::paint (juce::Graphics& g)
{
    static const juce::Colour accents[] { theme::violet, theme::pink, theme::cyan, theme::amber, theme::violet };
    static const char* titles[] { "PLAY", "GRAIN", "SPECTRAL", "MATRIX", "SOURCE" };
    static const char* indexes[] { "01", "02", "03", "04", "05" };

    const auto accent = accents[juce::jlimit (0, 4, engineIndex)];
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    juce::String title = titles[juce::jlimit (0, 4, engineIndex)];

    if (engineIndex == 4)
        title = sourcePage == 0 ? "SOURCE / WAVE" : "SOURCE / STRETCH";
    else if (engineIndex == 0)
        title = "PERFORMANCE";
    else if (engineIndex == 1 && grainPage == 1)
        title = "LAYER MIXER";
    else
        title += " ENGINE";

    theme::drawPanel (g, bounds, accent, title, indexes[juce::jlimit (0, 4, engineIndex)]);

    auto area = getContentArea();

    // Status line.
    auto statusArea = getLocalBounds().reduced (12, 10).removeFromTop (38).removeFromBottom (14);

    g.setColour (theme::cyan);
    g.fillEllipse ((float) statusArea.getX(), (float) statusArea.getCentreY() - 2.0f, 4.0f, 4.0f);

    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::muted);
    g.drawText (juce::String ("ONLINE")
                    + (processor.hasSource() ? "  /  SOURCE PRESENT" : "  /  AWAITING SOURCE")
                    + "  /  " + juce::String (processor.getActiveVoiceCount()) + " VOICES",
                statusArea.withTrimmedLeft (10), juce::Justification::centredLeft);

    if (engineIndex == 4)
    {
        if (sourcePage == 0)
            paintWavePanel (g, area);
        else
            paintStretchPanel (g, area);
    }
    else if (engineIndex >= 1)
    {
        paintSelectionBlock (g, selectionRect);
    }
}

void EnginePanel::paintSelectionBlock (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (theme::panelDeep.withAlpha (0.75f));
    g.fillRoundedRectangle (area.toFloat(), 3.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 3.0f, 1.0f);

    auto inner = area.reduced (9, 6);
    auto title = inner.removeFromTop (11);

    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("SELECTION", title, juce::Justification::centredLeft);

    const auto selection = processor.getSelection();
    const auto rate = juce::jmax (1.0, processor.getWorkingSampleRate());
    const auto rowHeightPixels = inner.getHeight() / 3;

    const juce::StringArray labels { "START", "END", "LENGTH" };
    const double values[] { (double) selection.start, (double) selection.end, (double) selection.length() };

    for (int i = 0; i < 3; ++i)
    {
        auto row = inner.removeFromTop (rowHeightPixels);

        g.setFont (theme::mono (7.5f));
        g.setColour (theme::faint);
        g.drawText (labels[i], row.removeFromLeft (52), juce::Justification::centredLeft);

        g.setFont (theme::mono (9.5f, true));
        g.setColour (i == 2 ? theme::cyan : theme::text);
        g.drawText (formatTimecode (values[i] / rate), row.removeFromLeft (78),
                    juce::Justification::centredLeft);

        g.setFont (theme::mono (7.5f));
        g.setColour (theme::faint.brighter (0.15f));
        g.drawText (juce::String ((juce::int64) values[i]) + " smp", row, juce::Justification::centredRight);
    }
}

void EnginePanel::paintWavePanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    paintSelectionBlock (g, selectionRect);

    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("DESTRUCTIVE OPERATIONS", editTitleRect, juce::Justification::centredLeft);

    g.setColour (theme::edge);
    g.drawHorizontalLine (editTitleRect.getBottom() + 1,
                          (float) editTitleRect.getX(), (float) editTitleRect.getRight());

    auto resampleLabel = resampleRect.withHeight (14);
    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("RESAMPLE WORKING COPY", resampleLabel, juce::Justification::centredLeft);

    auto historyLabel = historyRect.withHeight (14);
    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("HISTORY / REGIONS", historyLabel, juce::Justification::centredLeft);

    auto hint = getContentArea();
    hint.removeFromTop (58 + 10 + 12 + gap + 4 * (rowHeight + gap) + 4 + 54 + 10 + 78 + 8);

    if (hint.getHeight() > 60)
    {
        g.setColour (theme::panelDeep.withAlpha (0.55f));
        g.fillRoundedRectangle (hint.toFloat(), 3.0f);
        g.setColour (theme::edge);
        g.drawRoundedRectangle (hint.toFloat().reduced (0.5f), 3.0f, 1.0f);

        auto text = hint.reduced (10, 7);
        g.setFont (theme::mono (7.5f, true));
        g.setColour (theme::violet);
        g.drawText ("SPECTRAL SELECTION BRIDGE", text.removeFromTop (12),
                    juce::Justification::centredLeft);

        const auto& image = processor.getSpectralImage();
        auto strip = text.removeFromTop (juce::jmin (54, juce::jmax (24, text.getHeight() - 34)));

        if (! image.isEmpty())
        {
            const auto selection = processor.getSelection();
            const auto total = juce::jmax ((int64_t) 1, processor.getWorkingLength());
            const auto rate = juce::jmax (1.0, processor.getWorkingSampleRate());

            const auto fromColumn = juce::jlimit (0, image.columns - 1,
                                                  (int) (selection.start * image.columns / total));
            const auto toColumn = juce::jlimit (fromColumn + 1, image.columns,
                                                (int) (selection.end * image.columns / total));

            const int bars = juce::jmax (8, strip.getWidth() / 5);
            const auto barWidth = (float) strip.getWidth() / (float) bars;

            for (int bar = 0; bar < bars; ++bar)
            {
                const int column = juce::jlimit (fromColumn, toColumn - 1,
                                                 fromColumn + bar * (toColumn - fromColumn) / bars);

                float level = 0.0f;

                for (int band = 0; band < image.bands; ++band)
                    level = juce::jmax (level, image.get (column, band));

                const auto height = juce::jmax (2.0f, (float) strip.getHeight() * level);

                juce::ColourGradient barGradient (theme::cyan.withAlpha (0.85f),
                                                  (float) strip.getX() + (float) bar * barWidth,
                                                  (float) strip.getBottom(),
                                                  theme::violet.withAlpha (0.85f),
                                                  (float) strip.getX() + (float) bar * barWidth,
                                                  (float) strip.getBottom() - height, false);
                g.setGradientFill (barGradient);
                g.fillRect (juce::Rectangle<float> ((float) strip.getX() + (float) bar * barWidth + 0.5f,
                                                    (float) strip.getBottom() - height,
                                                    juce::jmax (1.0f, barWidth - 1.0f), height));
            }

            g.setFont (theme::mono (6.5f));
            g.setColour (theme::faint);
            g.drawText ("SELECTION SPECTRUM  /  " + juce::String (selection.length() / rate, 2) + " s",
                        text.removeFromTop (10), juce::Justification::centredLeft);
        }

        g.setFont (theme::mono (6.8f));
        g.setColour (theme::faint);
        g.drawFittedText ("THE SELECTION IS THE UNIT OF WORK. SWITCH TO SPEC OR SPLIT TO INSPECT IT; "
                          "FREQUENCY PAINTING LANDS WITH THE SPECTRAL ENGINE.",
                          text, juce::Justification::topLeft, 3);
    } else {
        g.setFont (theme::mono (7.0f));
        g.setColour (theme::faint);

        const juce::StringArray tips
        {
            "DRAG TO SELECT  /  SHIFT-DRAG TO EXTEND",
            "CTRL+WHEEL ZOOM  /  ALT-DRAG PAN  /  DOUBLE-CLICK ALL",
            "DROP A FILE ONTO THE WAVEFORM TO IMPORT"
        };

        auto tipArea = hint.reduced (9, 6);

        for (const auto& tip : tips)
            g.drawText (tip, tipArea.removeFromTop (12), juce::Justification::centredLeft);
    }
}

void EnginePanel::paintStretchPanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    paintSelectionBlock (g, selectionRect);

    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::faint.brighter (0.3f));
    g.drawText ("FFT WINDOW", fftBox.getBounds().translated (2, -14).withHeight (12),
                juce::Justification::centredLeft);

    g.setColour (theme::edge.withAlpha (0.7f));
    g.drawHorizontalLine (knobRow1Rect.getBottom() + 2,
                          (float) knobRow1Rect.getX(), (float) knobRow1Rect.getRight());

    // Render progress bar under the button.
    auto note = renderNoteRect;

    if (processor.isRenderingStretch())
    {
        auto bar = note.removeFromTop (6).toFloat();
        g.setColour (theme::edge);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (theme::cyan);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f,
                                                                           processor.getRenderProgress())),
                                3.0f);
    }

    g.setFont (theme::mono (7.0f));
    g.setColour (theme::faint);
    g.drawFittedText ("OFFLINE RENDER INTO THE SELECTION. THE RESULT BECOMES AN UNDOABLE EDIT; "
                      "THE ORIGINAL SOURCE STAYS UNTOUCHED.",
                      note, juce::Justification::topLeft, 3);

    auto info = area.withTrimmedTop (58 + 10 + 96 + 6 + 92 + 12 + 44 + 4 + 38 + 10);

    if (info.getHeight() > 46)
    {
        g.setColour (theme::panelDeep.withAlpha (0.55f));
        g.fillRoundedRectangle (info.toFloat(), 3.0f);
        g.setColour (theme::edge);
        g.drawRoundedRectangle (info.toFloat().reduced (0.5f), 3.0f, 1.0f);

        auto text = info.reduced (10, 7);
        g.setFont (theme::mono (7.5f, true));
        g.setColour (theme::cyan.withAlpha (0.85f));
        g.drawText ("RENDER TELEMETRY", text.removeFromTop (12),
                    juce::Justification::centredLeft);

        const auto buffer = processor.getWorkingBuffer();
        const auto memoryMb = buffer != nullptr
                                  ? (double) buffer->getNumSamples() * buffer->getNumChannels() * 4.0 / (1024.0 * 1024.0)
                                  : 0.0;

        const juce::StringArray rows
        {
            "BUFFER      " + juce::String (processor.getWorkingLengthSeconds(), 2) + " s  /  "
                + juce::String (memoryMb, 1) + " MB",
            "PEAK CACHE  " + juce::String (processor.getPeakCache().getMemoryUsage() / 1024.0, 0) + " KB",
            "HISTORY     " + juce::String (processor.getUndoLabel().isNotEmpty() ? 1 : 0) + " undo"
                + "  /  " + juce::String (processor.getRedoLabel().isNotEmpty() ? 1 : 0) + " redo",
            "LAST        " + (processor.getLastRenderMessage().isNotEmpty()
                                  ? processor.getLastRenderMessage()
                                  : juce::String ("NO RENDER YET"))
        };

        g.setFont (theme::mono (7.0f));

        for (const auto& row : rows)
        {
            g.setColour (theme::muted);
            g.drawText (row, text.removeFromTop (13), juce::Justification::centredLeft);
        }
    }
}

} // namespace acna
