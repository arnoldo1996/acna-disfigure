#pragma once

#include "Core/AudioSource.h"
#include "Core/EditHistory.h"
#include "Core/EngineParameters.h"
#include "Core/PeakCache.h"
#include "Core/RegionManager.h"
#include "Audio/AudioEngine.h"
#include "DSP/Analysis/DecomposeJob.h"
#include "DSP/Analysis/SpectralAnalysis.h"
#include "DSP/Granular/GranularEngine.h"
#include "DSP/Matrix/EffectsRack.h"
#include "DSP/Matrix/GraphRack.h"
#include "DSP/Matrix/ModMatrix.h"
#include "DSP/Spectral/SpectralProcessor.h"
#include "DSP/Spectral/SpectralRegionEditor.h"
#include "DSP/Stretch/StretchEngine.h"
#include "ParameterIDs.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>
#include <functional>
#include <memory>

using acna::AudioEngine;
using acna::AudioSourcePtr;
using acna::DecomposeJob;
using acna::EditHistory;
using acna::EffectsRack;
using acna::EngineParameters;
using acna::GraphRack;
using acna::GranularEngine;
using acna::LayerSet;
using acna::ModMatrix;
using acna::PeakCache;
using acna::Region;
using acna::RegionManager;
using acna::SampleBufferPtr;
using acna::SourceManager;
using acna::SpectralOperation;
using acna::SpectralProcessor;
using acna::SpectralSelection;
using acna::SpectralImage;
using acna::StretchSettings;
using acna::TimeSelection;

namespace acna { class StretchRenderJob; }

//==============================================================================
/** ACNA DISFIGURE.

    Message-thread responsibilities (import, edits, undo, rendering) are kept
    apart from the audio callback, which only reads an immutable buffer snapshot
    through AudioEngine. The editor talks to this class and never to the DSP
    internals directly.
*/
class AcnaAudioProcessor final : public juce::AudioProcessor,
                                 private juce::Timer
{
public:
    AcnaAudioProcessor();
    ~AcnaAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ACNA DISFIGURE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState parameters;
    juce::UndoManager& getUndoManager() noexcept { return undoManager; }

    //==========================================================================
    // Source + working copy
    bool loadSourceFile (const juce::File& file, juce::String& error);
    void loadSourceFromBuffer (const juce::String& name,
                               juce::AudioBuffer<float> audio,
                               double sampleRate);

    bool hasSource() const noexcept { return source != nullptr; }
    const AudioSourcePtr& getSource() const noexcept { return source; }
    juce::String getSourceName() const;
    juce::String getSourceDescription() const;
    double getWorkingSampleRate() const;
    int64_t getWorkingLength() const;
    double getWorkingLengthSeconds() const;
    SampleBufferPtr getWorkingBuffer() const;

    //==========================================================================
    // Selection and regions
    RegionManager& getRegions() noexcept { return regions; }
    const RegionManager& getRegions() const noexcept { return regions; }

    void setSelection (TimeSelection selection);
    void setSelectionSeconds (double start, double end);
    void selectAll();
    TimeSelection getSelection() const noexcept { return regions.getSelection(); }
    int addRegionFromSelection();
    juce::String getSelectionDescription() const;
    //==========================================================================
    // Destructive waveform editing
    bool reverseSelection();
    bool silenceSelection();
    bool fadeSelection (bool fadeIn);
    bool normalizeSelection();
    bool trimToSelection();
    bool deleteSelection();
    bool duplicateSelection();
    bool resampleWorkingBuffer (double newSampleRate);

    bool undo();
    bool redo();
    juce::String getUndoLabel() const;
    juce::String getRedoLabel() const;

    //==========================================================================
    // Stretch engine
    StretchSettings getStretchSettings() const;
    void applyStretchSettings (const StretchSettings& settings);
    bool startStretchRender();
    void cancelStretchRender();
    bool isRenderingStretch() const noexcept { return renderJob != nullptr; }
    float getRenderProgress() const noexcept;
    juce::String getLastRenderMessage() const { return lastRenderMessage; }
    bool hasRenderMessage() const noexcept { return renderMessagePending.load(); }
    juce::String consumeRenderMessage();

    //==========================================================================
    // Playback / presentation
    AudioEngine& getAudioEngine() noexcept { return engine; }
    const AudioEngine& getAudioEngine() const noexcept { return engine; }
    const PeakCache& getPeakCache() const noexcept { return peakCache; }
    const SpectralImage& getSpectralImage() const noexcept { return spectralImage; }

    void togglePlayback();
    void stopPlayback();

    //==========================================================================
    // Instrument
    GranularEngine& getGranularEngine() noexcept { return granular; }
    const GranularEngine& getGranularEngine() const noexcept { return granular; }
    const GranularEngine& getUiEngine() const noexcept;

    int getActiveVoiceCount() const;
    int getVoiceNote (int index) const;
    float getVoiceLevel (int index) const;
    float getEnvelopeLevel() const noexcept { return envelopeLevel.load (std::memory_order_relaxed); }
    float getSpectralFreezeEnergy() const noexcept { return spectralStage.getFrozenEnergy(); }
    float getLfoValue (int index) const noexcept;
    float getRandomValue() const noexcept;

    bool isHoldEnabled() const;
    void setHoldEnabled (bool enabled);
    bool isDroneEnabled() const;
    void setDroneEnabled (bool enabled);
    bool isEffectMode() const;
    void panic();

    /** The current effective parameters (after macros and velocity mapping). */
    EngineParameters getEngineParameters() const;

    //==========================================================================
    // Recombination layers
    bool startDecomposition();
    void cancelDecomposition();
    bool hasLayers() const noexcept { return layers.isValid(); }
    bool isDecomposing() const noexcept { return decomposeJob != nullptr; }
    float getDecomposeProgress() const noexcept;
    juce::String getLayerStatus() const { return layerStatus; }
    const LayerSet& getLayers() const noexcept { return layers; }

    //==========================================================================
    // MIDI learn
    static constexpr int numMidiLearnTargets = 6;
    void beginMidiLearn (int targetIndex);
    int getMidiLearnTarget() const noexcept { return midiLearnTarget.load(); }
    int getMappedCc (int targetIndex) const;
    static juce::String getMidiTargetName (int targetIndex);

    //==========================================================================
    // User presets
    static juce::File getUserPresetRoot();
    static juce::File getUserPresetDirectory();
    juce::Array<juce::File> getUserPresetFiles() const;
    bool saveUserPreset (const juce::File& file, juce::String& error);
    bool loadUserPreset (const juce::File& file, juce::String& error);

    //==========================================================================
    // Spectral band editing
    const SpectralSelection& getSpectralSelection() const noexcept { return spectralSelection; }
    void setSpectralSelection (const SpectralSelection& selection);
    void clearSpectralSelection();
    bool applySpectralEdit (SpectralOperation operation, float gainDecibels = -12.0f);

    /** Thread-safe: the on-screen keyboard posts here; the audio thread drains it. */
    void postMidiMessage (const juce::MidiMessage& message);

    juce::ChangeBroadcaster& getChangeBroadcaster() noexcept { return changes; }
    void notifyStateChanged();

    juce::String getStatusMessage() const { return statusMessage; }
    float getCpuLoad() const noexcept { return cpuLoad.load (std::memory_order_relaxed); }
    int getActiveEngine() const noexcept { return activeEngine.load (std::memory_order_relaxed); }
    void setActiveEngine (int engineIndex);
    juce::String getBuildVersion() const { return "08.1"; }

private:
    //==========================================================================
    void timerCallback() override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

public:
    /** Sets a parameter from a real-world value (used by patches and tests). */
    void setParameterRealValue (const juce::String& id, float value);

private:

    void publishWorkingBuffer (SampleBufferPtr buffer, TimeSelection selection,
                               const juce::String& label, bool commitToHistory);
    void applyHistoryState();
    void rebuildAnalysis();
    void updateStatus (const juce::String& message);
    void pollRenderJob();
    void handleMidiBuffer (const juce::MidiBuffer& midi, const EngineParameters& parameters);
    EngineParameters readEngineParameters() const;

    void applyLayerRouting();
    void ensureLayerEngines();
    void forwardToEngines (const std::function<void (GranularEngine&)>& action);
    void applyPendingMidiLearn();
    void pollDecomposeJob();
    void triggerNote (int midiChannel, int midiNote, float velocity, int chordModeValue);
    void releaseNote (int midiNote);
    void processArpeggiator (int numSamples, const EngineParameters& parameters);
    void buildArpSequence (const EngineParameters& parameters);
    juce::uint32 nextArpRandom() noexcept;

    bool editSelection (const juce::String& label,
                        const std::function<void (juce::AudioBuffer<float>&, int64_t, int64_t)>& operation);

    juce::ChangeBroadcaster changes;
    AudioEngine engine;
    SourceManager sources;

    GranularEngine granular;
    SpectralProcessor spectralStage;
    EffectsRack effects;
    GraphRack graphRack;
    ModMatrix modMatrix;

    juce::MidiMessageCollector midiCollector;
    juce::MidiBuffer collectedMidi;
    std::array<bool, 128> latchedNotes {};
    bool lastHoldState = false;

    std::array<bool, 128> arpNotes {};
    std::array<std::array<int, 6>, 128> chordNotes {};
    std::array<int, 128> chordCount {};
    std::array<int, 512> arpSequence {};
    int arpSequenceCount = 0;
    int arpStep = 0;
    int arpDirection = 1;
    int arpCurrentNote = -1;
    double arpSamplesToStep = 0.0;
    double arpSamplesToOff = 0.0;
    bool lastArpState = false;
    juce::uint32 arpRandomState = 0x9e3779b9u;

    std::atomic<float> pitchBendSemitones { 0.0f };

    juce::AudioBuffer<float> inputScratch;

    std::atomic<float> envelopeLevel { 0.0f };
    std::atomic<float> lastVelocity { 0.0f };
    std::atomic<float> modWheel { 0.0f };
    std::atomic<float> envelopeForMod { 0.0f };

    std::array<std::atomic<int>, numMidiLearnTargets> midiCc {};
    std::array<std::atomic<int>, numMidiLearnTargets> pendingMidiCc {};
    std::atomic<int> midiLearnTarget { 0 };

    AudioSourcePtr source;
    std::atomic<SampleBufferPtr> workingBuffer;
    EditHistory history;
    RegionManager regions;
    PeakCache peakCache;
    SpectralImage spectralImage;

    SpectralSelection spectralSelection;
    LayerSet layers;
    std::array<std::unique_ptr<GranularEngine>, 3> layerEngines;
    std::atomic<bool> usingLayerEngines { false };
    std::unique_ptr<DecomposeJob> decomposeJob;
    juce::String layerStatus { "FULL SOURCE / NOT DECOMPOSED" };
    int lastLayerMode = -1;

    std::unique_ptr<acna::StretchRenderJob> renderJob;
    juce::String lastRenderMessage;
    std::atomic<bool> renderMessagePending { false };
    TimeSelection pendingRenderSelection;
    juce::uint64 pendingRenderGeneration = 0;
    juce::uint64 bufferGeneration = 0;

    juce::String statusMessage;
    std::atomic<int> activeEngine { 0 };
    bool lastLoopState = false;

    std::atomic<float> cpuLoad { 0.0f };
    std::atomic<float> inputPeak { 0.0f };
    std::atomic<float> outputPeak { 0.0f };
    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcnaAudioProcessor)
};
