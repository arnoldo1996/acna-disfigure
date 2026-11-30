#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

#include "LabeledKnob.h"
#include "Plugin/PluginProcessor.h"

namespace acna
{

//==============================================================================
/** Shared plumbing for the engine-specific parameter panels. */
class EngineSubPanel : public juce::Component
{
public:
    explicit EngineSubPanel (AcnaAudioProcessor& p) : processor (p) {}

    virtual void refresh() {}

protected:
    void attach (LabeledKnob& knob, const char* parameterId)
    {
        sliderAttachments.push_back (
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                processor.parameters, parameterId, knob.getSlider()));
    }

    void attach (juce::ComboBox& box, const char* parameterId)
    {
        comboAttachments.push_back (
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
                processor.parameters, parameterId, box));
    }

    void attach (juce::TextButton& button, const char* parameterId)
    {
        buttonAttachments.push_back (
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                processor.parameters, parameterId, button));
    }

    AcnaAudioProcessor& processor;

    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;
};

//==============================================================================
/** Engine 00: the performance surface. This is the default view: macros,
    voice behaviour, chord memory and the arpeggiator.
*/
class PlayPanel final : public EngineSubPanel
{
public:
    explicit PlayPanel (AcnaAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;

private:
    LabeledKnob morphKnob { "MORPH", 0.0, 1.0, 0.001, 0.5 };
    LabeledKnob freezeKnob { "FREEZE", 0.0, 1.0, 0.001, 0.5 };
    LabeledKnob toneKnob { "TONE", 0.0, 1.0, 0.001, 0.5 };
    LabeledKnob spaceKnob { "SPACE", 0.0, 1.0, 0.001, 0.5 };

    juce::ComboBox voiceModeBox, chordBox;
    LabeledKnob unisonKnob { "UNISON", 1.0, 4.0, 1.0, 1.0 };
    LabeledKnob detuneKnob { "DETUNE", 0.0, 30.0, 0.1, 8.0 };
    LabeledKnob glideKnob { "GLIDE", 0.0, 5.0, 0.001, 0.0 };
    LabeledKnob bendKnob { "BEND", 0.0, 24.0, 0.1, 2.0 };

    juce::TextButton arpButton { "ARP" };
    juce::ComboBox arpPatternBox;
    juce::TextButton arpLatchButton { "LATCH" };
    LabeledKnob arpRateKnob { "RATE", 0.5, 20.0, 0.01, 6.0 };
    LabeledKnob arpOctavesKnob { "OCTAVES", 1.0, 3.0, 1.0, 1.0 };
    LabeledKnob arpGateKnob { "GATE", 0.05, 1.0, 0.001, 0.65 };

    juce::TextButton freezeButton { "FREEZE SPECTRUM" };
    LabeledKnob timeKnob { "TIME", 0.25, 50.0, 0.001, 1.0 };
    LabeledKnob inputKnob { "EXT IN", 0.0, 1.0, 0.001, 0.0 };

    std::array<juce::TextButton, 6> midiButtons;
    juce::Rectangle<int> midiRect;

    juce::Rectangle<int> macroRect, voiceRect, voiceRow2Rect, arpRect, arpRowRect, freezeRect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlayPanel)
};

//==============================================================================
/** Layer mixer: independent grain size, density, pitch and level per
    recombination layer, each rendered by its own granular engine. */
class LayersPanel final : public EngineSubPanel
{
public:
    explicit LayersPanel (AcnaAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;

private:
    std::array<std::unique_ptr<LabeledKnob>, 3> levelKnobs;
    std::array<std::unique_ptr<LabeledKnob>, 3> densityKnobs;
    std::array<std::unique_ptr<LabeledKnob>, 3> sizeKnobs;
    std::array<std::unique_ptr<LabeledKnob>, 3> pitchKnobs;

    juce::TextButton decomposeButton { "DECOMPOSE" };
    juce::Rectangle<int> statusRect;
    std::array<juce::Rectangle<int>, 3> rowRects;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayersPanel)
};

//==============================================================================
/** Engine 03: the granular cloud that is the instrument's body. */
class GrainPanel final : public EngineSubPanel
{
public:
    explicit GrainPanel (AcnaAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;

private:
    LabeledKnob sizeKnob { "GRAIN SIZE", 5.0, 500.0, 0.1, 140.0 };
    LabeledKnob densityKnob { "DENSITY", 0.1, 200.0, 0.01, 18.0 };
    LabeledKnob positionKnob { "POSITION", 0.0, 1.0, 0.001, 0.5 };
    LabeledKnob spreadKnob { "SPREAD", 0.0, 1.0, 0.001, 0.25 };
    LabeledKnob scanKnob { "SCAN", -2.0, 2.0, 0.001, 0.0 };
    LabeledKnob pitchKnob { "PITCH", -24.0, 24.0, 0.01, 0.0 };
    LabeledKnob randomKnob { "RANDOM", 0.0, 12.0, 0.01, 0.15 };
    LabeledKnob reverseKnob { "REVERSE", 0.0, 1.0, 0.001, 0.2 };
    LabeledKnob widthKnob { "WIDTH", 0.0, 1.0, 0.001, 0.5 };
    LabeledKnob inputKnob { "LIVE INPUT", 0.0, 1.0, 0.001, 0.0 };
    juce::ComboBox shapeBox;

    juce::ComboBox layerBox;
    LabeledKnob layerBlendKnob { "LAYER BLEND", 0.0, 1.0, 0.001, 0.5 };
    juce::TextButton decomposeButton { "DECOMPOSE" };

    juce::Rectangle<int> cloudRect, scopeRect, layerRowRect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrainPanel)
};

//==============================================================================
/** Engine 04: the spectral stage. */
class SpectralPanel final : public EngineSubPanel
{
public:
    explicit SpectralPanel (AcnaAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;

private:
    juce::TextButton onButton { "SPECTRAL ON" };
    juce::TextButton freezeButton { "FREEZE" };

    LabeledKnob mixKnob { "MIX", 0.0, 1.0, 0.001, 0.0 };
    LabeledKnob gateKnob { "GATE", -90.0, 0.0, 0.1, -80.0 };
    LabeledKnob shiftKnob { "SHIFT", -6000.0, 6000.0, 1.0, 0.0 };
    LabeledKnob smearKnob { "SMEAR", 0.0, 1.0, 0.001, 0.0 };
    LabeledKnob harmonicKnob { "HARMONICS", 0.0, 1.0, 0.001, 0.0 };
    LabeledKnob tiltKnob { "TILT", -18.0, 18.0, 0.1, 0.0 };

    juce::TextButton isolateButton { "ISOLATE" };
    juce::TextButton removeBandButton { "REMOVE" };
    juce::TextButton attenuateButton { "-12 dB" };

    juce::Rectangle<int> bandCard, freezeCard, infoCard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralPanel)
};

//==============================================================================
/** Engine 05: the effects rack and modulation matrix. */
class MatrixPanel final : public EngineSubPanel
{
public:
    explicit MatrixPanel (AcnaAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;

private:
    void setPage (int pageIndex);
    void layoutFx (juce::Rectangle<int> area);
    void layoutMod (juce::Rectangle<int> area);
    void layoutGraph (juce::Rectangle<int> area);

public:
    /** Used by the headless preview and by preset navigation. */
    void showPage (int pageIndex) { setPage (pageIndex); }

private:

    juce::TextButton fxPageButton { "FX CHAIN" };
    juce::TextButton modPageButton { "MODULATION" };
    juce::TextButton graphPageButton { "ROUTING" };

    int page = 0;

    // FX page.
    juce::ComboBox filterBox;
    LabeledKnob cutoffKnob { "CUTOFF", 30.0, 18000.0, 1.0, 8000.0 };
    LabeledKnob resonanceKnob { "RESONANCE", 0.0, 1.0, 0.001, 0.15 };
    LabeledKnob driveKnob { "DRIVE", 0.0, 24.0, 0.01, 3.0 };
    LabeledKnob chorusKnob { "CHORUS", 0.0, 1.0, 0.001, 0.2 };
    LabeledKnob delayTimeKnob { "DELAY", 0.01, 1.5, 0.001, 0.35 };
    LabeledKnob delayFeedbackKnob { "FEEDBACK", 0.0, 0.95, 0.001, 0.35 };
    LabeledKnob delayMixKnob { "DELAY MIX", 0.0, 1.0, 0.001, 0.15 };
    LabeledKnob reverbSizeKnob { "REVERB", 0.0, 1.0, 0.001, 0.55 };
    LabeledKnob reverbMixKnob { "REV MIX", 0.0, 1.0, 0.001, 0.3 };
    LabeledKnob widthKnob { "WIDTH", 0.0, 2.0, 0.001, 1.0 };
    LabeledKnob compressionKnob { "COMPRESS", 0.0, 1.0, 0.001, 0.2 };
    LabeledKnob fxMixKnob { "FX MIX", 0.0, 1.0, 0.001, 1.0 };
    LabeledKnob parallelKnob { "PARALLEL", 0.0, 1.0, 0.001, 0.0 };
    juce::TextButton limiterButton { "LIMITER" };

    // Mod page.
    LabeledKnob lfo1RateKnob { "LFO 1", 0.01, 30.0, 0.001, 0.12 };
    LabeledKnob lfo2RateKnob { "LFO 2", 0.01, 30.0, 0.001, 0.35 };
    juce::ComboBox lfo1ShapeBox, lfo2ShapeBox;
    std::array<juce::ComboBox, numModSlots> sourceBoxes;
    std::array<juce::ComboBox, numModSlots> destinationBoxes;
    std::array<std::unique_ptr<LabeledKnob>, numModSlots> depthKnobs;

    juce::TextButton graphOnButton { "GRAPH ON" };
    std::array<juce::ComboBox, 4> graphEffectBoxes;
    std::array<juce::ComboBox, 4> graphSourceBoxes;
    std::array<std::unique_ptr<LabeledKnob>, 4> graphInputKnobs;
    std::array<std::unique_ptr<LabeledKnob>, 4> graphFeedbackKnobs;
    std::array<std::unique_ptr<LabeledKnob>, 4> graphLevelKnobs;
    juce::Rectangle<int> graphInfoRect;

    juce::Rectangle<int> pageRect, fxInfoRect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MatrixPanel)
};

} // namespace acna
