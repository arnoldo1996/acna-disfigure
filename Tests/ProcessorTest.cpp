#include "TestHarness.h"

#include "Core/DestructiveOps.h"
#include "Plugin/PluginProcessor.h"

using namespace acna;
using namespace acna::test;

namespace
{
    void fillWithTestSignal (juce::AudioBuffer<float>& buffer, int blockIndex)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto t = (double) (blockIndex * buffer.getNumSamples() + i) / 48000.0;
                buffer.setSample (channel, i,
                                  0.35f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * t));
            }
    }
}

//==============================================================================
int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    Runner runner;

    AcnaAudioProcessor processor;
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    juce::MidiBuffer midi;

    // -------------------------------------------------------------------------
    runner.section ("Plugin shell and passthrough");

    runner.check (processor.getName() == "ACNA DISFIGURE", "Plugin reports its product name");
    runner.check (processor.getNumPrograms() >= 5, "Factory patches are exposed");
    runner.check (processor.parameters.getParameter (params::stretchRatio) != nullptr,
                  "Stretch ratio is an automatable parameter");
    runner.check (processor.parameters.getParameter (params::masterGain) != nullptr,
                  "Output gain is an automatable parameter");

    {
        juce::AudioBuffer<float> buffer (2, 512);
        fillWithTestSignal (buffer, 0);

        processor.processBlock (buffer, midi);

        runner.check (buffer.getMagnitude (0, 512) < 1.0e-9f,
                      "With no source and no input the instrument is silent");
    }

    // Effect mode: the live input passes through the chain. With the rack and
    // the spectral mix neutralised, the only change is the reported latency.
    {
        processor.setParameterRealValue (params::inputLevel, 1.0f);
        processor.setParameterRealValue (params::spectralOn, 0.0f);
        processor.setParameterRealValue (params::fxMix, 0.0f);
        processor.setParameterRealValue (params::limiter, 0.0f);
        processor.setParameterRealValue (params::compression, 0.0f);
        processor.setParameterRealValue (params::drive, 0.0f);
        processor.setParameterRealValue (params::chorus, 0.0f);
        processor.setParameterRealValue (params::delayMix, 0.0f);
        processor.setParameterRealValue (params::reverbMix, 0.0f);
        processor.setParameterRealValue (params::filterMode, 3.0f);
        processor.setParameterRealValue (params::parallelMix, 0.0f);
        processor.setParameterRealValue (params::masterGain, 0.0f);

        const int blocks = 12;
        juce::AudioBuffer<float> inputStream (2, 512 * blocks);
        juce::AudioBuffer<float> outputStream (2, 512 * blocks);
        juce::AudioBuffer<float> block (2, 512);

        for (int i = 0; i < blocks; ++i)
        {
            fillWithTestSignal (block, i);

            for (int channel = 0; channel < 2; ++channel)
                inputStream.copyFrom (channel, i * 512, block, channel, 0, 512);

            processor.processBlock (block, midi);

            for (int channel = 0; channel < 2; ++channel)
                outputStream.copyFrom (channel, i * 512, block, channel, 0, 512);
        }

        const auto latency = processor.getLatencySamples();
        runner.check (latency == 2048, "The processor reports the spectral stage latency");

        float maxDifference = 0.0f;

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < inputStream.getNumSamples() - latency; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (outputStream.getSample (channel, i + latency)
                                                      - inputStream.getSample (channel, i)));

        runner.check (maxDifference < 1.0e-5f,
                      "Effect mode passes the live input through latency-aligned");

        processor.setParameterRealValue (params::inputLevel, 0.0f);
        processor.setParameterRealValue (params::fxMix, 1.0f);
        processor.setParameterRealValue (params::limiter, 1.0f);
    }

    // -------------------------------------------------------------------------
    runner.section ("Drone instrument");

    processor.setParameterRealValue (params::attack, 0.001f);
    processor.setParameterRealValue (params::decay, 0.01f);
    processor.setParameterRealValue (params::sustain, 1.0f);
    processor.setParameterRealValue (params::release, 0.05f);
    processor.setParameterRealValue (params::grainDensity, 40.0f);
    processor.setParameterRealValue (params::grainSize, 200.0f);
    processor.setParameterRealValue (params::grainSpread, 0.0f);
    processor.setParameterRealValue (params::grainPitchRandom, 0.0f);
    processor.setParameterRealValue (params::grainReverse, 0.0f);
    processor.setParameterRealValue (params::grainScan, 0.0f);
    processor.setParameterRealValue (params::reverbMix, 0.0f);
    processor.setParameterRealValue (params::delayMix, 0.0f);
    processor.setParameterRealValue (params::filterMode, 3.0f);

    auto runBlocks = [&processor, &midi] (int count)
    {
        juce::AudioBuffer<float> block (2, 512);

        for (int i = 0; i < count; ++i)
        {
            block.clear();
            processor.processBlock (block, midi);
        }

        return block.getMagnitude (0, 512);
    };

    {
        processor.loadSourceFromBuffer ("INSTRUMENT", makeSine (96000, 48000.0, 220.0, 2, 0.4f),
                                        48000.0);

        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));

        float peak = 0.0f;

        for (int i = 0; i < 60; ++i)
            peak = juce::jmax (peak, runBlocks (1));

        runner.check (processor.getActiveVoiceCount() == 1, "MIDI note on starts a voice");
        runner.checkGreater (peak, 0.01, "The granular instrument renders audio");
        runner.check (processor.getVoiceNote (0) == 60, "The voice reports its note");
        runner.check (processor.getEnvelopeLevel() > 0.0f, "The envelope follower tracks the output");

        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 60));
        runBlocks (120);

        runner.check (processor.getActiveVoiceCount() == 0, "MIDI note off retires the voice");
    }

    {
        // Hold latch: note off is ignored, a repeated note releases.
        processor.setParameterRealValue (params::hold, 1.0f);
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100));
        runBlocks (30);

        runner.check (processor.getActiveVoiceCount() == 1, "Hold latches a note");

        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 62));
        runBlocks (60);

        runner.check (processor.getActiveVoiceCount() == 1, "Hold ignores note off");

        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100));
        runBlocks (120);

        runner.check (processor.getActiveVoiceCount() == 0, "Repeating a latched note releases it");

        processor.setParameterRealValue (params::hold, 0.0f);
    }

    {
        processor.setParameterRealValue (params::drone, 1.0f);
        runBlocks (30);

        runner.check (processor.getActiveVoiceCount() >= 1, "Drone latches without MIDI");
        runner.check (processor.isDroneEnabled(), "Drone state is reported");

        processor.setParameterRealValue (params::drone, 0.0f);
        runBlocks (200);

        runner.check (processor.getActiveVoiceCount() == 0, "Drone releases when disabled");
    }

    {
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100));
        runBlocks (10);

        runner.check (processor.getActiveVoiceCount() == 1, "A note is sounding before panic");

        processor.panic();
        runBlocks (10);

        runner.check (processor.getActiveVoiceCount() == 0, "Panic kills every voice");
        runner.check (! processor.isDroneEnabled(), "Panic clears the drone");
    }

    // -------------------------------------------------------------------------
    runner.section ("Performance: chords, mono/legato, bend and macros");

    {
        processor.setParameterRealValue (params::chordMode, 3.0f); // minor 7
        processor.setParameterRealValue (params::voiceMode, 0.0f);
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));
        runBlocks (20);

        runner.check (processor.getActiveVoiceCount() == 4, "Chord memory plays four notes");

        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 60));
        runBlocks (120);
        runner.check (processor.getActiveVoiceCount() == 0, "Chord note off releases every interval");

        processor.setParameterRealValue (params::chordMode, 0.0f);
    }

    {
        processor.setParameterRealValue (params::voiceMode, 1.0f); // mono
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));
        runBlocks (4);
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100));
        runBlocks (4);

        runner.check (processor.getActiveVoiceCount() == 1, "Mono mode keeps one voice");

        bool monoHasNewest = false;

        for (int voice = 0; voice < GranularEngine::maxVoices; ++voice)
            monoHasNewest = monoHasNewest || processor.getVoiceNote (voice) == 64;

        runner.check (monoHasNewest, "Mono mode takes the newest note");

        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 64));
        runBlocks (120);
        runner.check (processor.getActiveVoiceCount() == 0, "Mono note off releases the voice");

        processor.setParameterRealValue (params::voiceMode, 2.0f); // legato
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 55, (juce::uint8) 100));
        runBlocks (4);
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100));
        runBlocks (4);

        runner.check (processor.getActiveVoiceCount() == 1, "Legato keeps one voice");

        bool legatoHasNewest = false;

        for (int voice = 0; voice < GranularEngine::maxVoices; ++voice)
            legatoHasNewest = legatoHasNewest || processor.getVoiceNote (voice) == 57;

        runner.check (legatoHasNewest, "Legato follows the newest note");

        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 57));
        runBlocks (120);
        processor.setParameterRealValue (params::voiceMode, 0.0f);
    }

    {
        // Pitch bend: +12 semitones with a 12-semitone range.
        processor.loadSourceFromBuffer ("BEND", makeSine (48000, 48000.0, 440.0, 2, 0.4f), 48000.0);
        processor.setParameterRealValue (params::bendRange, 12.0f);
        processor.setParameterRealValue (params::grainDensity, 60.0f);
        processor.setParameterRealValue (params::grainSize, 250.0f);
        processor.setParameterRealValue (params::grainSpread, 0.0f);
        processor.setParameterRealValue (params::grainPitchRandom, 0.0f);
        processor.setParameterRealValue (params::grainReverse, 0.0f);
        processor.setParameterRealValue (params::unison, 1.0f);

        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));

        juce::AudioBuffer<float> block (2, 512);
        juce::AudioBuffer<float> capture (2, 512 * 80);
        capture.clear();

        for (int i = 0; i < 80; ++i)
        {
            block.clear();
            processor.processBlock (block, midi);
            capture.copyFrom (0, i * 512, block, 0, 0, 512);
        }

        const auto unbent = estimateDominantFrequency (capture, 0, 48000.0);
        runner.checkClose (unbent, 440.0, 20.0, "Unbent note plays the source pitch");

        processor.postMidiMessage (juce::MidiMessage::pitchWheel (1, 16383));
        runBlocks (2);

        capture.clear();

        for (int i = 0; i < 60; ++i)
        {
            block.clear();
            processor.processBlock (block, midi);
            capture.copyFrom (0, i * 512, block, 0, 0, 512);
        }

        const auto bent = estimateDominantFrequency (capture, 0, 48000.0);
        runner.checkClose (bent, 880.0, 40.0, "Pitch bend raises the note by an octave");

        processor.postMidiMessage (juce::MidiMessage::pitchWheel (1, 8192));
        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 60));
        runBlocks (120);
    }

    {
        // Macros and velocity mapping are visible in the effective parameters.
        processor.setParameterRealValue (params::macro3, 1.0f);
        const auto bright = processor.getEngineParameters();
        processor.setParameterRealValue (params::macro3, 0.0f);
        const auto dark = processor.getEngineParameters();

        runner.checkGreater (bright.matrix.filterCutoff, dark.matrix.filterCutoff,
                             "Macro 3 opens the filter");

        processor.setParameterRealValue (params::macro2, 1.0f);
        const auto frozen = processor.getEngineParameters();
        processor.setParameterRealValue (params::macro2, 0.5f);

        runner.checkGreater (frozen.spectral.mix, 0.5, "Macro 2 raises the spectral mix");
        runner.check (frozen.spectral.enabled, "Macro 2 enables the spectral stage");
    }

    // -------------------------------------------------------------------------
    runner.section ("Arpeggiator");

    {
        processor.setParameterRealValue (params::arpOn, 1.0f);
        processor.setParameterRealValue (params::arpPattern, 0.0f);
        processor.setParameterRealValue (params::arpRate, 8.0f);
        processor.setParameterRealValue (params::arpOctaves, 1.0f);
        processor.setParameterRealValue (params::arpGate, 0.5f);
        processor.setParameterRealValue (params::arpLatch, 0.0f);
        processor.setParameterRealValue (params::chordMode, 0.0f);

        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100));
        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100));

        juce::AudioBuffer<float> block (2, 512);
        bool heard = false;
        std::array<bool, 128> noted {};

        for (int i = 0; i < 120; ++i)
        {
            block.clear();
            processor.processBlock (block, midi);

            if (processor.getActiveVoiceCount() > 0)
                heard = true;

            for (int voice = 0; voice < GranularEngine::maxVoices; ++voice)
            {
                const auto note = processor.getVoiceNote (voice);

                if (note >= 0 && note < 128)
                    noted[(size_t) note] = true;
            }
        }

        runner.check (heard, "The arpeggiator triggers notes");
        runner.check (noted[60] && noted[64] && noted[67], "The arpeggiator cycles the held chord");

        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 60));
        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 64));
        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 67));
        runBlocks (120);

        runner.check (processor.getActiveVoiceCount() == 0, "Arpeggiator stops with the held notes");

        processor.setParameterRealValue (params::arpOn, 0.0f);
    }

    // -------------------------------------------------------------------------
    runner.section ("Recombination pipeline");

    {
        auto layered = makeSine (96000, 48000.0, 330.0, 2, 0.3f);
        juce::Random random (0x33aa);

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 48000; i < 48000 + 5760; ++i)
                layered.setSample (channel, i, layered.getSample (channel, i)
                                                 + 0.25f * (random.nextFloat() * 2.0f - 1.0f));

        processor.loadSourceFromBuffer ("LAYERED", layered, 48000.0);

        runner.check (! processor.hasLayers(), "A new source starts without layers");
        runner.check (processor.startDecomposition(), "Decomposition starts");

        const auto decompositionDeadline = juce::Time::getMillisecondCounterHiRes() + 30000.0;

        while (processor.isDecomposing()
               && juce::Time::getMillisecondCounterHiRes() < decompositionDeadline)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);

        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

        runner.check (! processor.isDecomposing(), "Decomposition finishes");
        runner.check (processor.hasLayers(), "Harmonic, noise and transient layers exist");
        runner.check (processor.getLayerStatus().containsIgnoreCase ("READY"),
                      "Layer status reports readiness: " + processor.getLayerStatus());

        processor.setParameterRealValue (params::chordMode, 0.0f);
        processor.setParameterRealValue (params::layerMode, 1.0f); // harmonic
        juce::MessageManager::getInstance()->runDispatchLoopUntil (250);

        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));

        float layerPeak = 0.0f;

        for (int i = 0; i < 50; ++i)
            layerPeak = juce::jmax (layerPeak, runBlocks (1));

        runner.checkGreater (layerPeak, 0.005, "The instrument plays the harmonic layer");

        processor.setParameterRealValue (params::layerMode, 4.0f); // H / N
        processor.setParameterRealValue (params::layerBlend, 1.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (250);

        juce::AudioBuffer<float> block (2, 512);
        bool finite = true;

        for (int i = 0; i < 20; ++i)
        {
            block.clear();
            processor.processBlock (block, midi);
            finite = finite && allFinite (block);
        }

        runner.check (finite, "H/N layer crossfade renders finite audio");

        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 60));
        runBlocks (120);

        processor.setParameterRealValue (params::layerMode, 0.0f);

        // Any destructive edit invalidates the layers.
        processor.selectAll();
        processor.reverseSelection();
        runner.check (! processor.hasLayers(), "An edit invalidates the decomposition");
        processor.undo();
    }

    // -------------------------------------------------------------------------
    runner.section ("Spectral band editing");

    {
        constexpr int length = 96000;
        auto mix = makeSine (length, 48000.0, 1000.0, 2, 0.3f);
        auto high = makeSine (length, 48000.0, 4000.0, 2, 0.3f);

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < length; ++i)
                mix.setSample (channel, i, mix.getSample (channel, i) + high.getSample (channel, i));

        processor.loadSourceFromBuffer ("BANDS", mix, 48000.0);

        const auto beforeHash = hashBuffer (processor.getWorkingBuffer()->audio);

        SpectralSelection band;
        band.start = 0;
        band.end = length;
        band.lowHz = 800.0f;
        band.highHz = 1200.0f;
        band.active = true;

        processor.setSpectralSelection (band);
        runner.check (processor.getSpectralSelection().isValid(), "Painted band is accepted");

        processor.selectAll();
        runner.check (processor.applySpectralEdit (SpectralOperation::isolate),
                      "Isolate band is applied");

        runner.checkClose (estimateDominantFrequency (processor.getWorkingBuffer()->audio, 0, 48000.0),
                           1000.0, 25.0, "The isolated band keeps only the 1 kHz tone");
        runner.check (! processor.getSpectralSelection().active,
                      "The band selection is consumed by the edit");

        runner.check (processor.undo(), "Band edit can be undone");
        runner.check (hashBuffer (processor.getWorkingBuffer()->audio) == beforeHash,
                      "Undo restores the pre-edit audio exactly");
    }

    // -------------------------------------------------------------------------
    runner.section ("Independent layer engines");

    {
        auto layered = makeSine (96000, 48000.0, 220.0, 2, 0.3f);
        juce::Random random (0x44bb);

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 48000; i < 48000 + 5760; ++i)
                layered.setSample (channel, i, layered.getSample (channel, i)
                                                 + 0.25f * (random.nextFloat() * 2.0f - 1.0f));

        processor.loadSourceFromBuffer ("LAYERED2", layered, 48000.0);

        runner.check (processor.startDecomposition(), "Layer decomposition starts");

        const auto deadline = juce::Time::getMillisecondCounterHiRes() + 30000.0;

        while (processor.isDecomposing()
               && juce::Time::getMillisecondCounterHiRes() < deadline)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);

        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);

        runner.check (processor.hasLayers(), "Independent layers are available");

        processor.setParameterRealValue (params::layerMode, 0.0f); // FULL
        processor.setParameterRealValue (params::layerLevel[0], 1.0f);
        processor.setParameterRealValue (params::layerLevel[1], 0.0f);
        processor.setParameterRealValue (params::layerLevel[2], 0.0f);
        processor.setParameterRealValue (params::layerDensity[0], 2.0f);
        processor.setParameterRealValue (params::layerSize[0], 1.5f);
        processor.setParameterRealValue (params::layerDensity[1], 0.5f);

        processor.postMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));

        float harmonicPeak = 0.0f;

        for (int i = 0; i < 50; ++i)
            harmonicPeak = juce::jmax (harmonicPeak, runBlocks (1));

        runner.checkGreater (harmonicPeak, 0.003, "The harmonic layer engine renders audio");

        processor.setParameterRealValue (params::layerLevel[0], 0.0f);
        runBlocks (8);

        float silentPeak = 0.0f;

        for (int i = 0; i < 30; ++i)
            silentPeak = juce::jmax (silentPeak, runBlocks (1));

        runner.check (silentPeak < harmonicPeak * 0.2f,
                      "Zero layer level removes that layer from the mix");

        processor.setParameterRealValue (params::layerLevel[0], 0.85f);
        processor.setParameterRealValue (params::layerLevel[1], 0.45f);
        runBlocks (8);

        juce::AudioBuffer<float> block (2, 512);
        bool finite = true;

        for (int i = 0; i < 20; ++i)
        {
            block.clear();
            processor.processBlock (block, midi);
            finite = finite && allFinite (block);
        }

        runner.check (finite, "Two independent layer engines mix cleanly");

        processor.postMidiMessage (juce::MidiMessage::noteOff (1, 60));
        runBlocks (120);
        processor.setParameterRealValue (params::layerMode, 0.0f);
        processor.panic();
    }

    // -------------------------------------------------------------------------
    runner.section ("MPE, live stretch and presets");

    {
        processor.loadSourceFromBuffer ("MPE", makeSine (96000, 48000.0, 440.0, 2, 0.4f), 48000.0);
        processor.setParameterRealValue (params::attack, 0.001f);
        processor.setParameterRealValue (params::release, 0.05f);
        processor.setParameterRealValue (params::grainDensity, 60.0f);
        processor.setParameterRealValue (params::grainSize, 250.0f);
        processor.setParameterRealValue (params::grainSpread, 0.0f);
        processor.setParameterRealValue (params::grainPitchRandom, 0.0f);
        processor.setParameterRealValue (params::grainReverse, 0.0f);
        processor.setParameterRealValue (params::bendRange, 12.0f);
        processor.setParameterRealValue (params::chordMode, 0.0f);
        processor.setParameterRealValue (params::voiceMode, 0.0f);

        processor.postMidiMessage (juce::MidiMessage::noteOn (2, 60, (juce::uint8) 100));

        juce::AudioBuffer<float> block (2, 512);
        juce::AudioBuffer<float> capture (2, 512 * 60);

        auto renderCapture = [&] (int blocks)
        {
            capture.clear();

            for (int i = 0; i < blocks; ++i)
            {
                block.clear();
                processor.processBlock (block, midi);
                capture.copyFrom (0, i * 512, block, 0, 0, 512);
            }
        };

        renderCapture (60);

        runner.checkClose (estimateDominantFrequency (capture, 0, 48000.0), 440.0, 20.0,
                           "MPE note on channel 2 plays at the source pitch");

        processor.postMidiMessage (juce::MidiMessage::pitchWheel (2, 16383));
        renderCapture (50);

        runner.checkClose (estimateDominantFrequency (capture, 0, 48000.0), 880.0, 40.0,
                           "MPE pitch bend applies per channel");

        processor.postMidiMessage (juce::MidiMessage::pitchWheel (2, 8192));
        processor.postMidiMessage (juce::MidiMessage::noteOff (2, 60));
        runBlocks (120);
    }

    {
        processor.setParameterRealValue (params::timeStretch, 2.0f);
        const auto stretched = processor.getEngineParameters();
        runner.checkClose (stretched.grain.scanSpeed, 0.5, 0.001,
                           "Live time-stretch maps the rate to the scan speed");

        processor.setParameterRealValue (params::timeStretch, 1.0f);
        const auto neutral = processor.getEngineParameters();
        runner.checkClose (neutral.grain.scanSpeed, 0.0, 0.001,
                           "1.00x live stretch leaves the scan alone");
    }

    {
        auto presetFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                              .getChildFile ("acna_preset_test.acnap");        presetFile.deleteFile();

        processor.setParameterRealValue (params::grainDensity, 42.0f);

        juce::String error;
        runner.check (processor.saveUserPreset (presetFile, error),
                      "User preset saves" + (error.isEmpty() ? juce::String() : ": " + error));
        runner.check (presetFile.existsAsFile(), "Preset file is written");

        processor.setParameterRealValue (params::grainDensity, 5.0f);
        runner.checkClose (processor.parameters.getRawParameterValue (params::grainDensity)->load(),
                           5.0, 0.01, "Parameter changes before loading the preset");

        runner.check (processor.loadUserPreset (presetFile, error),
                      "User preset loads" + (error.isEmpty() ? juce::String() : ": " + error));
        runner.checkClose (processor.parameters.getRawParameterValue (params::grainDensity)->load(),
                           42.0, 0.01, "Preset restores the saved parameter");

        presetFile.deleteFile();
    }

    {
        // MIDI learn: arm macro 1, send CC 74, then move it.
        processor.beginMidiLearn (1);
        runner.check (processor.getMidiLearnTarget() == 1, "MIDI learn arms a macro");

        processor.postMidiMessage (juce::MidiMessage::controllerEvent (1, 74, 127));
        runBlocks (12);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);

        runner.check (processor.getMappedCc (0) == 74, "CC 74 is mapped to macro 1");
        runner.checkClose (processor.parameters.getRawParameterValue (params::macro1)->load(),
                           0.5, 0.02, "Learning does not move the parameter");

        processor.postMidiMessage (juce::MidiMessage::controllerEvent (1, 74, 127));
        runBlocks (12);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);

        runner.checkClose (processor.parameters.getRawParameterValue (params::macro1)->load(),
                           1.0, 0.02, "The mapped controller reaches the macro");

        processor.postMidiMessage (juce::MidiMessage::controllerEvent (1, 74, 0));
        runBlocks (12);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);

        runner.checkClose (processor.parameters.getRawParameterValue (params::macro1)->load(),
                           0.0, 0.02, "The mapped controller moves the macro down");

        processor.beginMidiLearn (0);
    }

    // -------------------------------------------------------------------------
    runner.section ("Source, selection and destructive edits");

    const auto sampleRate = 48000.0;
    auto sourceAudio = makeSine (96000, sampleRate, 220.0, 2, 0.4f);

    // Give the material some shape so spectrograms and edits are visible.
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < sourceAudio.getNumSamples(); ++i)
        {
            const auto envelope = std::exp (-(double) i / 60000.0);
            sourceAudio.setSample (channel, i,
                                   sourceAudio.getSample (channel, i) * (float) envelope
                                   + 0.05f * (float) std::sin (juce::MathConstants<double>::twoPi
                                                               * 55.0 * (double) i / sampleRate));
        }

    processor.loadSourceFromBuffer ("TEST TONE", sourceAudio, sampleRate);

    runner.check (processor.hasSource(), "Source loads from a buffer");
    runner.check (processor.getWorkingLength() == 96000, "Working copy keeps the source length");
    runner.checkClose (processor.getWorkingLengthSeconds(), 2.0, 1.0e-6, "Working copy reports its duration");
    runner.check (! processor.getPeakCache().isEmpty(), "Peak cache is built");
    runner.check (! processor.getSpectralImage().isEmpty(), "Spectral image is built");
    runner.check (processor.getSelection().length() == 96000, "Whole source is selected on load");

    processor.setSelection ({ 12000, 36000 });
    runner.check (processor.getSelection() == TimeSelection { 12000, 36000 },
                  "Selection is stored sample-accurately");

    processor.setSelectionSeconds (0.25, 0.75);
    runner.check (processor.getSelection() == TimeSelection { 12000, 36000 },
                  "Selection can be set in seconds");

    processor.setSelection ({ 12000, 36000 });

    const auto original = processor.getWorkingBuffer();
    const auto originalHash = hashBuffer (original->audio);
    const auto middleBefore = ops::extract (original->audio, 12000, 36000);

    runner.check (processor.reverseSelection(), "Reverse reports success");
    runner.check (processor.getWorkingLength() == 96000, "Reverse keeps the buffer length");

    const auto reversedHash = hashBuffer (processor.getWorkingBuffer()->audio);

    {
        const auto reversed = processor.getWorkingBuffer();
        const auto middleAfter = ops::extract (reversed->audio, 12000, 36000);
        const auto outside = ops::extract (reversed->audio, 0, 12000);
        const auto outsideBefore = ops::extract (original->audio, 0, 12000);

        runner.check (hashBuffer (middleAfter) != hashBuffer (middleBefore),
                      "Reverse changes the selected audio");

        bool mirrored = true;

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < 24000; ++i)
                mirrored = mirrored && std::abs (middleAfter.getSample (channel, i)
                                                 - middleBefore.getSample (channel, 23999 - i)) < 1.0e-7f;

        runner.check (mirrored, "Reverse mirrors the selection exactly");
        runner.check (hashBuffer (outside) == hashBuffer (outsideBefore),
                      "Reverse leaves audio outside the selection untouched");
    }

    runner.check (processor.getUndoLabel().containsIgnoreCase ("REVERSE"), "Undo names the reverse edit");
    runner.check (processor.undo(), "Undo succeeds");
    runner.check (hashBuffer (processor.getWorkingBuffer()->audio) == originalHash,
                  "Undo restores the original audio exactly");

    runner.check (processor.redo(), "Redo succeeds");
    runner.check (hashBuffer (processor.getWorkingBuffer()->audio) == reversedHash,
                  "Redo restores the reversed audio exactly");

    processor.undo();

    // Trim.
    processor.setSelection ({ 1000, 5001 });
    runner.check (processor.trimToSelection(), "Trim reports success");
    runner.check (processor.getWorkingLength() == 4001, "Trim keeps exactly the selection");
    runner.check (processor.getSelection() == TimeSelection { 0, 4001 }, "Trim selects the result");

    runner.check (processor.undo(), "Trim can be undone");
    runner.check (processor.getWorkingLength() == 96000, "Undo restores the pre-trim length");

    runner.check (processor.redo(), "Trim can be redone");
    runner.check (processor.getWorkingLength() == 4001, "Redo restores the trimmed length");
    runner.check (processor.undo(), "Second trim undo succeeds");
    runner.check (processor.getWorkingLength() == 96000, "Working copy is back to full length");

    // Delete.
    processor.setSelection ({ 0, 1000 });
    runner.check (processor.deleteSelection(), "Delete reports success");
    runner.check (processor.getWorkingLength() == 95000, "Delete removes exactly the selection");
    processor.undo();
    runner.check (processor.getWorkingLength() == 96000, "Undo restores the deleted audio");

    // Fades and normalise.
    processor.setSelection ({ 0, 4800 });
    processor.fadeSelection (true);
    runner.checkClose (processor.getWorkingBuffer()->audio.getMagnitude (0, 0, 1), 0.0, 1.0e-4,
                       "Fade in starts at silence");

    processor.normalizeSelection();
    {
        const auto peak = processor.getWorkingBuffer()->audio.getMagnitude (0, 0, 4800);
        runner.checkClose (gainToDecibels (peak), -0.3, 0.1, "Normalise hits the target peak");
    }

    processor.undo();
    processor.undo();
    runner.check (hashBuffer (processor.getWorkingBuffer()->audio) == originalHash,
                  "Fades and normalise undo cleanly");

    // Resample.
    runner.check (processor.resampleWorkingBuffer (44100.0), "Resample reports success");
    runner.check (processor.getWorkingLength() == 88200, "Resample changes the working length");
    runner.checkClose (processor.getWorkingSampleRate(), 44100.0, 0.5, "Resample reports the new rate");
    processor.undo();
    runner.check (processor.getWorkingLength() == 96000, "Undo restores the original rate");

    // Multiplication helper sanity for later comparisons.
    juce::ignoreUnused (sampleRate);

    // -------------------------------------------------------------------------
    runner.section ("Playback through the processor");

    processor.setSelection ({ 0, 48000 });
    processor.getAudioEngine().setPlaying (true);

    juce::AudioBuffer<float> block (2, 512);
    float peak = 0.0f;

    for (int i = 0; i < 24; ++i)
    {
        fillWithTestSignal (block, i);
        processor.processBlock (block, midi);
        peak = juce::jmax (peak, block.getMagnitude (0, 512));
    }

    runner.checkGreater (peak, 0.05, "Playback is audible through processBlock");
    runner.check (processor.getAudioEngine().getPositionSamples() > 0, "Transport advances");

    processor.stopPlayback();

    // -------------------------------------------------------------------------
    runner.section ("Stretch render pipeline");

    processor.setSelection ({ 0, 48000 });

    StretchSettings stretch;
    stretch.stretchRatio = 2.0f;
    stretch.fftSize = 2048;
    stretch.tonality = 0.7f;
    stretch.pitchSemitones = 0.0f;
    processor.applyStretchSettings (stretch);

    runner.check (processor.startStretchRender(), "Stretch render starts");

    const auto deadline = juce::Time::getMillisecondCounterHiRes() + 20000.0;

    while (processor.isRenderingStretch()
           && juce::Time::getMillisecondCounterHiRes() < deadline)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }

    runner.check (! processor.isRenderingStretch(), "Stretch render finishes");

    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    runner.check (processor.getWorkingLength() == 144000,
                  "Stretch replaces the selection with twice its length");
    runner.check (processor.getSelection().length() == 96000, "Stretch result is selected");
    runner.check (processor.getUndoLabel().containsIgnoreCase ("STRETCH"), "Stretch is an undoable edit");
    runner.check (processor.getLastRenderMessage().containsIgnoreCase ("complete"),
                  "Render reports completion: " + processor.getLastRenderMessage());

    runner.check (processor.undo(), "Stretch can be undone");
    runner.check (processor.getWorkingLength() == 96000, "Undo returns to the pre-stretch length");

    // -------------------------------------------------------------------------
    runner.section ("State persistence");

    processor.setSelection ({ 5000, 9000 });
    processor.setCurrentProgram (3);

    juce::MemoryBlock state;
    processor.getStateInformation (state);

    runner.check (state.getSize() > 5000, "State includes embedded audio");

    AcnaAudioProcessor restored;
    restored.setPlayConfigDetails (2, 2, 48000.0, 512);
    restored.prepareToPlay (48000.0, 512);
    restored.setStateInformation (state.getData(), (int) state.getSize());

    runner.check (restored.hasSource(), "Restored session has a source");
    runner.check (restored.getWorkingLength() == processor.getWorkingLength(),
                  "Restored session keeps the working length");
    runner.check (restored.getSelection() == TimeSelection { 5000, 9000 },
                  "Restored session keeps the selection");
    runner.checkClose (restored.getStretchSettings().stretchRatio,
                       processor.getStretchSettings().stretchRatio, 0.01,
                       "Restored session keeps the stretch patch");
    runner.check (restored.getSourceName() == processor.getSourceName(),
                  "Restored session keeps the source name");

    runner.check (restored.getWorkingBuffer() != nullptr, "Restored session has audio");
    runner.checkClose (restored.getWorkingBuffer()->getLengthSeconds(),
                       processor.getWorkingBuffer()->getLengthSeconds(), 1.0e-6,
                       "Restored audio duration matches");

    const auto corr = correlation (restored.getWorkingBuffer()->audio, 0,
                                   processor.getWorkingBuffer()->audio, 0,
                                   0, juce::jmin (restored.getWorkingLength(),
                                                  processor.getWorkingLength()));
    runner.checkGreater (corr, 0.995, "Restored audio matches the original");

    // -------------------------------------------------------------------------
    runner.section ("Edge cases");

    AcnaAudioProcessor empty;
    empty.setPlayConfigDetails (2, 2, 48000.0, 512);
    empty.prepareToPlay (48000.0, 512);

    runner.check (! empty.reverseSelection(), "Edits are refused without a source");
    runner.check (! empty.startStretchRender(), "Stretch is refused without a source");
    runner.check (! empty.undo(), "Undo is refused with empty history");
    runner.check (empty.getSelection().length() == 0, "Empty session has no selection");

    {
        juce::AudioBuffer<float> silence (2, 512);
        empty.processBlock (silence, midi);
        runner.check (allFinite (silence), "Empty session processes without artifacts");
    }

    return runner.finish ("ACNA processor tests");
}
