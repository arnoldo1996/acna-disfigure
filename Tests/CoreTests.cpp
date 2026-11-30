#include "TestHarness.h"

#include "Audio/AudioEngine.h"
#include "Core/AudioSource.h"
#include "Core/DestructiveOps.h"
#include "Core/EditHistory.h"
#include "Core/PeakCache.h"
#include "Core/RegionManager.h"

using namespace acna;
using namespace acna::test;

namespace
{
    juce::AudioBuffer<float> makeDistinctBuffer (int numSamples, int numChannels, float offset)
    {
        juce::AudioBuffer<float> buffer (numChannels, numSamples);

        for (int channel = 0; channel < numChannels; ++channel)
            for (int i = 0; i < numSamples; ++i)
                buffer.setSample (channel, i, offset + 0.1f * (float) channel
                                                   + 0.4f * (float) i / (float) numSamples);

        return buffer;
    }

    juce::File writeTestWav (const juce::AudioBuffer<float>& buffer, double sampleRate)
    {
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                        .getChildFile ("acna_import_test_" + juce::String (juce::Random::getSystemRandom().nextInt()) + ".wav");

        file.deleteFile();

        juce::WavAudioFormat format;
        std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());

        if (stream == nullptr)
            return {};

        std::unique_ptr<juce::AudioFormatWriter> writer (
            format.createWriterFor (stream.get(), sampleRate,
                                    (unsigned int) buffer.getNumChannels(), 24, {}, 0));

        if (writer == nullptr)
            return {};

        stream.release();
        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        writer.reset();

        return file;
    }
}

//==============================================================================
int main()
{
    Runner runner;

    // -------------------------------------------------------------------------
    runner.section ("Waveform operations");

    {
        auto ramp = makeRamp (1000, 1);

        ops::reverse (ramp, 100, 300);
        runner.checkClose (ramp.getSample (0, 100), 299.0f / 999.0f, 1.0e-6, "Reverse moves the last sample first");
        runner.checkClose (ramp.getSample (0, 299), 100.0f / 999.0f, 1.0e-6, "Reverse moves the first sample last");
        runner.checkClose (ramp.getSample (0, 99), 99.0f / 999.0f, 1.0e-6, "Reverse leaves audio before the range untouched");
        runner.checkClose (ramp.getSample (0, 300), 300.0f / 999.0f, 1.0e-6, "Reverse leaves audio after the range untouched");
    }

    {
        auto sine = makeSine (4800, 48000.0, 440.0, 1, 0.8f);
        const auto before = sine.getRMSLevel (0, 0, sine.getNumSamples());

        ops::applyGain (sine, 0, sine.getNumSamples(), -6.0206f);

        runner.checkClose (sine.getRMSLevel (0, 0, sine.getNumSamples()) / before, 0.5, 1.0e-4,
                           "-6 dB gain halves the level");
    }

    {
        auto buffer = makeRamp (1000, 1, 1.0f);
        ops::applyFade (buffer, 0, 1000, true, 1.0f);

        runner.checkClose (buffer.getSample (0, 0), 0.0, 1.0e-6, "Fade in starts at silence");
        runner.checkClose (buffer.getSample (0, 999), 1.0, 1.0e-4, "Fade in ends at unity");
        runner.checkClose (buffer.getSample (0, 500) / (500.0f / 999.0f), 0.5, 0.01,
                           "Fade in is linear at the midpoint");

        auto out = juce::AudioBuffer<float> (1, 1000);

        for (int i = 0; i < 1000; ++i)
            out.setSample (0, i, 1.0f);

        ops::applyFade (out, 0, 1000, false, 1.0f);

        runner.checkClose (out.getSample (0, 0), 1.0, 1.0e-6, "Fade out starts at unity");
        runner.checkClose (out.getSample (0, 999), 0.0, 1.0e-6, "Fade out ends at silence");
    }

    {
        auto buffer = makeSine (4800, 48000.0, 220.0, 2, 0.2f);
        ops::normalize (buffer, 0, 4800, -6.0f);

        const auto peak = buffer.getMagnitude (0, 4800);
        runner.checkClose (gainToDecibels (peak), -6.0, 0.05, "Normalise hits the requested peak");
    }

    {
        auto buffer = makeRamp (1000, 1, 1.0f);

        auto extracted = ops::extract (buffer, 100, 300);
        runner.check (extracted.getNumSamples() == 200, "Extract produces the requested length");
        runner.checkClose (extracted.getSample (0, 0), 100.0f / 999.0f, 1.0e-6, "Extract starts at the selection");

        auto trimmed = ops::removeRange (buffer, 100, 300);
        runner.check (trimmed.getNumSamples() == 800, "Delete removes the requested length");
        runner.checkClose (trimmed.getSample (0, 99), 99.0f / 999.0f, 1.0e-6, "Delete keeps audio before the range");
        runner.checkClose (trimmed.getSample (0, 100), 300.0f / 999.0f, 1.0e-6, "Delete joins the audio after the range");

        juce::AudioBuffer<float> insert (1, 50);

        for (int i = 0; i < 50; ++i)
            insert.setSample (0, i, 2.0f);

        auto inserted = ops::insertBuffer (buffer, 400, insert);
        runner.check (inserted.getNumSamples() == 1050, "Insert grows the buffer by the inserted length");
        runner.checkClose (inserted.getSample (0, 400), 2.0, 1.0e-6, "Insert lands at the requested sample");
        runner.checkClose (inserted.getSample (0, 450), 400.0f / 999.0f, 1.0e-6, "Insert preserves the following audio");
    }

    {
        auto sine = makeSine (48000, 48000.0, 1000.0, 2, 0.5f);
        auto converted = ops::resample (sine, 48000.0, 44100.0);

        runner.check (converted.getNumSamples() == 44100, "Resample produces the expected length");
        runner.checkClose (estimateFrequency (converted, 0, 44100.0), 1000.0, 3.0,
                           "Resample preserves the pitch");
        runner.checkGreater (rms (converted, 1000, 40000), 0.3, "Resample keeps the signal level");
    }

    {
        auto sine = makeSine (4800, 48000.0, 440.0, 1, 0.5f);
        const auto crossing = ops::findZeroCrossing (sine, 1000, 200);
        runner.check (crossing >= 0 && crossing < sine.getNumSamples(), "Zero crossing lands inside the buffer");
        runner.check (sine.getSample (0, crossing - 1) * sine.getSample (0, crossing) <= 0.0f,
                      "Zero crossing sits on a sign change");
    }

    // -------------------------------------------------------------------------
    runner.section ("Peak cache and regions");

    {
        auto buffer = makeDistinctBuffer (10000, 2, 0.0f);
        SampleBuffer sampleBuffer (buffer, 48000.0);

        PeakCache cache;
        cache.build (sampleBuffer);

        runner.check (cache.getNumSamples() == 10000, "Peak cache stores the sample count");
        runner.check (cache.getNumChannels() == 2, "Peak cache stores both channels");

        float minimum = 0.0f, maximum = 0.0f;
        cache.getMinMax (0, 0, 10000, minimum, maximum);

        runner.checkClose (minimum, 0.0, 1.0e-5, "Peak cache minimum matches the buffer");
        runner.checkClose (maximum, 0.4 * 9999.0 / 10000.0, 1.0e-5, "Peak cache maximum matches the buffer");

        cache.getMinMax (1, 5000, 6000, minimum, maximum);
        runner.checkGreater (maximum, 0.25, "Peak cache reports a local maximum");
        runner.check (minimum >= 0.0f, "Peak cache reports a local minimum");
    }

    {
        RegionManager regions;
        regions.setTotalLength (10000);
        regions.setSelection ({ -20, 20000 });

        runner.check (regions.getSelection() == TimeSelection { 0, 10000 },
                      "Selection clamps to the buffer");

        regions.setSelection ({ 1000, 4000 });
        const auto id = regions.addRegionFromSelection ("VERSE");

        runner.check (id > 0, "Region is created from the selection");
        runner.check (regions.getRegions().size() == 1, "Region list holds one region");
        runner.check (regions.getRegions()[0].name == "VERSE", "Region keeps its name");
        runner.check (regions.findRegionAt (2000) != nullptr, "Region lookup finds the region");
        runner.check (regions.findRegionAt (5000) == nullptr, "Region lookup rejects outside samples");
        runner.check (regions.removeRegion (id), "Region can be removed");
        runner.check (regions.getRegions().empty(), "Region list is empty after removal");
    }

    // -------------------------------------------------------------------------
    runner.section ("Edit history");

    {
        EditHistory history (16);

        auto first = makeDistinctBuffer (1000, 2, 0.0f);
        auto firstPtr = std::make_shared<SampleBuffer> (first, 48000.0);
        const auto firstHash = hashBuffer (first);

        history.reset (firstPtr, { 0, 1000 }, "SOURCE");

        runner.check (! history.canUndo(), "Fresh history cannot undo");
        runner.check (history.getUndoDepth() == 0, "Fresh history has no undo depth");

        auto second = makeDistinctBuffer (1000, 2, 0.2f);
        history.commit (std::make_shared<SampleBuffer> (second, 48000.0), { 100, 200 }, "GAIN");

        auto third = makeDistinctBuffer (1000, 2, 0.4f);
        const auto thirdHash = hashBuffer (third);
        history.commit (std::make_shared<SampleBuffer> (third, 48000.0), { 200, 300 }, "REVERSE");

        runner.check (history.getUndoDepth() == 2, "Two edits are undoable");
        runner.check (history.getUndoLabel() == "REVERSE", "Undo label names the last edit");

        runner.check (history.undo(), "Undo succeeds");
        runner.check (history.getCurrent().selection == TimeSelection { 100, 200 },
                      "Undo restores the previous selection");
        runner.check (hashBuffer (history.getCurrent().buffer->audio) != thirdHash,
                      "Undo restores different audio");

        runner.check (history.undo(), "Second undo succeeds");
        runner.check (hashBuffer (history.getCurrent().buffer->audio) == firstHash,
                      "Undo restores the original audio exactly");
        runner.check (! history.canUndo(), "History is back at the origin");

        runner.check (history.redo(), "Redo succeeds");
        runner.check (history.redo(), "Second redo succeeds");
        runner.check (hashBuffer (history.getCurrent().buffer->audio) == thirdHash,
                      "Redo restores the latest audio exactly");

        auto fourth = makeDistinctBuffer (1000, 2, 0.6f);
        history.commit (std::make_shared<SampleBuffer> (fourth, 48000.0), { 400, 500 }, "FADE");
        runner.check (! history.canRedo(), "A new edit discards the redo branch");

        for (int i = 0; i < 40; ++i)
            history.commit (std::make_shared<SampleBuffer> (makeDistinctBuffer (1000, 2, 0.01f * (float) i), 48000.0),
                            { 0, 100 }, "EDIT");

        runner.check (history.getMaximumStates() >= 16, "History limit is respected");
    }

    {
        EditHistory memoryBound (64, 64 * 1024);
        auto large = makeDistinctBuffer (10000, 2, 0.0f); // 80 KB per state

        memoryBound.reset (std::make_shared<SampleBuffer> (large, 48000.0), { 0, 10000 }, "SOURCE");

        for (int i = 0; i < 6; ++i)
            memoryBound.commit (std::make_shared<SampleBuffer> (large, 48000.0), { 0, 10000 }, "EDIT");

        runner.check (memoryBound.getUndoDepth() <= 2,
                      "History trims by memory budget, not only by state count");
    }

    // -------------------------------------------------------------------------
    runner.section ("Source import and session audio");

    SourceManager sources;

    {
        auto audio = makeSine (24000, 48000.0, 440.0, 2, 0.4f);
        const auto file = writeTestWav (audio, 48000.0);

        runner.check (file.existsAsFile(), "Test WAV was written");

        juce::String error;
        auto source = sources.loadFromFile (file, error);

        runner.check (source != nullptr, "WAV imports through SourceManager" + (error.isEmpty() ? juce::String() : ": " + error));

        if (source != nullptr)
        {
            runner.check (source->getNumChannels() == 2, "Imported source is stereo");
            runner.check (source->getNumSamples() == 24000, "Imported source keeps its length");
            runner.checkClose (source->getSampleRate(), 48000.0, 0.5, "Imported source keeps its sample rate");
            runner.checkClose (source->getLengthSeconds(), 0.5, 1.0e-6, "Imported source reports its duration");
            runner.check (source->getOriginal() != nullptr, "Imported source owns immutable audio");
        }

        juce::String missingError;
        runner.check (sources.loadFromFile (juce::File(), missingError) == nullptr,
                      "Missing files are rejected");
        runner.check (missingError.isNotEmpty(), "Missing file reports an error");

        file.deleteFile();
    }

    {
        auto audio = makeSine (4800, 48000.0, 220.0, 1, 0.3f);
        juce::MemoryBlock encoded;
        juce::String error;

        runner.check (SourceManager::encodeToFlac (audio, 48000.0, encoded, error),
                      "Session audio encodes to FLAC" + (error.isEmpty() ? juce::String() : ": " + error));
        runner.check (encoded.getSize() > 0, "Encoded session audio is not empty");

        auto decoded = sources.decodeFromMemory ("EMBEDDED", encoded.getData(), encoded.getSize(), 48000.0, error);

        runner.check (decoded != nullptr, "Embedded audio decodes back" + (error.isEmpty() ? juce::String() : ": " + error));

        if (decoded != nullptr)
        {
            runner.check (decoded->getNumSamples() == 4800, "Round-tripped audio keeps its length");
            runner.checkClose (decoded->getSampleRate(), 48000.0, 0.5, "Round-tripped audio keeps its rate");
            runner.checkClose (rms (decoded->getOriginal()->audio), rms (audio), 0.005,
                               "Round-tripped audio keeps its level");
        }
    }

    // -------------------------------------------------------------------------
    runner.section ("Playback engine");

    {
        AudioEngine engine;
        engine.prepare (48000.0, 512, 2);

        juce::AudioBuffer<float> input (2, 512);
        juce::AudioBuffer<float> output (2, 512);

        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < 512; ++i)
                input.setSample (channel, i, 0.1f * (float) (i % 7));

        output.makeCopyOf (input);
        engine.render (output, 0, 512, &input);

        runner.check (output.getSample (0, 10) == input.getSample (0, 10),
                      "No source means clean passthrough");

        auto sine = makeSine (48000, 48000.0, 440.0, 2, 0.5f);
        engine.setBuffer (std::make_shared<SampleBuffer> (sine, 48000.0));
        engine.setPlaying (true);

        juce::AudioBuffer<float> block (2, 512);
        float energy = 0.0f;

        for (int i = 0; i < 40; ++i)
        {
            engine.render (block, 0, 512, nullptr);
            energy = juce::jmax (energy, block.getMagnitude (0, 512));
        }

        runner.checkGreater (energy, 0.2, "Playback engine produces audio");
        runner.check (engine.getPositionSamples() == 40 * 512, "Transport position advances with the block size");

        engine.setPositionSamples (47000);
        engine.setLoopEnabled (true);
        engine.setLoopRange ({ 1000, 3000 });

        for (int i = 0; i < 20; ++i)
            engine.render (block, 0, 512, nullptr);

        runner.check (engine.getPositionSamples() >= 1000 && engine.getPositionSamples() < 3000,
                      "Looping wraps playback inside the loop range");

        engine.setPlaying (false);
        engine.setGainDecibels (-6.0206f);
        engine.setPositionSamples (0);
        engine.setLoopEnabled (false);
        engine.setPlaying (true);

        for (int i = 0; i < 10; ++i)
            engine.render (block, 0, 512, nullptr);

        engine.setPlaying (false);
        engine.render (block, 0, 512, nullptr);
    }

    return runner.finish ("ACNA core tests");
}
