#include "TestHarness.h"

#include "DSP/Analysis/SpectralAnalysis.h"
#include "DSP/Analysis/SpectralDecomposer.h"
#include "DSP/Spectral/SpectralRegionEditor.h"
#include "DSP/Granular/GranularEngine.h"
#include "DSP/Matrix/EffectsRack.h"
#include "DSP/Matrix/GraphRack.h"
#include "DSP/Matrix/ModMatrix.h"
#include "DSP/Spectral/SpectralProcessor.h"
#include "DSP/Stretch/StretchEngine.h"

using namespace acna;
using namespace acna::test;

int main()
{
    Runner runner;

    // -------------------------------------------------------------------------
    runner.section ("Stretch: length, level and determinism");

    constexpr double sampleRate = 48000.0;

    juce::AudioBuffer<float> source = makeSine (48000, sampleRate, 440.0, 2, 0.35f);

    {
        StretchSettings settings;
        settings.stretchRatio = 4.0f;
        settings.fftSize = 2048;
        settings.tonality = 0.5f;

        juce::AudioBuffer<float> output;
        juce::String error;
        std::atomic<float> progress { 0.0f };

        const auto ok = StretchEngine::render (source, sampleRate, settings, output, &progress, nullptr, &error);

        runner.check (ok, "4x stretch renders" + (error.isEmpty() ? juce::String() : ": " + error));
        runner.check (StretchEngine::expectedOutputLength (source.getNumSamples(), settings) == 192000,
                      "Expected output length is ratio times input");
        runner.check (output.getNumSamples() == 192000, "Rendered length matches the ratio exactly");
        runner.check (output.getNumChannels() == 2, "Rendered output keeps both channels");
        runner.check (allFinite (output), "Rendered output is finite");
        runner.checkGreater (rms (output, 2048, output.getNumSamples() - 4096), 0.02,
                             "Rendered output carries energy");
        runner.check (progress.load() >= 0.99f, "Progress reaches completion");

        juce::AudioBuffer<float> second;
        runner.check (StretchEngine::render (source, sampleRate, settings, second),
                      "Second render succeeds");

        runner.check (hashBuffer (output) == hashBuffer (second),
                      "The renderer is deterministic for a fixed seed");
    }

    {
        // Tonality 1 at unity ratio should reconstruct the input rather than
        // smear it, which is the reference behaviour for the phase randomiser.
        StretchSettings settings;
        settings.stretchRatio = 1.0f;
        settings.fftSize = 2048;
        settings.tonality = 1.0f;
        settings.pitchSemitones = 0.0f;

        juce::AudioBuffer<float> output;
        juce::String error;

        runner.check (StretchEngine::render (source, sampleRate, settings, output, nullptr, nullptr, &error),
                      "Unity stretch renders" + (error.isEmpty() ? juce::String() : ": " + error));

        const auto comparisonLength = juce::jmin (source.getNumSamples(), output.getNumSamples()) - 4 * 2048;
        const auto corr = correlation (source, 0, output, 0, 2048, comparisonLength);

        runner.checkGreater (corr, 0.98, "Unity stretch with full tonality reconstructs the input");
    }

    {
        StretchSettings settings;
        settings.stretchRatio = 8.0f;
        settings.fftSize = 2048;
        settings.tonality = 1.0f;

        juce::AudioBuffer<float> output;
        juce::String error;

        runner.check (StretchEngine::render (source, sampleRate, settings, output, nullptr, nullptr, &error),
                      "8x stretch renders");

        const auto frequency = estimateDominantFrequency (output, 0, sampleRate);
        runner.checkClose (frequency, 440.0, 4.0, "Stretch preserves the dominant pitch");
    }

    // -------------------------------------------------------------------------
    runner.section ("Stretch: pitch and stereo");

    {
        StretchSettings settings;
        settings.stretchRatio = 2.0f;
        settings.fftSize = 2048;
        settings.tonality = 1.0f;
        settings.pitchSemitones = 12.0f;

        juce::AudioBuffer<float> output;
        juce::String error;

        runner.check (StretchEngine::render (source, sampleRate, settings, output, nullptr, nullptr, &error),
                      "Octave-up stretch renders" + (error.isEmpty() ? juce::String() : ": " + error));

        runner.check (output.getNumSamples() == 96000,
                      "Pitch shift keeps the requested duration");

        const auto frequency = estimateDominantFrequency (output, 0, sampleRate);
        runner.checkClose (frequency, 880.0, 12.0, "Pitch shift moves the tone by an octave");
    }

    {
        StretchSettings coherent = [] { StretchSettings s; s.stretchRatio = 4.0f; s.fftSize = 2048; s.stereoSpread = 0.0f; s.randomSeed = 7; return s; }();
        StretchSettings wide = coherent;
        wide.stereoSpread = 1.0f;

        juce::AudioBuffer<float> coherentOut, wideOut;

        runner.check (StretchEngine::render (source, sampleRate, coherent, coherentOut), "Coherent render succeeds");
        runner.check (StretchEngine::render (source, sampleRate, wide, wideOut), "Wide render succeeds");

        const auto coherentCorrelation = correlation (coherentOut, 0, coherentOut, 1, 2048, 80000);
        const auto wideCorrelation = correlation (wideOut, 0, wideOut, 1, 2048, 80000);

        runner.checkGreater (coherentCorrelation, 0.99, "Zero spread keeps the channels coherent");
        runner.check (wideCorrelation < coherentCorrelation - 0.1f,
                      "Full spread decorrelates the channels");
    }

    // -------------------------------------------------------------------------
    runner.section ("Stretch: guards");

    {
        StretchSettings settings;
        settings.stretchRatio = 250.0f;
        settings.maximumOutputSeconds = 5.0;

        juce::AudioBuffer<float> output;
        juce::String error;

        runner.check (! StretchEngine::render (source, sampleRate, settings, output, nullptr, nullptr, &error),
                      "Renders beyond the output limit are refused");
        runner.check (error.containsIgnoreCase ("limit") || error.containsIgnoreCase ("seconds"),
                      "The output limit explains itself: " + error);
    }

    {
        StretchSettings settings;
        settings.stretchRatio = 50.0f;
        settings.fftSize = 2048;

        juce::AudioBuffer<float> output;
        std::atomic<bool> cancel { true };
        juce::String error;

        runner.check (! StretchEngine::render (source, sampleRate, settings, output, nullptr, &cancel, &error),
                      "A cancelled render stops");
        runner.check (error.containsIgnoreCase ("cancel"), "Cancellation is reported");
    }

    {
        juce::AudioBuffer<float> empty;
        juce::AudioBuffer<float> output;
        juce::String error;

        runner.check (! StretchEngine::render (empty, sampleRate, StretchSettings{}, output, nullptr, nullptr, &error),
                      "Empty input is rejected");
        runner.check (error.isNotEmpty(), "Empty input reports a reason");
    }

    {
        StretchSettings sanitised;
        sanitised.stretchRatio = 100000.0f;
        sanitised.fftSize = 1000;
        sanitised.pitchSemitones = 96.0f;
        sanitised.sanitise();

        runner.checkClose (sanitised.stretchRatio, 1000.0, 0.001, "Stretch ratio is clamped");
        runner.check (sanitised.fftSize == 1024, "FFT size snaps to a power of two");
        runner.checkClose (sanitised.pitchSemitones, 24.0, 0.001, "Pitch is clamped to two octaves");
    }

    // -------------------------------------------------------------------------
    runner.section ("Spectral ribbon analysis");

    {
        auto tone = makeSine (24000, sampleRate, 1000.0, 2, 0.6f);
        auto image = SpectralAnalysis::analyse (tone, sampleRate, 128);

        runner.check (image.columns == 128, "Spectral image uses the requested column count");
        runner.check (image.bands > 0, "Spectral image has bands");
        runner.check (! image.isEmpty(), "Spectral image is populated");

        int loudestBand = 0;
        float loudest = -1.0f;

        for (int band = 0; band < image.bands; ++band)
        {
            float sum = 0.0f;

            for (int column = 0; column < image.columns; ++column)
                sum += image.get (column, band);

            if (sum > loudest)
            {
                loudest = sum;
                loudestBand = band;
            }
        }

        const auto bandHz = image.lowFrequency
                          * std::pow (image.highFrequency / image.lowFrequency,
                                      ((double) loudestBand + 0.5) / image.bands);

        runner.checkClose (bandHz, 1000.0, 120.0, "Spectral peak lands on the test tone");

        bool inRange = true;

        for (auto value : image.values)
            inRange = inRange && value >= 0.0f && value <= 1.0f;

        runner.check (inRange, "Spectral values are normalised to 0..1");
    }

    {
        juce::AudioBuffer<float> empty;
        auto image = SpectralAnalysis::analyse (empty, sampleRate, 64);

        runner.check (image.isEmpty(), "Empty audio produces an empty spectral image");
    }

    // -------------------------------------------------------------------------
    runner.section ("Granular instrument");

    GrainParameters grain;
    grain.sizeMilliseconds = 200.0f;
    grain.density = 40.0f;
    grain.position = 0.5f;
    grain.positionSpread = 0.0f;
    grain.scanSpeed = 0.0f;
    grain.pitchRandomSemitones = 0.0f;
    grain.reverseProbability = 0.0f;
    grain.stereoWidth = 0.0f;

    VoiceParameters voice;
    voice.attackSeconds = 0.001f;
    voice.decaySeconds = 0.01f;
    voice.sustain = 1.0f;
    voice.releaseSeconds = 0.02f;
    voice.rootNote = 60;
    voice.octave = 0;
    voice.inputLevel = 0.0f;

    auto grainSource = std::make_shared<SampleBuffer> (makeSine (48000, sampleRate, 440.0, 2, 0.5f),
                                                       sampleRate);

    {
        GranularEngine engine;
        engine.prepare (sampleRate, 512, 2);
        engine.setSource (grainSource);
        engine.noteOn (60, 1.0f);

        juce::AudioBuffer<float> output (2, 512);
        juce::AudioBuffer<float> capture (2, 512 * 80);
        capture.clear();

        for (int block = 0; block < 80; ++block)
        {
            output.clear();
            engine.render (output, 0, 512, grain, voice);

            for (int channel = 0; channel < 2; ++channel)
                capture.copyFrom (channel, block * 512, output, channel, 0, 512);
        }

        runner.check (engine.getActiveVoiceCount() == 1, "A note starts one voice");
        runner.check (engine.getVoiceNote (0) == 60, "The voice remembers its note");
        runner.checkGreater (rms (capture, 2048, capture.getNumSamples() - 2048), 0.02,
                             "The granular engine produces audio");
        runner.checkClose (estimateDominantFrequency (capture, 0, sampleRate), 440.0, 12.0,
                           "The grain cloud keeps the source pitch at root note");

        engine.noteOff (60);

        for (int block = 0; block < 120; ++block)
        {
            output.clear();
            engine.render (output, 0, 512, grain, voice);
        }

        runner.check (engine.getActiveVoiceCount() == 0, "Note off retires the voice");
    }

    {
        GranularEngine engine;
        engine.prepare (sampleRate, 512, 2);
        engine.setSource (grainSource);
        engine.noteOn (72, 1.0f); // one octave up

        juce::AudioBuffer<float> output (2, 512);
        juce::AudioBuffer<float> capture (2, 512 * 80);
        capture.clear();

        for (int block = 0; block < 80; ++block)
        {
            output.clear();
            engine.render (output, 0, 512, grain, voice);

            for (int channel = 0; channel < 2; ++channel)
                capture.copyFrom (channel, block * 512, output, channel, 0, 512);
        }

        runner.checkClose (estimateDominantFrequency (capture, 0, sampleRate), 880.0, 25.0,
                           "An octave up doubles the grain playback pitch");

        engine.setDroneEnabled (true);
        engine.setDroneNote (48);

        for (int block = 0; block < 20; ++block)
        {
            output.clear();
            engine.render (output, 0, 512, grain, voice);
        }

        runner.check (engine.getActiveVoiceCount() >= 2, "Drone adds a latched voice");
        runner.check (engine.isDroneEnabled(), "Drone latch is reported");

        engine.setDroneEnabled (false);

        for (int block = 0; block < 120; ++block)
        {
            output.clear();
            engine.render (output, 0, 512, grain, voice);
        }

        runner.check (engine.getActiveVoiceCount() <= 1, "Disabling the drone releases its voice");
    }

    // -------------------------------------------------------------------------
    runner.section ("Spectral stage");

    {
        SpectralProcessor spectral;
        spectral.prepare (sampleRate, 512, 2);
        spectral.reset();

        const auto latency = spectral.getLatencySamples();
        auto input = makeSine (512 * 40, sampleRate, 440.0, 2, 0.4f);

        juce::AudioBuffer<float> processed;
        processed.makeCopyOf (input);

        SpectralParameters parameters;
        parameters.enabled = true;
        parameters.mix = 0.0f;

        for (int block = 0; block * 512 < processed.getNumSamples(); ++block)
            spectral.process (processed, block * 512, 512, parameters);

        float maxDifference = 0.0f;

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < processed.getNumSamples() - latency; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (processed.getSample (channel, i + latency)
                                                      - input.getSample (channel, i)));

        runner.check (latency == SpectralProcessor::fftSize, "Spectral stage reports its latency");
        runner.check (maxDifference < 0.002f, "Zero mix is a latency-aligned dry path");

        // Freeze a tone, then feed silence: the tone must continue.
        SpectralProcessor frozen;
        frozen.prepare (sampleRate, 512, 2);
        frozen.reset();

        auto tone = makeSine (512 * 60, sampleRate, 330.0, 2, 0.4f);

        SpectralParameters freezeParameters;
        freezeParameters.enabled = true;
        freezeParameters.mix = 1.0f;

        for (int block = 0; block < 30; ++block)
            frozen.process (tone, block * 512, 512, freezeParameters);

        freezeParameters.freeze = true;

        juce::AudioBuffer<float> silence (2, 512);

        for (int block = 30; block < 60; ++block)
        {
            silence.clear();
            frozen.process (silence, 0, 512, freezeParameters);
        }

        runner.checkGreater (rms (silence), 0.005, "Freeze sustains the spectrum through silence");
        runner.check (allFinite (silence), "Freeze output is finite");
    }

    {
        SpectralProcessor spectral;
        spectral.prepare (sampleRate, 512, 2);
        spectral.reset();

        auto quiet = makeSine (512 * 20, sampleRate, 500.0, 2, 0.001f);

        SpectralParameters parameters;
        parameters.enabled = true;
        parameters.mix = 1.0f;
        parameters.gateDecibels = -20.0f;

        for (int block = 0; block < 20; ++block)
            spectral.process (quiet, block * 512, 512, parameters);

        runner.check (rms (quiet) < 0.0008f, "Spectral gate removes content below the threshold");
    }

    // -------------------------------------------------------------------------
    runner.section ("Matrix and modulation");

    {
        EffectsRack rack;
        rack.prepare (sampleRate, 512, 2);

        MatrixParameters matrix;
        matrix.fxMix = 0.0f;
        matrix.limiter = false;

        auto input = makeSine (512 * 8, sampleRate, 220.0, 2, 0.3f);
        juce::AudioBuffer<float> processed;
        processed.makeCopyOf (input);

        for (int block = 0; block < 8; ++block)
            rack.process (processed, block * 512, 512, matrix);

        bool identical = true;

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < processed.getNumSamples(); ++i)
                identical = identical && std::abs (processed.getSample (channel, i)
                                                   - input.getSample (channel, i)) < 1.0e-6f;

        runner.check (identical, "Zero FX mix is a bit-clean bypass");

        // Lowpass must remove a 4 kHz tone.
        EffectsRack lowpass;
        lowpass.prepare (sampleRate, 512, 2);

        MatrixParameters filtered;
        filtered.filterMode = 0;
        filtered.filterCutoff = 300.0f;
        filtered.filterResonance = 0.0f;
        filtered.fxMix = 1.0f;
        filtered.limiter = false;
        filtered.compression = 0.0f;
        filtered.driveDecibels = 0.0f;
        filtered.chorus = 0.0f;
        filtered.delayMix = 0.0f;
        filtered.reverbMix = 0.0f;
        filtered.width = 1.0f;

        auto high = makeSine (512 * 8, sampleRate, 4000.0, 2, 0.5f);
        juce::AudioBuffer<float> highProcessed;
        highProcessed.makeCopyOf (high);

        for (int block = 0; block < 8; ++block)
            lowpass.process (highProcessed, block * 512, 512, filtered);

        runner.check (rms (highProcessed, 1024, highProcessed.getNumSamples() - 2048)
                          < rms (high, 1024, high.getNumSamples() - 2048) * 0.2f,
                      "The filter removes content above its cutoff");

        // Limiter catches a hot signal.
        EffectsRack limited;
        limited.prepare (sampleRate, 512, 2);

        MatrixParameters hot = filtered;
        hot.filterMode = 3;
        hot.driveDecibels = 24.0f;
        hot.limiter = true;
        hot.fxMix = 1.0f;

        juce::AudioBuffer<float> hotBuffer (2, 512);

        for (int block = 0; block < 20; ++block)
        {
            fillWithTone (hotBuffer, block);

            for (int channel = 0; channel < 2; ++channel)
                hotBuffer.applyGain (channel, 0, 512, 3.0f);

            limited.process (hotBuffer, 0, 512, hot);
        }

        runner.check (hotBuffer.getMagnitude (0, 512) <= 1.2f, "The limiter keeps the output bounded");
        runner.check (allFinite (hotBuffer), "The limiter output is finite");
    }

    {
        ModMatrix matrix;
        matrix.prepare (sampleRate);

        EngineParameters base;
        base.mod.slots[0].source = (int) ModSource::lfo1;
        base.mod.slots[0].destination = (int) ModDestination::grainDensity;
        base.mod.slots[0].depth = 1.0f;
        base.mod.lfoRate[0] = 2.0f;
        base.mod.lfoShape[0] = 0;

        const auto modulated = matrix.apply (base, 0.1f, 0.5f, 1.0f, 0.0f);

        runner.check (std::abs (modulated.grain.density - base.grain.density) > 0.001f,
                      "A modulation slot changes its destination");
        runner.check (std::abs (matrix.getLfoValue (0)) > 0.0f, "The LFO produces a value");

        EngineParameters centred;
        centred.mod.slots[0].depth = 0.0f;
        const auto unmodulated = matrix.apply (centred, 0.1f, 0.5f, 1.0f, 0.0f);

        runner.checkClose (unmodulated.grain.density, centred.grain.density, 1.0e-6,
                           "Zero depth leaves the parameters untouched");
    }

    // -------------------------------------------------------------------------
    runner.section ("Recombination layers");

    {
        const int length = 96000;
        auto mixed = makeSine (length, sampleRate, 440.0, 2, 0.3f);

        // A short noise burst gives the residual and transient estimators
        // something to find. A long stationary burst would itself look
        // "sustained" to the median filter, which is the expected behaviour of
        // harmonic/noise separation.
        juce::Random random (0x51ee);
        const int burstStart = length / 2;
        const int burstLength = 5760; // 120 ms

        for (int channel = 0; channel < 2; ++channel)
            for (int i = burstStart; i < burstStart + burstLength; ++i)
                mixed.setSample (channel, i, mixed.getSample (channel, i)
                                                 + 0.25f * (random.nextFloat() * 2.0f - 1.0f));

        juce::AudioBuffer<float> harmonic;
        juce::AudioBuffer<float> noise;
        juce::AudioBuffer<float> transients;

        const auto ok = SpectralDecomposer::decompose (mixed, sampleRate, harmonic, noise, transients);

        runner.check (ok, "Decomposition completes");
        runner.check (harmonic.getNumSamples() == length, "Harmonic layer keeps the length");
        runner.check (noise.getNumSamples() == length, "Noise layer keeps the length");
        runner.check (transients.getNumSamples() == length, "Transient layer keeps the length");

        // The three layers must sum back to the input.
        float maxError = 0.0f;

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 2048; i < length - 2048; ++i)
            {
                const auto sum = harmonic.getSample (channel, i)
                               + noise.getSample (channel, i)
                               + transients.getSample (channel, i);
                maxError = juce::jmax (maxError, std::abs (sum - mixed.getSample (channel, i)));
            }

        runner.check (maxError < 0.002f, "Harmonic + noise + transient reconstructs the source");

        runner.checkClose (estimateDominantFrequency (harmonic, 0, sampleRate), 440.0, 8.0,
                           "The harmonic layer keeps the tone");

        const auto noiseBefore = rms (noise, 8000, 30000);
        const auto noiseBurst = rms (noise, burstStart + 1024, 3600);
        runner.checkGreater (noiseBurst, noiseBefore * 1.5, "The noise layer follows the burst");

        const auto transientBefore = rms (transients, 8000, 30000);
        const auto transientBurst = rms (transients, burstStart + 1024, 3600);
        runner.checkGreater (transientBurst, transientBefore * 1.5, "The transient layer follows the burst");
    }

    {
        // Layer routing crossfades two sources in the engine.
        auto lowTone = std::make_shared<SampleBuffer> (makeSine (48000, sampleRate, 220.0, 2, 0.4f), sampleRate);
        auto highTone = std::make_shared<SampleBuffer> (makeSine (48000, sampleRate, 660.0, 2, 0.4f), sampleRate);

        GranularEngine engine;
        engine.prepare (sampleRate, 512, 2);
        engine.setSources (lowTone, highTone, 0.0f);
        engine.noteOn (60, 1.0f);

        juce::AudioBuffer<float> output (2, 512);
        juce::AudioBuffer<float> capture (2, 512 * 60);
        capture.clear();

        for (int block = 0; block < 60; ++block)
        {
            output.clear();
            engine.render (output, 0, 512, grain, voice);
            capture.copyFrom (0, block * 512, output, 0, 0, 512);
        }

        runner.checkClose (estimateDominantFrequency (capture, 0, sampleRate), 220.0, 15.0,
                           "Layer blend 0 plays the primary layer");

        engine.setSources (lowTone, highTone, 1.0f);
        capture.clear();

        for (int block = 0; block < 60; ++block)
        {
            output.clear();
            engine.render (output, 0, 512, grain, voice);
            capture.copyFrom (0, block * 512, output, 0, 0, 512);
        }

        runner.checkClose (estimateDominantFrequency (capture, 0, sampleRate), 660.0, 25.0,
                           "Layer blend 1 plays the secondary layer");
    }

    // -------------------------------------------------------------------------
    runner.section ("Spectral band editing");

    {
        constexpr int length = 96000;
        auto mix = makeSine (length, sampleRate, 1000.0, 2, 0.3f);
        auto high = makeSine (length, sampleRate, 4000.0, 2, 0.3f);

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < length; ++i)
                mix.setSample (channel, i, mix.getSample (channel, i) + high.getSample (channel, i));

        SpectralSelection band;
        band.start = 0;
        band.end = length;
        band.lowHz = 800.0f;
        band.highHz = 1200.0f;
        band.active = true;

        auto isolated = mix;
        runner.check (SpectralRegionEditor::apply (isolated, sampleRate, band,
                                                   SpectralOperation::isolate),
                      "Isolate band applies");
        runner.checkClose (estimateDominantFrequency (isolated, 0, sampleRate), 1000.0, 20.0,
                           "Isolate keeps the tone inside the band");

        auto removed = mix;
        runner.check (SpectralRegionEditor::apply (removed, sampleRate, band,
                                                   SpectralOperation::remove),
                      "Remove band applies");
        runner.checkClose (estimateDominantFrequency (removed, 0, sampleRate), 4000.0, 20.0,
                           "Remove clears the tone inside the band");

        // Time scoping: the second half must be untouched when the band only
        // covers the first second.
        auto scoped = mix;
        SpectralSelection firstHalf = band;
        firstHalf.end = length / 2;

        runner.check (SpectralRegionEditor::apply (scoped, sampleRate, firstHalf,
                                                   SpectralOperation::remove),
                      "Time-scoped band edit applies");

        float maxSecondHalfDifference = 0.0f;

        for (int channel = 0; channel < 2; ++channel)
            for (int i = length / 2 + 4096; i < length; ++i)
                maxSecondHalfDifference = juce::jmax (
                    maxSecondHalfDifference,
                    std::abs (scoped.getSample (channel, i) - mix.getSample (channel, i)));

        runner.check (maxSecondHalfDifference < 1.0e-6f,
                      "Audio outside the painted time range is untouched");
    }

    // -------------------------------------------------------------------------
    runner.section ("Routing graph");

    {
        GraphRack graph;
        graph.prepare (sampleRate, 512, 2);

        MatrixParameters matrix;
        GraphParameters params;

        // Node A: filter on the input, the only node feeding the mix.
        params.nodes[0] = { 1, 0, 1.0f, 0.0f, 1.0f };

        auto buffer = makeSine (512 * 8, sampleRate, 440.0, 2, 0.3f);

        for (int block = 0; block < 8; ++block)
            graph.process (buffer, block * 512, 512, matrix, params);

        runner.check (allFinite (buffer), "Graph output is finite");
        runner.checkGreater (rms (buffer), 0.01, "The graph renders audio");

        // Self-feedback with drive must stay bounded by the limiter.
        graph.reset();
        params.nodes[0] = { 2, 0, 1.0f, 0.85f, 1.0f };

        auto hot = makeSine (512 * 8, sampleRate, 220.0, 2, 0.5f);

        for (int block = 0; block < 8; ++block)
            graph.process (hot, block * 512, 512, matrix, params);

        runner.check (allFinite (hot), "Feedback output is finite");
        runner.check (hot.getMagnitude (0, hot.getNumSamples()) <= 1.2f,
                      "Feedback is bounded by the limiter");

        // Serial routing: B reads A.
        graph.reset();
        params.nodes[0] = { 4, 0, 1.0f, 0.0f, 0.0f }; // A: reverb, not in mix
        params.nodes[1] = { 1, 1, 0.0f, 0.0f, 1.0f }; // B: filter from A

        auto serial = makeSine (512 * 8, sampleRate, 660.0, 2, 0.3f);

        for (int block = 0; block < 8; ++block)
            graph.process (serial, block * 512, 512, matrix, params);

        runner.check (allFinite (serial), "Serial graph routing is finite");
        runner.checkGreater (rms (serial), 0.01, "Serial graph routing produces audio");
    }

    return runner.finish ("ACNA DSP tests");
}
