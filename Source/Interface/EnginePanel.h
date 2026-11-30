#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>

#include "AcnaTheme.h"
#include "EnginePanels.h"
#include "LabeledKnob.h"
#include "Plugin/PluginProcessor.h"

namespace acna
{

//==============================================================================
/** Engine parameter surface. The visible panel follows the engine tab. */
class EnginePanel final : public juce::Component
{
public:
    explicit EnginePanel (AcnaAudioProcessor&);
    ~EnginePanel() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setEngine (int engineIndex);
    int getEngine() const noexcept { return engineIndex; }
    void showMatrixPage (int page);
    void showSourcePage (int page);
    void showGrainPage (int page);

    void refresh();

private:
    void layoutWavePanel (juce::Rectangle<int> area);
    void layoutStretchPanel (juce::Rectangle<int> area);
    void layoutInstrumentPanel (juce::Rectangle<int> area);

    void paintWavePanel (juce::Graphics&, juce::Rectangle<int> area);
    void paintStretchPanel (juce::Graphics&, juce::Rectangle<int> area);
    void paintSelectionBlock (juce::Graphics&, juce::Rectangle<int> area);

    juce::Rectangle<int> getContentArea() const;
    void configureButton (juce::TextButton& button, juce::Colour textColour,
                          juce::Colour background = theme::panelDeep);

    AcnaAudioProcessor& processor;
    int engineIndex = 0;

    std::array<juce::TextButton, 8> editButtons;
    juce::TextButton undoButton, redoButton, regionButton, resampleButton;
    juce::TextButton renderButton;
    juce::ComboBox resampleBox, fftBox;
    juce::Label fftLabel;

    LabeledKnob ratioKnob { "STRETCH RATIO", 1.0, 1000.0, 0.01, 8.0 };
    LabeledKnob tonalityKnob { "TONALITY", 0.0, 1.0, 0.001, 0.65 };
    LabeledKnob pitchKnob { "PITCH", -24.0, 24.0, 0.01, 0.0 };
    LabeledKnob spreadKnob { "STEREO SPREAD", 0.0, 1.0, 0.001, 0.5 };

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ratioAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tonalityAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spreadAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fftAttachment;

    juce::Rectangle<int> selectionRect, editTitleRect, resampleRect, historyRect;
    juce::Rectangle<int> renderRect, renderNoteRect, knobRow1Rect, knobRow2Rect;

    std::unique_ptr<PlayPanel> playPanel;
    std::unique_ptr<GrainPanel> grainPanel;
    std::unique_ptr<LayersPanel> layersPanel;
    std::unique_ptr<SpectralPanel> spectralPanel;
    std::unique_ptr<MatrixPanel> matrixPanel;

    juce::TextButton sourceWaveButton { "WAVE" };
    juce::TextButton sourceStretchButton { "STRETCH" };
    int sourcePage = 0;

    juce::TextButton grainCloudButton { "CLOUD" };
    juce::TextButton grainLayersButton { "LAYERS" };
    int grainPage = 0;

    double lastSampleRateShown = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnginePanel)
};

} // namespace acna
