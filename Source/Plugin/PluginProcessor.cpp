#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "Core/DestructiveOps.h"
#include "DSP/Stretch/StretchRenderJob.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>

using namespace acna;

namespace
{
    constexpr int stateVersion = 1;

    juce::String selectionLabel (const TimeSelection& selection, double sampleRate)
    {
        if (selection.length() <= 0)
            return "NO SELECTION";

        return formatTimecode ((double) selection.length() / sampleRate)
             + "  /  " + formatSampleCount (selection.length());
    }
}

//==============================================================================
AcnaAudioProcessor::AcnaAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, &undoManager, "PARAMETERS", createParameterLayout())
{
    history.reset (nullptr, {});
    regions.setTotalLength (0);

    for (auto& cc : midiCc)
        cc.store (-1);

    for (auto& cc : pendingMidiCc)
        cc.store (-1);
    updateStatus ("NO SOURCE / IMPORT A RECORDING TO BEGIN");
    startTimer (100);
}

AcnaAudioProcessor::~AcnaAudioProcessor()
{
    stopTimer();

    if (renderJob != nullptr)
    {
        renderJob->requestCancel();
        renderJob->stopThread (8000);
        renderJob.reset();
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout AcnaAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const char* name,
                               float minimum, float maximum, float interval,
                               float defaultValue, float skewCentre = 0.0f)
    {
        juce::NormalisableRange<float> range { minimum, maximum, interval };

        if (skewCentre > 0.0f)
            range.setSkewForCentre (skewCentre);

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, range, defaultValue));
    };

    auto addBool = [&layout] (const char* id, const char* name, bool defaultValue)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { id, 1 }, name, defaultValue));
    };

    auto addChoice = [&layout] (const char* id, const char* name,
                                const juce::StringArray& choices, int defaultIndex)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id, 1 }, name, choices, defaultIndex));
    };

    auto addInt = [&layout] (const char* id, const char* name, int minimum, int maximum, int defaultValue)
    {
        layout.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { id, 1 }, name, minimum, maximum, defaultValue));
    };

    // ---- Output -----------------------------------------------------------
    addFloat (params::masterGain, "Master Gain", -60.0f, 12.0f, 0.1f, 0.0f);
    addBool (params::loop, "Loop Selection", false);

    // ---- Instrument -------------------------------------------------------
    addFloat (params::attack, "Attack", 0.001f, 20.0f, 0.001f, 0.9f, 2.0f);
    addFloat (params::decay, "Decay", 0.001f, 20.0f, 0.001f, 1.2f, 2.0f);
    addFloat (params::sustain, "Sustain", 0.0f, 1.0f, 0.001f, 0.85f);
    addFloat (params::release, "Release", 0.005f, 30.0f, 0.001f, 3.0f, 3.0f);
    addFloat (params::glide, "Glide", 0.0f, 5.0f, 0.001f, 0.0f);
    addFloat (params::detune, "Detune", -50.0f, 50.0f, 0.1f, 0.0f);
    addInt (params::octave, "Octave", -3, 3, 0);
    addInt (params::rootNote, "Root Note", 24, 84, 60);
    addBool (params::hold, "Hold", false);
    addBool (params::drone, "Drone", false);
    addFloat (params::inputLevel, "Ext In", 0.0f, 1.0f, 0.001f, 0.0f);

    addChoice (params::voiceMode, "Voice Mode", voiceModeNames(), 0);
    addInt (params::unison, "Unison", 1, 4, 1);
    addFloat (params::unisonDetune, "Unison Detune", 0.0f, 30.0f, 0.1f, 8.0f);
    addFloat (params::bendRange, "Bend Range", 0.0f, 24.0f, 0.1f, 2.0f);
    addFloat (params::velocityAmp, "Velocity to Amp", 0.0f, 1.0f, 0.001f, 0.45f);
    addFloat (params::velocityFilter, "Velocity to Filter", 0.0f, 1.0f, 0.001f, 0.5f);
    addChoice (params::chordMode, "Chord", chordModeNames(), 0);

    addBool (params::arpOn, "Arpeggiator", false);
    addChoice (params::arpPattern, "Arp Pattern", arpPatternNames(), 0);
    addFloat (params::arpRate, "Arp Rate", 0.5f, 20.0f, 0.01f, 6.0f, 6.0f);
    addInt (params::arpOctaves, "Arp Octaves", 1, 3, 1);
    addFloat (params::arpGate, "Arp Gate", 0.05f, 1.0f, 0.001f, 0.65f);
    addBool (params::arpLatch, "Arp Latch", false);

    addFloat (params::timeStretch, "Time Stretch", 0.25f, 50.0f, 0.001f, 1.0f, 1.0f);
    addChoice (params::layerMode, "Layer", layerModeNames(), 0);
    addFloat (params::layerBlend, "Layer Blend", 0.0f, 1.0f, 0.001f, 0.5f);

    for (int layer = 0; layer < 3; ++layer)
    {
        addFloat (params::layerLevel[layer], ("Layer " + juce::String (layer + 1) + " Level").toRawUTF8(),
                  0.0f, 1.0f, 0.001f, layer == 0 ? 0.85f : 0.55f);
        addFloat (params::layerDensity[layer], ("Layer " + juce::String (layer + 1) + " Density").toRawUTF8(),
                  0.1f, 4.0f, 0.001f, 1.0f);
        addFloat (params::layerSize[layer], ("Layer " + juce::String (layer + 1) + " Size").toRawUTF8(),
                  0.25f, 4.0f, 0.001f, 1.0f);
        addFloat (params::layerPitch[layer], ("Layer " + juce::String (layer + 1) + " Pitch").toRawUTF8(),
                  -24.0f, 24.0f, 0.01f, 0.0f);
    }

    addFloat (params::macro1, "Macro 1 / Morph", 0.0f, 1.0f, 0.001f, 0.5f);
    addFloat (params::macro2, "Macro 2 / Freeze", 0.0f, 1.0f, 0.001f, 0.5f);
    addFloat (params::macro3, "Macro 3 / Tone", 0.0f, 1.0f, 0.001f, 0.5f);
    addFloat (params::macro4, "Macro 4 / Space", 0.0f, 1.0f, 0.001f, 0.5f);

    // ---- Stretch (SOURCE page) -------------------------------------------
    addFloat (params::stretchRatio, "Stretch Ratio", 1.0f, 1000.0f, 0.001f, 8.0f, 16.0f);

    juce::StringArray fftChoices;

    for (auto choice : params::stretchFftChoices)
        fftChoices.add (choice);

    addChoice (params::stretchFft, "FFT Window", fftChoices, 2);
    addFloat (params::stretchTonality, "Tonality", 0.0f, 1.0f, 0.001f, 0.65f);
    addFloat (params::stretchPitch, "Pitch", -24.0f, 24.0f, 0.01f, 0.0f);
    addFloat (params::stretchSpread, "Stereo Spread", 0.0f, 1.0f, 0.001f, 0.5f);

    // ---- Granular ---------------------------------------------------------
    addFloat (params::grainSize, "Grain Size", 5.0f, 500.0f, 0.1f, 140.0f, 80.0f);
    addFloat (params::grainDensity, "Grain Density", 0.1f, 200.0f, 0.01f, 18.0f, 20.0f);
    addFloat (params::grainPosition, "Grain Position", 0.0f, 1.0f, 0.001f, 0.5f);
    addFloat (params::grainSpread, "Position Spread", 0.0f, 1.0f, 0.001f, 0.25f);
    addFloat (params::grainScan, "Scan Speed", -2.0f, 2.0f, 0.001f, 0.0f);
    addFloat (params::grainPitch, "Grain Pitch", -24.0f, 24.0f, 0.01f, 0.0f);
    addFloat (params::grainPitchRandom, "Pitch Random", 0.0f, 12.0f, 0.01f, 0.15f);
    addFloat (params::grainReverse, "Reverse", 0.0f, 1.0f, 0.001f, 0.2f);
    addFloat (params::grainWidth, "Stereo Width", 0.0f, 1.0f, 0.001f, 0.5f);
    addChoice (params::grainShape, "Grain Shape", grainShapeNames(), 0);

    // ---- Spectral ---------------------------------------------------------
    addBool (params::spectralOn, "Spectral On", false);
    addBool (params::spectralFreeze, "Spectral Freeze", false);
    addFloat (params::spectralGate, "Spectral Gate", -90.0f, 0.0f, 0.1f, -80.0f);
    addFloat (params::spectralShift, "Spectral Shift", -6000.0f, 6000.0f, 1.0f, 0.0f);
    addFloat (params::spectralSmear, "Spectral Smear", 0.0f, 1.0f, 0.001f, 0.0f);
    addFloat (params::spectralHarmonic, "Harmonics", 0.0f, 1.0f, 0.001f, 0.0f);
    addFloat (params::spectralTilt, "Tilt", -18.0f, 18.0f, 0.1f, 0.0f);
    addFloat (params::spectralMix, "Spectral Mix", 0.0f, 1.0f, 0.001f, 0.0f);

    // ---- Matrix -----------------------------------------------------------
    addChoice (params::filterMode, "Filter Mode", filterModeNames(), 0);
    addFloat (params::filterCutoff, "Filter Cutoff", 30.0f, 18000.0f, 1.0f, 8000.0f, 900.0f);
    addFloat (params::filterResonance, "Resonance", 0.0f, 1.0f, 0.001f, 0.15f);
    addFloat (params::drive, "Drive", 0.0f, 24.0f, 0.01f, 3.0f);
    addFloat (params::chorus, "Chorus", 0.0f, 1.0f, 0.001f, 0.2f);
    addFloat (params::delayTime, "Delay Time", 0.01f, 1.5f, 0.001f, 0.35f);
    addFloat (params::delayFeedback, "Delay Feedback", 0.0f, 0.95f, 0.001f, 0.35f);
    addFloat (params::delayMix, "Delay Mix", 0.0f, 1.0f, 0.001f, 0.15f);
    addFloat (params::reverbSize, "Reverb Size", 0.0f, 1.0f, 0.001f, 0.55f);
    addFloat (params::reverbMix, "Reverb Mix", 0.0f, 1.0f, 0.001f, 0.3f);
    addFloat (params::stereoWidth, "Stereo Width", 0.0f, 2.0f, 0.001f, 1.0f);
    addFloat (params::compression, "Compression", 0.0f, 1.0f, 0.001f, 0.2f);
    addBool (params::limiter, "Limiter", true);
    addFloat (params::fxMix, "Effects Mix", 0.0f, 1.0f, 0.001f, 1.0f);
    addFloat (params::parallelMix, "Parallel", 0.0f, 1.0f, 0.001f, 0.0f);

    // ---- Routing graph ----------------------------------------------------
    addBool (params::graphOn, "Routing Graph", false);

    for (int node = 0; node < 4; ++node)
    {
        addChoice (params::graphEffect[node], ("Node " + juce::String (node + 1) + " Effect").toRawUTF8(),
                   { "BYPASS", "FILTER", "DRIVE", "DELAY", "REVERB", "WIDTH", "COMPRESS" }, node == 0 ? 1 : 0);
        addChoice (params::graphSource[node], ("Node " + juce::String (node + 1) + " Source").toRawUTF8(),
                   { "INPUT", "A", "B", "C", "D" }, node);
        addFloat (params::graphInput[node], ("Node " + juce::String (node + 1) + " Input").toRawUTF8(),
                  0.0f, 2.0f, 0.001f, node == 0 ? 1.0f : 0.0f);
        addFloat (params::graphFeedback[node], ("Node " + juce::String (node + 1) + " Feedback").toRawUTF8(),
                  0.0f, 0.85f, 0.001f, 0.0f);
        addFloat (params::graphLevel[node], ("Node " + juce::String (node + 1) + " Level").toRawUTF8(),
                  0.0f, 1.5f, 0.001f, node == 0 ? 1.0f : 0.0f);
    }

    // ---- Modulation -------------------------------------------------------
    addFloat (params::lfo1Rate, "LFO 1 Rate", 0.01f, 30.0f, 0.001f, 0.12f, 0.5f);
    addChoice (params::lfo1Shape, "LFO 1 Shape", lfoShapeNames(), 0);
    addFloat (params::lfo2Rate, "LFO 2 Rate", 0.01f, 30.0f, 0.001f, 0.35f, 0.5f);
    addChoice (params::lfo2Shape, "LFO 2 Shape", lfoShapeNames(), 0);

    const auto sources = modSourceNames();
    const auto destinations = modDestinationNames();

    for (int slot = 0; slot < numModSlots; ++slot)
    {
        addChoice (params::modSource[slot], ("Mod " + juce::String (slot + 1) + " Source").toRawUTF8(),
                   sources, slot % numModSources);
        addChoice (params::modDestination[slot], ("Mod " + juce::String (slot + 1) + " Destination").toRawUTF8(),
                   destinations, slot % numModDestinations);
        addFloat (params::modDepth[slot], ("Mod " + juce::String (slot + 1) + " Depth").toRawUTF8(),
                  -1.0f, 1.0f, 0.001f, 0.0f);
    }

    return layout;
}

//==============================================================================
void AcnaAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = juce::jmax (1000.0, sampleRate);
    currentBlockSize = juce::jmax (1, samplesPerBlock);

    engine.prepare (currentSampleRate, currentBlockSize, 2);
    engine.setBuffer (workingBuffer.load());
    engine.setLoopEnabled (parameters.getRawParameterValue (params::loop)->load() > 0.5f);
    engine.setLoopRange (regions.getSelection().length() > 0 ? regions.getSelection()
                                                             : TimeSelection { 0, engine.getLengthSamples() });

    granular.prepare (currentSampleRate, currentBlockSize, 2);
    granular.setSource (workingBuffer.load());

    for (auto& enginePointer : layerEngines)
    {
        if (enginePointer == nullptr)
            enginePointer = std::make_unique<GranularEngine>();

        enginePointer->prepare (currentSampleRate, currentBlockSize, 2);
    }

    applyLayerRouting();

    spectralStage.prepare (currentSampleRate, currentBlockSize, 2);
    effects.prepare (currentSampleRate, currentBlockSize, 2);
    graphRack.prepare (currentSampleRate, currentBlockSize, 2);
    modMatrix.prepare (currentSampleRate);

    midiCollector.reset (currentSampleRate);
    collectedMidi.ensureSize (4096);

    inputScratch.setSize (2, currentBlockSize);
    inputScratch.clear();

    setLatencySamples (spectralStage.getLatencySamples());

    inputPeak.store (0.0f);
    outputPeak.store (0.0f);
    envelopeLevel.store (0.0f);
}

void AcnaAudioProcessor::releaseResources()
{
    engine.releaseResources();
}

bool AcnaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& input = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();

    if (output != juce::AudioChannelSet::mono() && output != juce::AudioChannelSet::stereo())
        return false;

    if (input != juce::AudioChannelSet::mono()
        && input != juce::AudioChannelSet::stereo()
        && ! input.isDisabled())
        return false;

    return true;
}

//==============================================================================
void AcnaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const auto startTicks = juce::Time::getHighResolutionTicks();
    const auto numSamples = buffer.getNumSamples();

    for (int channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear (channel, 0, numSamples);

    if (numSamples <= 0)
        return;

    // ---- Capture the external input before the buffer is recycled ----------
    const auto inputChannels = juce::jmin (getTotalNumInputChannels(), inputScratch.getNumChannels());

    inputScratch.clear();
    float inputPeakValue = 0.0f;

    for (int channel = 0; channel < inputChannels; ++channel)
    {
        inputScratch.copyFrom (channel, 0, buffer, channel, 0, numSamples);
        inputPeakValue = juce::jmax (inputPeakValue, inputScratch.getMagnitude (channel, 0, numSamples));
    }

    // ---- Parameters --------------------------------------------------------
    auto engineParameters = readEngineParameters();

    // ---- MIDI: direct or through the arpeggiator ---------------------------
    const bool holdNow = engineParameters.voice.holdFlag;

    if (lastHoldState && ! holdNow)
    {
        for (int note = 0; note < 128; ++note)
        {
            if (latchedNotes[(size_t) note])
            {
                releaseNote (note);
                latchedNotes[(size_t) note] = false;
            }
        }
    }

    lastHoldState = holdNow;

    collectedMidi.clear();
    midiCollector.removeNextBlockOfMessages (collectedMidi, numSamples);
    handleMidiBuffer (midiMessages, engineParameters);
    handleMidiBuffer (collectedMidi, engineParameters);
    processArpeggiator (numSamples, engineParameters);

    // ---- Instrument --------------------------------------------------------
    granular.setVoiceMode (engineParameters.voice.voiceMode);

    for (auto& enginePointer : layerEngines)
        if (enginePointer != nullptr)
            enginePointer->setVoiceMode (engineParameters.voice.voiceMode);

    const bool droneEnabled = parameters.getRawParameterValue (params::drone)->load() > 0.5f;
    const auto droneNote = juce::jlimit (0, 127, engineParameters.voice.rootNote
                                                 + engineParameters.voice.octave * 12);

    granular.setDroneEnabled (droneEnabled);
    granular.setDroneNote (droneNote);

    for (auto& enginePointer : layerEngines)
    {
        if (enginePointer != nullptr)
        {
            enginePointer->setDroneEnabled (droneEnabled);
            enginePointer->setDroneNote (droneNote);
        }
    }

    buffer.clear();

    // Audition path: the transport plays the working buffer through the chain.
    engine.render (buffer, 0, numSamples, nullptr);

    if (usingLayerEngines.load())
    {
        const auto layerMode = juce::jlimit (0, 4, (int) std::lround (
            parameters.getRawParameterValue (params::layerMode)->load()));
        const auto blend = parameters.getRawParameterValue (params::layerBlend)->load();

        for (int layer = 0; layer < 3; ++layer)
        {
            auto level = parameters.getRawParameterValue (params::layerLevel[layer])->load();

            switch (layerMode)
            {
                case 1: level = layer == 0 ? level : 0.0f; break;
                case 2: level = layer == 1 ? level : 0.0f; break;
                case 3: level = layer == 2 ? level : 0.0f; break;
                case 4: level = layer == 0 ? level * (1.0f - blend)
                              : layer == 1 ? level * blend : 0.0f; break;
                default: break;
            }

            if (level <= 0.0005f || layerEngines[(size_t) layer] == nullptr)
                continue;

            auto parametersForLayer = engineParameters.grain;
            parametersForLayer.level = juce::jlimit (0.0f, 1.0f, level);
            parametersForLayer.density = juce::jlimit (
                0.0f, 240.0f,
                parametersForLayer.density
                    * parameters.getRawParameterValue (params::layerDensity[layer])->load());
            parametersForLayer.sizeMilliseconds = juce::jlimit (
                5.0f, 500.0f,
                parametersForLayer.sizeMilliseconds
                    * parameters.getRawParameterValue (params::layerSize[layer])->load());
            parametersForLayer.pitchSemitones = juce::jlimit (
                -24.0f, 24.0f,
                parametersForLayer.pitchSemitones
                    + parameters.getRawParameterValue (params::layerPitch[layer])->load());

            layerEngines[(size_t) layer]->render (buffer, 0, numSamples,
                                                  parametersForLayer, engineParameters.voice);
        }
    }
    else
    {
        granular.render (buffer, 0, numSamples, engineParameters.grain, engineParameters.voice);
    }

    // ---- External input ----------------------------------------------------
    const auto inputLevel = juce::jlimit (0.0f, 1.0f, engineParameters.voice.inputLevel);

    if (inputLevel > 0.0001f)
    {
        for (int channel = 0; channel < juce::jmin (buffer.getNumChannels(), inputChannels); ++channel)
            buffer.addFrom (channel, 0, inputScratch, channel, 0, numSamples, inputLevel);
    }

    // ---- Envelope follower + modulation -----------------------------------
    float rms = 0.0f;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        rms += buffer.getRMSLevel (channel, 0, numSamples);

    rms /= (float) juce::jmax (1, buffer.getNumChannels());
    envelopeLevel.store (rms, std::memory_order_relaxed);

    const auto previousEnvelope = envelopeForMod.load (std::memory_order_relaxed);
    const auto smoothed = previousEnvelope + (rms - previousEnvelope) * 0.25f;
    envelopeForMod.store (smoothed, std::memory_order_relaxed);

    const auto blockSeconds = (double) numSamples / juce::jmax (1.0, currentSampleRate);

    engineParameters = modMatrix.apply (engineParameters,
                                        (float) blockSeconds,
                                        smoothed,
                                        lastVelocity.load (std::memory_order_relaxed),
                                        modWheel.load (std::memory_order_relaxed));

    if (! engineParameters.spectral.enabled)
    {
        engineParameters.spectral.freeze = false;
        engineParameters.spectral.mix = 0.0f;
    }

    // ---- Output gain, spectral stage, matrix ------------------------------
    buffer.applyGain (decibelsToGain (parameters.getRawParameterValue (params::masterGain)->load()));

    spectralStage.process (buffer, 0, numSamples, engineParameters.spectral);

    if (engineParameters.graph.enabled)
        graphRack.process (buffer, 0, numSamples, engineParameters.matrix, engineParameters.graph);
    else
        effects.process (buffer, 0, numSamples, engineParameters.matrix);

    // ---- Meters -----------------------------------------------------------
    inputPeak.store (juce::jmax (inputPeak.load (std::memory_order_relaxed) * 0.9f, inputPeakValue),
                     std::memory_order_relaxed);
    outputPeak.store (juce::jmax (outputPeak.load (std::memory_order_relaxed) * 0.9f,
                                  buffer.getMagnitude (0, numSamples)),
                      std::memory_order_relaxed);

    const auto elapsed = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - startTicks);
    const auto usage = (float) juce::jlimit (0.0, 1.0, elapsed / juce::jmax (1.0e-9, blockSeconds));

    cpuLoad.store (cpuLoad.load (std::memory_order_relaxed) * 0.92f + usage * 0.08f,
                   std::memory_order_relaxed);
}

//==============================================================================
void AcnaAudioProcessor::triggerNote (int midiChannel, int midiNote, float velocity, int chordModeValue)
{
    if (midiNote < 0 || midiNote > 127)
        return;

    const auto& intervals = chordIntervals()[(size_t) juce::jlimit (0, 5, chordModeValue)];

    chordCount[(size_t) midiNote] = 0;

    for (auto interval : intervals)
    {
        const auto note = midiNote + interval;

        if (note > 127)
            continue;

        if (chordCount[(size_t) midiNote] < (int) chordNotes[(size_t) midiNote].size())
            chordNotes[(size_t) midiNote][(size_t) chordCount[(size_t) midiNote]++] = note;

        if (usingLayerEngines.load())
        {
            for (auto& enginePointer : layerEngines)
                if (enginePointer != nullptr)
                    enginePointer->noteOn (midiChannel, note, velocity);
        }
        else
        {
            granular.noteOn (midiChannel, note, velocity);
        }
    }

    lastVelocity.store (velocity, std::memory_order_relaxed);
}

void AcnaAudioProcessor::releaseNote (int midiNote)
{
    if (midiNote < 0 || midiNote > 127)
        return;

    const auto count = chordCount[(size_t) midiNote];

    for (int i = 0; i < count; ++i)
    {
        const auto note = chordNotes[(size_t) midiNote][(size_t) i];

        if (usingLayerEngines.load())
        {
            for (auto& enginePointer : layerEngines)
                if (enginePointer != nullptr)
                    enginePointer->noteOff (note);
        }
        else
        {
            granular.noteOff (note);
        }
    }

    chordCount[(size_t) midiNote] = 0;
}

juce::uint32 AcnaAudioProcessor::nextArpRandom() noexcept
{
    arpRandomState ^= arpRandomState << 13;
    arpRandomState ^= arpRandomState >> 17;
    arpRandomState ^= arpRandomState << 5;

    return arpRandomState;
}

void AcnaAudioProcessor::handleMidiBuffer (const juce::MidiBuffer& midi,
                                           const EngineParameters& parameters)
{
    const bool holdEnabled = parameters.voice.holdFlag;
    const bool arpEnabled = parameters.arp.enabled;
    const bool arpLatch = parameters.arp.latch;
    const auto chordModeValue = parameters.voice.chordMode;

    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();

        if (message.isNoteOn())
        {
            const auto note = message.getNoteNumber();
            const auto velocity = message.getFloatVelocity();

            if (arpEnabled)
            {
                if (arpLatch && arpNotes[(size_t) note])
                    arpNotes[(size_t) note] = false;
                else
                    arpNotes[(size_t) note] = true;

                lastVelocity.store (velocity, std::memory_order_relaxed);
            }
            else if (holdEnabled && latchedNotes[(size_t) note])
            {
                releaseNote (note);
                latchedNotes[(size_t) note] = false;
            }
            else
            {
                triggerNote (message.getChannel() - 1, note, velocity, chordModeValue);
                latchedNotes[(size_t) note] = holdEnabled;
            }
        }
        else if (message.isNoteOff())
        {
            const auto note = message.getNoteNumber();

            if (arpEnabled)
            {
                if (! arpLatch)
                    arpNotes[(size_t) note] = false;
            }
            else if (! holdEnabled)
            {
                releaseNote (note);
                latchedNotes[(size_t) note] = false;
            }
        }
        else if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            granular.allNotesOff (message.isAllSoundOff());

            for (auto& enginePointer : layerEngines)
                if (enginePointer != nullptr)
                    enginePointer->allNotesOff (message.isAllSoundOff());

            latchedNotes.fill (false);
            arpNotes.fill (false);
            chordCount.fill (0);
            arpCurrentNote = -1;
        }
        else if (message.isController())
        {
            const auto cc = message.getControllerNumber();
            const auto value = message.getControllerValue();

            const auto learning = midiLearnTarget.load();

            if (learning > 0 && learning <= numMidiLearnTargets)
            {
                midiCc[(size_t) (learning - 1)].store (cc);
                midiLearnTarget.store (0);
                changes.sendChangeMessage();
            }
            else
            {
                for (int target = 0; target < numMidiLearnTargets; ++target)
                    if (midiCc[(size_t) target].load() == cc)
                        pendingMidiCc[(size_t) target].store (value);
            }

            if (cc == 1)
                modWheel.store ((float) value / 127.0f, std::memory_order_relaxed);

            if (cc == 64 && value < 64)
            {
                for (int note = 0; note < 128; ++note)
                {
                    if (latchedNotes[(size_t) note] && ! holdEnabled)
                    {
                        releaseNote (note);
                        latchedNotes[(size_t) note] = false;
                    }
                }
            }
        }
        else if (message.isPitchWheel())
        {
            const auto amount = ((double) message.getPitchWheelValue() - 8192.0) / 8192.0;
            const auto bend = (float) amount * parameters.voice.pitchBendRange;
            granular.setChannelPitchBend (message.getChannel() - 1, bend);

            for (auto& enginePointer : layerEngines)
                if (enginePointer != nullptr)
                    enginePointer->setChannelPitchBend (message.getChannel() - 1, bend);
        }
        else if (message.isChannelPressure())
        {
            const auto pressure = (float) message.getChannelPressureValue() / 127.0f;
            granular.setChannelPressure (message.getChannel() - 1, pressure);

            for (auto& enginePointer : layerEngines)
                if (enginePointer != nullptr)
                    enginePointer->setChannelPressure (message.getChannel() - 1, pressure);
        }
    }
}

void AcnaAudioProcessor::buildArpSequence (const EngineParameters& parameters)
{
    arpSequenceCount = 0;

    const auto octaves = juce::jlimit (1, 3, parameters.arp.octaves);

    for (int octave = 0; octave < octaves; ++octave)
    {
        for (int note = 0; note < 128; ++note)
        {
            if (! arpNotes[(size_t) note])
                continue;

            const auto transposed = note + octave * 12;

            if (transposed <= 127 && arpSequenceCount < (int) arpSequence.size())
                arpSequence[(size_t) arpSequenceCount++] = transposed;
        }
    }
}

void AcnaAudioProcessor::processArpeggiator (int numSamples, const EngineParameters& parameters)
{
    if (parameters.arp.enabled != lastArpState)
    {
        lastArpState = parameters.arp.enabled;

        if (arpCurrentNote >= 0)
        {
            releaseNote (arpCurrentNote);
            arpCurrentNote = -1;
        }

        arpSamplesToStep = 0.0;
        arpStep = 0;

        if (! parameters.arp.enabled)
            arpNotes.fill (false);
    }

    if (! parameters.arp.enabled)
        return;

    if (arpCurrentNote >= 0)
    {
        arpSamplesToOff -= (double) numSamples;

        if (arpSamplesToOff <= 0.0)
        {
            releaseNote (arpCurrentNote);
            arpCurrentNote = -1;
        }
    }

    const auto interval = currentSampleRate / (double) juce::jlimit (0.5f, 20.0f, parameters.arp.rateHertz);
    const auto gate = juce::jlimit (0.05f, 1.0f, parameters.arp.gate);

    arpSamplesToStep -= (double) numSamples;
    int guard = 0;

    while (arpSamplesToStep <= 0.0 && guard++ < 16)
    {
        arpSamplesToStep += interval;

        if (arpCurrentNote >= 0)
        {
            releaseNote (arpCurrentNote);
            arpCurrentNote = -1;
        }

        buildArpSequence (parameters);

        if (arpSequenceCount <= 0)
        {
            arpStep = 0;
            continue;
        }

        int index = 0;
        const auto pattern = juce::jlimit (0, 3, parameters.arp.pattern);

        if (pattern == 0)
        {
            index = arpStep % arpSequenceCount;
            ++arpStep;
        }
        else if (pattern == 1)
        {
            index = arpSequenceCount - 1 - (arpStep % arpSequenceCount);
            ++arpStep;
        }
        else if (pattern == 2)
        {
            const auto cycle = juce::jmax (1, arpSequenceCount * 2 - 2);
            const auto position = arpStep % cycle;
            index = position < arpSequenceCount ? position : cycle - position;
            ++arpStep;
        }
        else
        {
            index = (int) (nextArpRandom() % (juce::uint32) arpSequenceCount);
        }

        arpCurrentNote = arpSequence[(size_t) juce::jlimit (0, arpSequenceCount - 1, index)];
        triggerNote (0, arpCurrentNote, 0.85f, parameters.voice.chordMode);

        arpSamplesToOff = interval * (double) gate;
    }
}

//==============================================================================
EngineParameters AcnaAudioProcessor::readEngineParameters() const
{
    auto value = [this] (const char* id)
    {
        return parameters.getRawParameterValue (id)->load();
    };

    EngineParameters result;

    result.voice.attackSeconds = value (params::attack);
    result.voice.decaySeconds = value (params::decay);
    result.voice.sustain = value (params::sustain);
    result.voice.releaseSeconds = value (params::release);
    result.voice.glideSeconds = value (params::glide);
    result.voice.detuneCents = value (params::detune);
    result.voice.octave = (int) std::lround (value (params::octave));
    result.voice.rootNote = (int) std::lround (value (params::rootNote));
    result.voice.inputLevel = value (params::inputLevel);
    result.voice.spread = 1.0f;
    result.voice.voiceMode = (int) std::lround (value (params::voiceMode));
    result.voice.unison = (int) std::lround (value (params::unison));
    result.voice.unisonDetuneCents = value (params::unisonDetune);
    result.voice.pitchBendRange = value (params::bendRange);
    result.voice.pitchBendSemitones = 0.0f;
    result.voice.velocityToAmplitude = value (params::velocityAmp);
    result.voice.velocityToFilter = value (params::velocityFilter);
    result.voice.holdFlag = value (params::hold) > 0.5f;
    result.voice.chordMode = (int) std::lround (value (params::chordMode));

    result.arp.enabled = value (params::arpOn) > 0.5f;
    result.arp.pattern = (int) std::lround (value (params::arpPattern));
    result.arp.rateHertz = value (params::arpRate);
    result.arp.octaves = (int) std::lround (value (params::arpOctaves));
    result.arp.gate = value (params::arpGate);
    result.arp.latch = value (params::arpLatch) > 0.5f;

    result.macros.value[0] = value (params::macro1);
    result.macros.value[1] = value (params::macro2);
    result.macros.value[2] = value (params::macro3);
    result.macros.value[3] = value (params::macro4);

    result.grain.sizeMilliseconds = value (params::grainSize);
    result.grain.density = value (params::grainDensity);
    result.grain.position = value (params::grainPosition);
    result.grain.positionSpread = value (params::grainSpread);
    result.grain.scanSpeed = value (params::grainScan);

    const auto timeStretch = value (params::timeStretch);

    if (std::abs (timeStretch - 1.0f) > 0.001f)
        result.grain.scanSpeed = 1.0f / juce::jmax (0.05f, timeStretch);
    result.grain.pitchSemitones = value (params::grainPitch);
    result.grain.pitchRandomSemitones = value (params::grainPitchRandom);
    result.grain.reverseProbability = value (params::grainReverse);
    result.grain.stereoWidth = value (params::grainWidth);
    result.grain.shape = (int) std::lround (value (params::grainShape));
    result.grain.unison = result.voice.unison;
    result.grain.unisonDetuneCents = result.voice.unisonDetuneCents;

    result.spectral.enabled = value (params::spectralOn) > 0.5f;
    result.spectral.freeze = value (params::spectralFreeze) > 0.5f;
    result.spectral.gateDecibels = value (params::spectralGate);
    result.spectral.shiftHertz = value (params::spectralShift);
    result.spectral.smear = value (params::spectralSmear);
    result.spectral.harmonics = value (params::spectralHarmonic);
    result.spectral.tiltDecibels = value (params::spectralTilt);
    result.spectral.mix = value (params::spectralMix);

    result.matrix.filterMode = (int) std::lround (value (params::filterMode));
    result.matrix.filterCutoff = value (params::filterCutoff);
    result.matrix.filterResonance = value (params::filterResonance);
    result.matrix.driveDecibels = value (params::drive);
    result.matrix.chorus = value (params::chorus);
    result.matrix.delaySeconds = value (params::delayTime);
    result.matrix.delayFeedback = value (params::delayFeedback);
    result.matrix.delayMix = value (params::delayMix);
    result.matrix.reverbSize = value (params::reverbSize);
    result.matrix.reverbMix = value (params::reverbMix);
    result.matrix.width = value (params::stereoWidth);
    result.matrix.compression = value (params::compression);
    result.matrix.limiter = value (params::limiter) > 0.5f;
    result.matrix.fxMix = value (params::fxMix);
    result.matrix.parallelMix = value (params::parallelMix);

    result.graph.enabled = value (params::graphOn) > 0.5f;

    for (int node = 0; node < 4; ++node)
    {
        result.graph.nodes[node].effect = (int) std::lround (value (params::graphEffect[node]));
        result.graph.nodes[node].source = (int) std::lround (value (params::graphSource[node]));
        result.graph.nodes[node].inputGain = value (params::graphInput[node]);
        result.graph.nodes[node].feedback = value (params::graphFeedback[node]);
        result.graph.nodes[node].level = value (params::graphLevel[node]);
    }

    result.mod.lfoRate[0] = value (params::lfo1Rate);
    result.mod.lfoShape[0] = (int) std::lround (value (params::lfo1Shape));
    result.mod.lfoRate[1] = value (params::lfo2Rate);
    result.mod.lfoShape[1] = (int) std::lround (value (params::lfo2Shape));

    for (int slot = 0; slot < numModSlots; ++slot)
    {
        result.mod.slots[(size_t) slot].source = (int) std::lround (value (params::modSource[slot]));
        result.mod.slots[(size_t) slot].destination = (int) std::lround (value (params::modDestination[slot]));
        result.mod.slots[(size_t) slot].depth = value (params::modDepth[slot]);
    }

    // ---- Macros: performance offsets on top of the base parameters --------
    const auto morph = result.macros.value[0] - 0.5f;
    const auto freezeAmount = result.macros.value[1] - 0.5f;
    const auto tone = result.macros.value[2] - 0.5f;
    const auto space = result.macros.value[3] - 0.5f;

    result.grain.position = juce::jlimit (0.0f, 1.0f, result.grain.position + morph * 0.9f);
    result.spectral.mix = juce::jlimit (0.0f, 1.0f, result.spectral.mix + freezeAmount * 1.2f);

    if (freezeAmount > 0.0f)
        result.spectral.enabled = true;

    if (tone != 0.0f)
        result.matrix.filterCutoff = juce::jlimit (30.0f, 18000.0f,
                                                   result.matrix.filterCutoff
                                                       * std::pow (2.0f, tone * 4.0f));

    result.matrix.reverbMix = juce::jlimit (0.0f, 1.0f, result.matrix.reverbMix + space * 1.2f);

    // ---- Velocity to filter ----------------------------------------------
    const auto velocity = lastVelocity.load (std::memory_order_relaxed);
    const auto velocityAmount = juce::jlimit (0.0f, 1.0f, result.voice.velocityToFilter);

    if (velocityAmount > 0.001f && velocity > 0.0f)
    {
        const auto gain = 1.0f + (velocity - 1.0f) * velocityAmount * 0.9f;
        result.matrix.filterCutoff = juce::jlimit (30.0f, 18000.0f,
                                                   result.matrix.filterCutoff * gain);
    }

    return result;
}

//==============================================================================
juce::AudioProcessorEditor* AcnaAudioProcessor::createEditor()
{
    return new AcnaAudioProcessorEditor (*this);
}

//==============================================================================
int AcnaAudioProcessor::getNumPrograms() { return 6; }

const juce::String AcnaAudioProcessor::getProgramName (int index)
{
    static const juce::StringArray names
    {
        "INIT / SLOW BLOOM",
        "CATHEDRAL 2500",
        "MELT 120",
        "OCTAVE CHOIR",
        "SUBMERSION",
        "TAPE HAZE"
    };

    return names[juce::jlimit (0, names.size() - 1, index)];
}

void AcnaAudioProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, getNumPrograms() - 1, index);

    struct Preset
    {
        float ratio;
        int fftIndex;
        float tonality;
        float pitch;
        float spread;

        float attack;
        float release;
        float grainSize;
        float density;
        float scan;
        float grainPitch;
        float reverse;
        float grainWidth;

        float spectralMix;
        float spectralGate;
        float spectralSmear;
        float spectralHarmonic;

        float cutoff;
        int filterMode;
        float drive;
        float chorus;
        float delayMix;
        float reverbSize;
        float reverbMix;
        float width;
    };

    static const Preset presets[]
    {
        { 8.0f, 2, 0.65f, 0.0f, 0.50f,  0.9f, 3.0f, 140.0f, 18.0f, 0.0f, 0.0f, 0.20f, 0.50f,
          0.0f, -80.0f, 0.0f, 0.0f,  8000.0f, 0, 3.0f, 0.2f, 0.15f, 0.55f, 0.30f, 1.0f },

        { 2500.0f, 4, 0.90f, 0.0f, 0.35f,  2.5f, 9.0f, 320.0f, 10.0f, 0.0f, 0.0f, 0.10f, 0.40f,
          0.55f, -62.0f, 0.55f, 0.35f,  4200.0f, 0, 0.0f, 0.3f, 0.25f, 0.92f, 0.62f, 1.35f },

        { 120.0f, 3, 0.45f, 0.0f, 0.80f,  1.6f, 6.5f, 400.0f, 7.0f, 0.12f, -5.0f, 0.25f, 0.85f,
          0.65f, -70.0f, 0.7f, 0.0f,  3200.0f, 0, 4.0f, 0.45f, 0.4f, 0.72f, 0.5f, 1.2f },

        { 32.0f, 2, 0.80f, 12.0f, 0.60f,  1.2f, 4.5f, 220.0f, 14.0f, 0.0f, 12.0f, 0.3f, 0.7f,
          0.2f, -80.0f, 0.25f, 0.2f,  9000.0f, 0, 1.0f, 0.7f, 0.1f, 0.6f, 0.4f, 1.2f },

        { 400.0f, 3, 0.30f, -12.0f, 0.90f,  3.0f, 8.0f, 500.0f, 4.0f, -0.2f, -12.0f, 0.35f, 1.0f,
          0.35f, -55.0f, 0.5f, 0.0f,  620.0f, 0, 7.0f, 0.0f, 0.05f, 0.95f, 0.7f, 0.8f },

        { 6.0f, 1, 0.55f, 0.0f, 0.20f,  0.3f, 2.5f, 90.0f, 26.0f, 0.0f, 0.0f, 0.55f, 0.9f,
          0.15f, -75.0f, 0.2f, 0.0f,  7200.0f, 0, 12.0f, 0.25f, 0.35f, 0.45f, 0.25f, 0.95f }
    };

    const auto& preset = presets[juce::jlimit (0, (int) std::size (presets) - 1, index)];

    setParameterRealValue (params::stretchRatio, preset.ratio);
    setParameterRealValue (params::stretchFft, (float) preset.fftIndex);
    setParameterRealValue (params::stretchTonality, preset.tonality);
    setParameterRealValue (params::stretchPitch, preset.pitch);
    setParameterRealValue (params::stretchSpread, preset.spread);

    setParameterRealValue (params::attack, preset.attack);
    setParameterRealValue (params::release, preset.release);
    setParameterRealValue (params::grainSize, preset.grainSize);
    setParameterRealValue (params::grainDensity, preset.density);
    setParameterRealValue (params::grainScan, preset.scan);
    setParameterRealValue (params::grainPitch, preset.grainPitch);
    setParameterRealValue (params::grainReverse, preset.reverse);
    setParameterRealValue (params::grainWidth, preset.grainWidth);

    setParameterRealValue (params::spectralOn, preset.spectralMix > 0.01f ? 1.0f : 0.0f);
    setParameterRealValue (params::spectralMix, preset.spectralMix);
    setParameterRealValue (params::spectralGate, preset.spectralGate);
    setParameterRealValue (params::spectralSmear, preset.spectralSmear);
    setParameterRealValue (params::spectralHarmonic, preset.spectralHarmonic);

    setParameterRealValue (params::filterCutoff, preset.cutoff);
    setParameterRealValue (params::filterMode, (float) preset.filterMode);
    setParameterRealValue (params::drive, preset.drive);
    setParameterRealValue (params::chorus, preset.chorus);
    setParameterRealValue (params::delayMix, preset.delayMix);
    setParameterRealValue (params::reverbSize, preset.reverbSize);
    setParameterRealValue (params::reverbMix, preset.reverbMix);
    setParameterRealValue (params::stereoWidth, preset.width);

    currentProgram = index;
    updateStatus ("PATCH / " + getProgramName (index));
}

void AcnaAudioProcessor::setParameterRealValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
    {
        const auto normalised = parameters.getParameterRange (id).convertTo0to1 (value);
        parameter->setValueNotifyingHost (normalised);
    }
}

//==============================================================================
// Source management
//==============================================================================
bool AcnaAudioProcessor::loadSourceFile (const juce::File& file, juce::String& error)
{
    auto loaded = sources.loadFromFile (file, error);

    if (loaded == nullptr)
    {
        updateStatus ("IMPORT FAILED / " + error.toUpperCase());
        return false;
    }

    source = loaded;

    const auto& original = source->getOriginal();
    publishWorkingBuffer (original, { 0, original->getNumSamples() }, "SOURCE", false);

    history.reset (original, { 0, original->getNumSamples() }, "SOURCE");
    regions.clearRegions();
    regions.setSelection ({ 0, original->getNumSamples() });

    engine.setPositionSamples (0);
    engine.setPlaying (false);
    notifyStateChanged();

    updateStatus ("SOURCE LOADED / " + source->getName().toUpperCase()
                  + "  " + formatTimecode (source->getLengthSeconds()));
    return true;
}

void AcnaAudioProcessor::loadSourceFromBuffer (const juce::String& name,
                                               juce::AudioBuffer<float> audio,
                                               double sampleRate)
{
    source = AudioSource::fromBuffer (name, std::move (audio), sampleRate);

    const auto& original = source->getOriginal();
    publishWorkingBuffer (original, { 0, original->getNumSamples() }, "SOURCE", false);

    history.reset (original, { 0, original->getNumSamples() }, "SOURCE");
    regions.clearRegions();
    regions.setSelection ({ 0, original->getNumSamples() });

    engine.setPositionSamples (0);
    engine.setPlaying (false);
    notifyStateChanged();

    updateStatus ("SOURCE LOADED / " + name.toUpperCase()
                  + "  " + formatTimecode (source->getLengthSeconds()));
}

juce::String AcnaAudioProcessor::getSourceName() const
{
    return source != nullptr ? source->getName() : juce::String ("NO SOURCE");
}

juce::String AcnaAudioProcessor::getSourceDescription() const
{
    if (source == nullptr)
        return "IMPORT WAV / AIFF / FLAC";

    return juce::String (source->getNumChannels() == 1 ? "MONO" : "STEREO")
         + "  /  " + juce::String (source->getSampleRate() / 1000.0, 1) + " kHz";
}

double AcnaAudioProcessor::getWorkingSampleRate() const
{
    const auto buffer = workingBuffer.load();
    return buffer != nullptr ? buffer->sampleRate : currentSampleRate;
}

int64_t AcnaAudioProcessor::getWorkingLength() const
{
    const auto buffer = workingBuffer.load();
    return buffer != nullptr ? buffer->getNumSamples() : 0;
}

double AcnaAudioProcessor::getWorkingLengthSeconds() const
{
    const auto buffer = workingBuffer.load();
    return buffer != nullptr ? buffer->getLengthSeconds() : 0.0;
}

SampleBufferPtr AcnaAudioProcessor::getWorkingBuffer() const
{
    return workingBuffer.load();
}

//==============================================================================
void AcnaAudioProcessor::setSelection (TimeSelection selection)
{
    regions.setSelection (selection);

    if (engine.isLoopEnabled())
        engine.setLoopRange (regions.getSelection());

    notifyStateChanged();
}

void AcnaAudioProcessor::setSelectionSeconds (double start, double end)
{
    const auto rate = getWorkingSampleRate();
    regions.setSelection ({ (int64_t) std::llround (start * rate),
                            (int64_t) std::llround (end * rate) });

    if (engine.isLoopEnabled())
        engine.setLoopRange (regions.getSelection());

    notifyStateChanged();
}

void AcnaAudioProcessor::selectAll()
{
    regions.selectAll();
    notifyStateChanged();
}

int AcnaAudioProcessor::addRegionFromSelection()
{
    const auto id = regions.addRegionFromSelection();

    if (id > 0)
    {
        updateStatus ("REGION ADDED / " + formatTimecode (
            (double) regions.getSelection().length() / getWorkingSampleRate()));
        notifyStateChanged();
    }

    return id;
}

juce::String AcnaAudioProcessor::getSelectionDescription() const
{
    return selectionLabel (regions.getSelection(), getWorkingSampleRate());
}

//==============================================================================
// Editing
//==============================================================================
void AcnaAudioProcessor::publishWorkingBuffer (SampleBufferPtr buffer, TimeSelection selection,
                                               const juce::String& label, bool commitToHistory)
{
    if (buffer == nullptr)
        return;

    workingBuffer.store (buffer);
    ++bufferGeneration;

    engine.setBuffer (buffer);
    granular.setSource (buffer);
    engine.setLoopRange (engine.isLoopEnabled() ? selection : TimeSelection { 0, buffer->getNumSamples() });

    regions.setTotalLength (buffer->getNumSamples());
    regions.setSelection (selection);

    if (commitToHistory)
        history.commit (buffer, selection, label);

    // Any edit invalidates the harmonic/noise/transient layers.
    layers = {};
    layerStatus = "LAYERS STALE / DECOMPOSE";
    applyLayerRouting();

    rebuildAnalysis();
    notifyStateChanged();
}

void AcnaAudioProcessor::applyHistoryState()
{
    const auto state = history.getCurrent();

    if (state.buffer == nullptr)
        return;

    publishWorkingBuffer (state.buffer, state.selection, {}, false);
}

bool AcnaAudioProcessor::editSelection (const juce::String& label,
                                        const std::function<void (juce::AudioBuffer<float>&, int64_t, int64_t)>& operation)
{
    const auto current = workingBuffer.load();

    if (current == nullptr)
    {
        updateStatus ("NO SOURCE / IMPORT AUDIO FIRST");
        return false;
    }

    const auto selection = regions.getSelection();

    if (selection.length() <= 0)
    {
        updateStatus ("SELECT A RANGE FIRST");
        return false;
    }

    if (isRenderingStretch())
    {
        updateStatus ("WAIT FOR THE STRETCH RENDER TO FINISH");
        return false;
    }

    juce::AudioBuffer<float> edited;
    edited.makeCopyOf (current->audio);

    operation (edited, selection.start, selection.end);

    auto editedBuffer = std::make_shared<SampleBuffer> (std::move (edited), current->sampleRate);
    publishWorkingBuffer (editedBuffer, selection, label, true);

    updateStatus (label + " / " + selectionLabel (selection, current->sampleRate));
    return true;
}

bool AcnaAudioProcessor::reverseSelection()
{
    return editSelection ("REVERSE", [] (juce::AudioBuffer<float>& buffer, int64_t start, int64_t end)
    {
        ops::reverse (buffer, start, end);
    });
}

bool AcnaAudioProcessor::silenceSelection()
{
    return editSelection ("SILENCE", [] (juce::AudioBuffer<float>& buffer, int64_t start, int64_t end)
    {
        ops::silence (buffer, start, end);
    });
}

bool AcnaAudioProcessor::fadeSelection (bool fadeIn)
{
    return editSelection (fadeIn ? "FADE IN" : "FADE OUT",
                          [fadeIn] (juce::AudioBuffer<float>& buffer, int64_t start, int64_t end)
    {
        ops::applyFade (buffer, start, end, fadeIn, 1.0f);
    });
}

bool AcnaAudioProcessor::normalizeSelection()
{
    return editSelection ("NORMALISE", [] (juce::AudioBuffer<float>& buffer, int64_t start, int64_t end)
    {
        ops::normalize (buffer, start, end, -0.3f);
    });
}

bool AcnaAudioProcessor::trimToSelection()
{
    const auto current = workingBuffer.load();

    if (current == nullptr)
        return false;

    const auto selection = regions.getSelection();

    if (selection.length() <= 0)
    {
        updateStatus ("SELECT A RANGE FIRST");
        return false;
    }

    auto trimmed = ops::extract (current->audio, selection.start, selection.end);
    auto trimmedBuffer = std::make_shared<SampleBuffer> (std::move (trimmed), current->sampleRate);

    publishWorkingBuffer (trimmedBuffer, { 0, trimmedBuffer->getNumSamples() }, "TRIM", true);
    regions.clearRegions();
    engine.setPositionSamples (0);
    updateStatus ("TRIM / " + formatTimecode (trimmedBuffer->getLengthSeconds()));
    return true;
}

bool AcnaAudioProcessor::deleteSelection()
{
    const auto current = workingBuffer.load();

    if (current == nullptr)
        return false;

    const auto selection = regions.getSelection();

    if (selection.length() <= 0)
    {
        updateStatus ("SELECT A RANGE FIRST");
        return false;
    }

    auto remaining = ops::removeRange (current->audio, selection.start, selection.end);
    auto trimmedBuffer = std::make_shared<SampleBuffer> (std::move (remaining), current->sampleRate);

    const auto position = juce::jlimit ((int64_t) 0, trimmedBuffer->getNumSamples(), selection.start);

    publishWorkingBuffer (trimmedBuffer, { position, position }, "DELETE", true);
    regions.clearRegions();
    updateStatus ("DELETE / " + selectionLabel (selection, current->sampleRate));
    return true;
}

bool AcnaAudioProcessor::duplicateSelection()
{
    const auto current = workingBuffer.load();

    if (current == nullptr)
        return false;

    const auto selection = regions.getSelection();

    if (selection.length() <= 0)
    {
        updateStatus ("SELECT A RANGE FIRST");
        return false;
    }

    auto copy = ops::extract (current->audio, selection.start, selection.end);
    auto duplicated = ops::insertBuffer (current->audio, selection.end, copy);
    auto duplicatedBuffer = std::make_shared<SampleBuffer> (std::move (duplicated), current->sampleRate);

    const TimeSelection inserted { selection.end, selection.end + (int64_t) copy.getNumSamples() };

    publishWorkingBuffer (duplicatedBuffer, inserted, "DUPLICATE", true);
    regions.clearRegions();
    updateStatus ("DUPLICATE / " + selectionLabel (inserted, current->sampleRate));
    return true;
}

bool AcnaAudioProcessor::resampleWorkingBuffer (double newSampleRate)
{
    const auto current = workingBuffer.load();

    if (current == nullptr || newSampleRate <= 0.0)
        return false;

    if (std::abs (current->sampleRate - newSampleRate) < 0.5)
        return true;

    auto resampled = ops::resample (current->audio, current->sampleRate, newSampleRate);
    auto resampledBuffer = std::make_shared<SampleBuffer> (std::move (resampled), newSampleRate);

    const auto ratio = newSampleRate / current->sampleRate;
    const auto selection = regions.getSelection();
    const TimeSelection scaled { (int64_t) std::llround ((double) selection.start * ratio),
                                 (int64_t) std::llround ((double) selection.end * ratio) };

    const auto position = (int64_t) std::llround ((double) engine.getPositionSamples() * ratio);

    publishWorkingBuffer (resampledBuffer, scaled, "RESAMPLE", true);
    regions.clearRegions();
    engine.setPositionSamples (position);

    updateStatus ("RESAMPLE / " + juce::String (newSampleRate / 1000.0, 1) + " kHz");
    return true;
}

bool AcnaAudioProcessor::undo()
{
    if (! history.canUndo())
    {
        updateStatus ("NOTHING TO UNDO");
        return false;
    }

    const auto label = history.getUndoLabel();
    history.undo();
    applyHistoryState();
    updateStatus ("UNDO / " + label);
    return true;
}

bool AcnaAudioProcessor::redo()
{
    if (! history.canRedo())
    {
        updateStatus ("NOTHING TO REDO");
        return false;
    }

    const auto label = history.getRedoLabel();
    history.redo();
    applyHistoryState();
    updateStatus ("REDO / " + label);
    return true;
}

juce::String AcnaAudioProcessor::getUndoLabel() const
{
    return history.canUndo() ? history.getUndoLabel() : juce::String();
}

juce::String AcnaAudioProcessor::getRedoLabel() const
{
    return history.canRedo() ? history.getRedoLabel() : juce::String();
}

//==============================================================================
// Stretch
//==============================================================================
StretchSettings AcnaAudioProcessor::getStretchSettings() const
{
    StretchSettings settings;

    settings.stretchRatio = parameters.getRawParameterValue (params::stretchRatio)->load();
    settings.fftSize = params::fftSizeValuesSafe (
        (int) std::lround (parameters.getRawParameterValue (params::stretchFft)->load()));
    settings.tonality = parameters.getRawParameterValue (params::stretchTonality)->load();
    settings.pitchSemitones = parameters.getRawParameterValue (params::stretchPitch)->load();
    settings.stereoSpread = parameters.getRawParameterValue (params::stretchSpread)->load();
    settings.maximumOutputSeconds = 300.0;

    return settings;
}

void AcnaAudioProcessor::applyStretchSettings (const StretchSettings& settings)
{
    setParameterRealValue (params::stretchRatio, settings.stretchRatio);
    setParameterRealValue (params::stretchFft,
                           (float) params::choiceIndexFromFftSize (settings.fftSize));
    setParameterRealValue (params::stretchTonality, settings.tonality);
    setParameterRealValue (params::stretchPitch, settings.pitchSemitones);
    setParameterRealValue (params::stretchSpread, settings.stereoSpread);
}

bool AcnaAudioProcessor::startStretchRender()
{
    if (isRenderingStretch())
    {
        updateStatus ("A RENDER IS ALREADY RUNNING");
        return false;
    }

    const auto current = workingBuffer.load();

    if (current == nullptr)
    {
        updateStatus ("NO SOURCE / IMPORT AUDIO FIRST");
        return false;
    }

    auto selection = regions.getSelection();

    if (selection.length() <= 0)
        selection = { 0, current->getNumSamples() };

    if (selection.length() < 4096)
    {
        updateStatus ("SELECTION TOO SHORT / AT LEAST 4096 SAMPLES");
        return false;
    }

    auto input = ops::extract (current->audio, selection.start, selection.end);

    pendingRenderSelection = selection;
    pendingRenderGeneration = bufferGeneration;

    renderJob = std::make_unique<StretchRenderJob> (std::move (input),
                                                    current->sampleRate,
                                                    getStretchSettings());
    renderJob->startThread (juce::Thread::Priority::low);

    if (engine.isLoopEnabled())
        engine.setLoopRange (selection);

    updateStatus ("RENDER STARTED / " + selectionLabel (selection, current->sampleRate));
    notifyStateChanged();
    return true;
}

void AcnaAudioProcessor::cancelStretchRender()
{
    if (renderJob == nullptr)
        return;

    renderJob->requestCancel();
    updateStatus ("RENDER CANCELLED");
    notifyStateChanged();
}

float AcnaAudioProcessor::getRenderProgress() const noexcept
{
    return renderJob != nullptr ? renderJob->getProgress() : 0.0f;
}

juce::String AcnaAudioProcessor::consumeRenderMessage()
{
    renderMessagePending.store (false);
    return lastRenderMessage;
}

void AcnaAudioProcessor::pollRenderJob()
{
    if (renderJob == nullptr || ! renderJob->isFinished())
        return;

    renderJob->stopThread (2000);

    const bool succeeded = renderJob->wasSuccessful();
    const auto error = renderJob->getErrorMessage();
    auto rendered = renderJob->takeResult();
    const auto selection = pendingRenderSelection;
    const auto generation = pendingRenderGeneration;

    renderJob.reset();

    if (! succeeded)
    {
        lastRenderMessage = error.isNotEmpty() ? error.toUpperCase() : "RENDER FAILED";
        renderMessagePending.store (true);
        updateStatus (lastRenderMessage);
        return;
    }

    const auto current = workingBuffer.load();

    if (current == nullptr || generation != bufferGeneration)
    {
        lastRenderMessage = "RENDER DISCARDED / THE SOURCE CHANGED WHILE RENDERING";
        renderMessagePending.store (true);
        updateStatus (lastRenderMessage);
        return;
    }

    auto without = ops::removeRange (current->audio, selection.start, selection.end);
    auto rebuilt = ops::insertBuffer (without, selection.start, rendered);

    const TimeSelection stretched { selection.start,
                                    selection.start + (int64_t) rendered.getNumSamples() };

    const auto settings = getStretchSettings();
    const auto label = "STRETCH " + juce::String (settings.stretchRatio,
                                                  settings.stretchRatio >= 100.0f ? 0 : 1) + "x";

    auto stretchedBuffer = std::make_shared<SampleBuffer> (std::move (rebuilt), current->sampleRate);
    publishWorkingBuffer (stretchedBuffer, stretched, label, true);
    regions.clearRegions();

    lastRenderMessage = "STRETCH COMPLETE / " + formatTimecode (stretchedBuffer->getLengthSeconds())
                      + "  " + juce::String (settings.stretchRatio,
                                             settings.stretchRatio >= 100.0f ? 0 : 1) + "x";
    renderMessagePending.store (true);
    updateStatus (lastRenderMessage);
}

//==============================================================================
bool AcnaAudioProcessor::applySpectralEdit (SpectralOperation operation, float gainDecibels)
{
    const auto current = workingBuffer.load();

    if (current == nullptr)
    {
        updateStatus ("NO SOURCE / IMPORT AUDIO FIRST");
        return false;
    }

    if (! spectralSelection.isValid())
    {
        updateStatus ("PAINT A SPECTRAL BAND FIRST");
        return false;
    }

    if (isRenderingStretch() || isDecomposing())
    {
        updateStatus ("WAIT FOR THE BACKGROUND JOB TO FINISH");
        return false;
    }

    juce::AudioBuffer<float> edited;
    edited.makeCopyOf (current->audio);

    const auto selection = spectralSelection;

    if (! SpectralRegionEditor::apply (edited, current->sampleRate, selection, operation, gainDecibels))
    {
        updateStatus ("SPECTRAL EDIT FAILED");
        return false;
    }

    juce::String label = operation == SpectralOperation::isolate ? "ISOLATE BAND"
                       : operation == SpectralOperation::remove  ? "REMOVE BAND"
                                                                 : "ATTENUATE BAND";

    auto editedBuffer = std::make_shared<SampleBuffer> (std::move (edited), current->sampleRate);

    // Keep the time selection in sync with the edit for context.
    const auto timeSelection = regions.getSelection();
    publishWorkingBuffer (editedBuffer, timeSelection, label, true);

    spectralSelection.active = false;
    updateStatus (label + " / " + juce::String (selection.lowHz, 0) + "-"
                  + juce::String (selection.highHz, 0) + " Hz");
    return true;
}

//==============================================================================
juce::File AcnaAudioProcessor::getUserPresetRoot()
{
    auto root = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                    .getChildFile ("ACNA Audio");

    if (! root.isDirectory())
        root.createDirectory();

    return root;
}

juce::File AcnaAudioProcessor::getUserPresetDirectory()
{
    // Matches the shared ACNA layout: Documents\ACNA Audio\<PRODUCT>\Presets.
    auto directory = getUserPresetRoot().getChildFile ("DISFIGURE").getChildFile ("Presets");

    if (! directory.isDirectory())
        directory.createDirectory();

    return directory;
}

juce::Array<juce::File> AcnaAudioProcessor::getUserPresetFiles() const
{
    juce::Array<juce::File> files;

    // Scan the product folder and the shared root so presets dropped anywhere
    // under Documents\ACNA Audio are visible.
    const auto root = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                          .getChildFile ("ACNA Audio");

    const juce::Array<juce::File> directories
    {
        root.getChildFile ("DISFIGURE").getChildFile ("Presets"),
        root.getChildFile ("DISFIGURE"),
        root
    };

    for (const auto& directory : directories)
        if (directory.isDirectory())
            directory.findChildFiles (files, juce::File::findFiles, false, "*.acnap");

    juce::Array<juce::File> unique;

    for (const auto& file : files)
    {
        bool seen = false;

        for (const auto& existing : unique)
            if (existing == file)
            {
                seen = true;
                break;
            }

        if (! seen)
            unique.add (file);
    }

    unique.sort();
    return unique;
}

bool AcnaAudioProcessor::saveUserPreset (const juce::File& file, juce::String& error)
{
    error.clear();

    juce::ValueTree tree ("ACNA_PRESET");
    tree.setProperty ("name", file.getFileNameWithoutExtension(), nullptr);
    tree.setProperty ("version", stateVersion, nullptr);
    tree.addChild (parameters.copyState(), -1, nullptr);

    auto xml = tree.createXml();

    if (xml == nullptr)
    {
        error = "Could not serialize the preset.";
        return false;
    }

    auto target = file;

    if (! target.hasFileExtension ("acnap"))
        target = target.withFileExtension ("acnap");

    if (! target.replaceWithText (xml->toString()))
    {
        error = "Could not write " + target.getFullPathName();
        return false;
    }

    updateStatus ("PRESET SAVED / " + target.getFileNameWithoutExtension().toUpperCase());
    notifyStateChanged();
    return true;
}

bool AcnaAudioProcessor::loadUserPreset (const juce::File& file, juce::String& error)
{
    error.clear();

    if (! file.existsAsFile())
    {
        error = "Preset not found.";
        return false;
    }

    auto xml = juce::XmlDocument::parse (file);

    if (xml == nullptr)
    {
        error = "The preset file is not valid XML.";
        return false;
    }

    const auto tree = juce::ValueTree::fromXml (*xml);

    if (! tree.isValid())
    {
        error = "The preset tree is not valid.";
        return false;
    }

    auto parameterState = tree.getChildWithName (parameters.state.getType());

    if (! parameterState.isValid())
    {
        error = "The preset has no parameter state.";
        return false;
    }

    parameters.replaceState (parameterState);
    updateStatus ("PRESET LOADED / " + file.getFileNameWithoutExtension().toUpperCase());
    notifyStateChanged();
    return true;
}

void AcnaAudioProcessor::setSpectralSelection (const SpectralSelection& selection)
{
    const auto length = getWorkingLength();

    spectralSelection = selection;
    spectralSelection.start = juce::jlimit ((int64_t) 0, length, spectralSelection.start);
    spectralSelection.end = juce::jlimit (spectralSelection.start, length, spectralSelection.end);
    spectralSelection.lowHz = juce::jmax (20.0f, spectralSelection.lowHz);
    spectralSelection.highHz = juce::jmin ((float) (getWorkingSampleRate() * 0.48),
                                           juce::jmax (spectralSelection.lowHz + 10.0f,
                                                       spectralSelection.highHz));
    spectralSelection.active = spectralSelection.isValid();

    notifyStateChanged();
}

void AcnaAudioProcessor::clearSpectralSelection()
{
    spectralSelection = {};
    notifyStateChanged();
}

//==============================================================================
void AcnaAudioProcessor::rebuildAnalysis()
{
    const auto buffer = workingBuffer.load();

    if (buffer == nullptr)
    {
        peakCache.clear();
        spectralImage = {};
        return;
    }

    peakCache.build (*buffer);

    const auto columns = juce::jlimit (64, 1024, (int) (buffer->getNumSamples() / 512));
    spectralImage = SpectralAnalysis::analyse (buffer->audio, buffer->sampleRate, columns);
}

void AcnaAudioProcessor::updateStatus (const juce::String& message)
{
    statusMessage = message;
    changes.sendChangeMessage();
}

void AcnaAudioProcessor::notifyStateChanged()
{
    changes.sendChangeMessage();
}

void AcnaAudioProcessor::setActiveEngine (int engineIndex)
{
    activeEngine.store (juce::jlimit (0, (int) EngineId::numEngines - 1, engineIndex));
    changes.sendChangeMessage();
}

void AcnaAudioProcessor::togglePlayback()
{
    engine.togglePlayback();
}

void AcnaAudioProcessor::stopPlayback()
{
    engine.setPlaying (false);
}

//==============================================================================
const GranularEngine& AcnaAudioProcessor::getUiEngine() const noexcept
{
    if (usingLayerEngines.load() && layerEngines[0] != nullptr)
        return *layerEngines[0];

    return granular;
}

int AcnaAudioProcessor::getActiveVoiceCount() const
{
    return getUiEngine().getActiveVoiceCount();
}

int AcnaAudioProcessor::getVoiceNote (int index) const
{
    return getUiEngine().getVoiceNote (index);
}

float AcnaAudioProcessor::getVoiceLevel (int index) const
{
    return getUiEngine().getVoiceLevel (index);
}

float AcnaAudioProcessor::getLfoValue (int index) const noexcept
{
    return modMatrix.getLfoValue (index);
}

float AcnaAudioProcessor::getRandomValue() const noexcept
{
    return modMatrix.getRandomValue();
}

bool AcnaAudioProcessor::isHoldEnabled() const
{
    return parameters.getRawParameterValue (params::hold)->load() > 0.5f;
}

void AcnaAudioProcessor::setHoldEnabled (bool enabled)
{
    setParameterRealValue (params::hold, enabled ? 1.0f : 0.0f);
    notifyStateChanged();
}

bool AcnaAudioProcessor::isDroneEnabled() const
{
    return parameters.getRawParameterValue (params::drone)->load() > 0.5f;
}

void AcnaAudioProcessor::setDroneEnabled (bool enabled)
{
    setParameterRealValue (params::drone, enabled ? 1.0f : 0.0f);

    if (! enabled)
        granular.setDroneEnabled (false);

    notifyStateChanged();
}

bool AcnaAudioProcessor::isEffectMode() const
{
    return parameters.getRawParameterValue (params::inputLevel)->load() > 0.01f;
}

EngineParameters AcnaAudioProcessor::getEngineParameters() const
{
    return readEngineParameters();
}

void AcnaAudioProcessor::beginMidiLearn (int targetIndex)
{
    midiLearnTarget.store (juce::jlimit (0, numMidiLearnTargets, targetIndex));
    updateStatus (targetIndex > 0
                      ? "MIDI LEARN / MOVE A CONTROLLER FOR " + getMidiTargetName (targetIndex)
                      : juce::String ("MIDI LEARN CANCELLED"));
}

int AcnaAudioProcessor::getMappedCc (int targetIndex) const
{
    if (! juce::isPositiveAndBelow (targetIndex, numMidiLearnTargets))
        return -1;

    return midiCc[(size_t) targetIndex].load();
}

juce::String AcnaAudioProcessor::getMidiTargetName (int targetIndex)
{
    static const char* names[] { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4", "OUTPUT", "TIME" };
    return juce::isPositiveAndBelow (targetIndex, numMidiLearnTargets)
               ? juce::String (names[targetIndex])
               : juce::String();
}

namespace
{
    const char* midiTargetParameterId (int targetIndex)
    {
        switch (targetIndex)
        {
            case 0: return params::macro1;
            case 1: return params::macro2;
            case 2: return params::macro3;
            case 3: return params::macro4;
            case 4: return params::masterGain;
            case 5: return params::timeStretch;
            default: return nullptr;
        }
    }
}

void AcnaAudioProcessor::applyPendingMidiLearn()
{
    for (int target = 0; target < numMidiLearnTargets; ++target)
    {
        const auto value = pendingMidiCc[(size_t) target].exchange (-1);

        if (value < 0)
            continue;

        if (const auto* id = midiTargetParameterId (target))
            setParameterRealValue (id, parameters.getParameterRange (id)
                                            .convertFrom0to1 ((float) value / 127.0f));
    }
}

void AcnaAudioProcessor::panic()
{
    granular.allNotesOff (true);

    for (auto& enginePointer : layerEngines)
        if (enginePointer != nullptr)
            enginePointer->allNotesOff (true);

    latchedNotes.fill (false);
    arpNotes.fill (false);
    chordCount.fill (0);
    arpCurrentNote = -1;
    modWheel.store (0.0f);
    pitchBendSemitones.store (0.0f);

    for (int channel = 0; channel < 16; ++channel)
    {
        granular.setChannelPitchBend (channel, 0.0f);
        granular.setChannelPressure (channel, 0.0f);
    }

    if (isDroneEnabled())
        setDroneEnabled (false);

    updateStatus ("PANIC / ALL VOICES RELEASED");
}

void AcnaAudioProcessor::postMidiMessage (const juce::MidiMessage& message)
{
    // UI-generated messages carry no timestamp; stamp them so the collector
    // cannot discard them after a scheduling gap.
    auto stamped = message;

    if (stamped.getTimeStamp() <= 0.0)
        stamped.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);

    midiCollector.addMessageToQueue (stamped);
}

void AcnaAudioProcessor::timerCallback()
{
    pollRenderJob();
    pollDecomposeJob();
    applyLayerRouting();
    applyPendingMidiLearn();

    const bool shouldLoop = parameters.getRawParameterValue (params::loop)->load() > 0.5f;

    if (shouldLoop != lastLoopState)
    {
        engine.setLoopEnabled (shouldLoop);
        lastLoopState = shouldLoop;
    }

    if (shouldLoop && regions.getSelection().length() > 0)
        engine.setLoopRange (regions.getSelection());

    if (renderJob != nullptr || decomposeJob != nullptr)
        changes.sendChangeMessage();
}

//==============================================================================
bool AcnaAudioProcessor::startDecomposition()
{
    if (decomposeJob != nullptr)
        return false;

    const auto current = workingBuffer.load();

    if (current == nullptr || current->getNumSamples() < 8192)
    {
        layerStatus = "SOURCE TOO SHORT TO DECOMPOSE";
        notifyStateChanged();
        return false;
    }

    auto copy = current->audio;

    decomposeJob = std::make_unique<DecomposeJob> (std::move (copy), current->sampleRate);
    decomposeJob->startThread (juce::Thread::Priority::low);
    layerStatus = "DECOMPOSING / 0%";
    notifyStateChanged();
    return true;
}

void AcnaAudioProcessor::cancelDecomposition()
{
    if (decomposeJob == nullptr)
        return;

    decomposeJob->requestCancel();
    layerStatus = "DECOMPOSITION CANCELLED";
    notifyStateChanged();
}

float AcnaAudioProcessor::getDecomposeProgress() const noexcept
{
    return decomposeJob != nullptr ? decomposeJob->getProgress() : (layers.isValid() ? 1.0f : 0.0f);
}

void AcnaAudioProcessor::pollDecomposeJob()
{
    if (decomposeJob == nullptr)
        return;

    if (! decomposeJob->isFinished())
    {
        layerStatus = "DECOMPOSING / " + juce::String (juce::roundToInt (
            decomposeJob->getProgress() * 100.0f)) + "%";
        return;
    }

    decomposeJob->stopThread (2000);

    const bool success = decomposeJob->wasSuccessful();
    const auto error = decomposeJob->getErrorMessage();

    juce::AudioBuffer<float> harmonic;
    juce::AudioBuffer<float> noise;
    juce::AudioBuffer<float> transients;

    if (success)
        decomposeJob->takeLayers (harmonic, noise, transients);

    decomposeJob.reset();

    const auto current = workingBuffer.load();

    if (! success || current == nullptr)
    {
        layerStatus = "DECOMPOSE FAILED / " + error.toUpperCase();
        notifyStateChanged();
        return;
    }

    const auto rate = current->sampleRate;

    layers.harmonic = std::make_shared<SampleBuffer> (std::move (harmonic), rate);
    layers.noise = std::make_shared<SampleBuffer> (std::move (noise), rate);
    layers.transient = std::make_shared<SampleBuffer> (std::move (transients), rate);

    layerStatus = "H / N / T READY";
    lastLayerMode = -1;
    applyLayerRouting();
    updateStatus ("DECOMPOSED / " + formatTimecode (current->getLengthSeconds()));
    notifyStateChanged();
}

void AcnaAudioProcessor::ensureLayerEngines()
{
    for (auto& enginePointer : layerEngines)
    {
        if (enginePointer == nullptr)
        {
            enginePointer = std::make_unique<GranularEngine>();
            enginePointer->prepare (currentSampleRate, currentBlockSize, 2);
        }
    }
}

void AcnaAudioProcessor::applyLayerRouting()
{
    const auto full = workingBuffer.load();

    if (full == nullptr)
    {
        usingLayerEngines.store (false);
        granular.setSources (nullptr, nullptr, 0.0f);
        return;
    }

    if (! layers.isValid())
    {
        usingLayerEngines.store (false);

        if (layerEngines[0] != nullptr)
            for (auto& enginePointer : layerEngines)
                enginePointer->setSources (nullptr, nullptr, 0.0f);

        granular.setSources (full, nullptr, 0.0f);
        return;
    }

    ensureLayerEngines();

    layerEngines[0]->setSource (layers.harmonic);
    layerEngines[1]->setSource (layers.noise);
    layerEngines[2]->setSource (layers.transient);

    granular.setSources (full, nullptr, 0.0f);
    usingLayerEngines.store (true);
}

//==============================================================================
void AcnaAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    juce::ValueTree state ("ACNA_DISFIGURE");
    state.setProperty ("version", stateVersion, nullptr);
    state.setProperty ("sourceName", getSourceName(), nullptr);
    state.setProperty ("sourcePath", source != nullptr ? source->getFile().getFullPathName() : juce::String(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("activeEngine", activeEngine.load(), nullptr);

    const auto selection = regions.getSelection();
    state.setProperty ("selectionStart", (juce::int64) selection.start, nullptr);
    state.setProperty ("selectionEnd", (juce::int64) selection.end, nullptr);
    state.setProperty ("playPosition", (juce::int64) engine.getPositionSamples(), nullptr);

    state.addChild (parameters.copyState(), -1, nullptr);

    juce::ValueTree regionTree ("REGIONS");

    for (const auto& region : regions.getRegions())
    {
        juce::ValueTree regionNode ("REGION");
        regionNode.setProperty ("id", region.id, nullptr);
        regionNode.setProperty ("name", region.name, nullptr);
        regionNode.setProperty ("start", (juce::int64) region.start, nullptr);
        regionNode.setProperty ("end", (juce::int64) region.end, nullptr);
        regionNode.setProperty ("colour", (juce::int64) region.colour, nullptr);
        regionTree.addChild (regionNode, -1, nullptr);
    }

    state.addChild (regionTree, -1, nullptr);

    juce::ValueTree midiTree ("MIDI");

    for (int i = 0; i < numMidiLearnTargets; ++i)
        midiTree.setProperty ("m" + juce::String (i), midiCc[(size_t) i].load(), nullptr);

    state.addChild (midiTree, -1, nullptr);

    const auto buffer = workingBuffer.load();

    if (buffer != nullptr && ! buffer->isEmpty())
    {
        juce::MemoryBlock encoded;
        juce::String error;

        if (SourceManager::encodeToFlac (buffer->audio, buffer->sampleRate, encoded, error))
        {
            state.setProperty ("audioFormat", "flac", nullptr);
            state.setProperty ("audioSampleRate", buffer->sampleRate, nullptr);
            state.setProperty ("audio", juce::Base64::toBase64 (encoded.getData(), encoded.getSize()), nullptr);
        }
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destination);
    else
        destination.reset();
}

void AcnaAudioProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));

    if (xml == nullptr || ! xml->hasTagName ("ACNA_DISFIGURE"))
        return;

    const auto state = juce::ValueTree::fromXml (*xml);

    if (! state.isValid())
        return;

    if (auto parameterState = state.getChildWithName (parameters.state.getType()); parameterState.isValid())
        parameters.replaceState (parameterState);

    const auto encoded = state.getProperty ("audio").toString();

    if (encoded.isNotEmpty())
    {
        juce::MemoryBlock audioData;
        juce::MemoryOutputStream decodedStream (audioData, false);

        if (juce::Base64::convertFromBase64 (decodedStream, encoded))
        {
            const auto fallbackRate = (double) state.getProperty ("audioSampleRate", 48000.0);
            juce::String error;

            auto decoded = sources.decodeFromMemory (state.getProperty ("sourceName", "EMBEDDED SOURCE").toString(),
                                                     audioData.getData(), audioData.getSize(),
                                                     fallbackRate, error);

            if (decoded != nullptr && decoded->getOriginal() != nullptr)
            {
                source = decoded;
                const auto& original = source->getOriginal();

                publishWorkingBuffer (original, { 0, original->getNumSamples() }, "SOURCE", false);
                history.reset (original, { 0, original->getNumSamples() }, "SOURCE");
                regions.clearRegions();
            }
        }
    }

    const TimeSelection restored { (juce::int64) state.getProperty ("selectionStart", 0),
                                   (juce::int64) state.getProperty ("selectionEnd", 0) };

    regions.setSelection (restored);
    engine.setLoopRange (restored.length() > 0 ? restored : TimeSelection { 0, getWorkingLength() });
    engine.setPositionSamples ((juce::int64) state.getProperty ("playPosition", 0));
    engine.setPlaying (false);

    currentProgram = (int) state.getProperty ("program", 0);
    activeEngine.store ((int) state.getProperty ("activeEngine", 0));

    if (auto midiTree = state.getChildWithName ("MIDI"); midiTree.isValid())
    {
        for (int i = 0; i < numMidiLearnTargets; ++i)
            midiCc[(size_t) i].store ((int) midiTree.getProperty ("m" + juce::String (i), -1));
    }

    if (auto regionTree = state.getChildWithName ("REGIONS"); regionTree.isValid())
    {
        for (int i = 0; i < regionTree.getNumChildren(); ++i)
        {
            const auto node = regionTree.getChild (i);
            Region region;
            region.id = (int) node.getProperty ("id", i + 1);
            region.name = node.getProperty ("name", "REGION").toString();
            region.start = (juce::int64) node.getProperty ("start", 0);
            region.end = (juce::int64) node.getProperty ("end", 0);
            region.colour = (juce::uint32) (juce::int64) node.getProperty ("colour", (juce::int64) 0xff8b5cf6);
            regions.addExistingRegion (region);
        }
    }

    notifyStateChanged();
    updateStatus ("SESSION RESTORED / " + getSourceName().toUpperCase());
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AcnaAudioProcessor();
}
