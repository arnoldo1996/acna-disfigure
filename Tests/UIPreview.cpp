#include "Plugin/PluginEditor.h"
#include "Plugin/PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <cmath>
#include <iostream>

/**
    Renders the editor headlessly so the interface can be reviewed without a DAW.

    Usage: ACNA_UI_PREVIEW [outputDirectory]
*/
int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    AcnaAudioProcessor processor;
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    // A synthetic 8 second source with harmonic movement, a noise sweep and
    // stereo width so the spectral ribbon and waveform have something to show.
    constexpr double sampleRate = 48000.0;
    constexpr int numSamples = (int) (sampleRate * 8.0);

    juce::AudioBuffer<float> source (2, numSamples);
    source.clear();

    juce::Random random (0x5eed);

    double phase[6] {};

    for (int i = 0; i < numSamples; ++i)
    {
        const auto t = (double) i / sampleRate;
        const auto env = std::sin (juce::MathConstants<double>::pi * juce::jlimit (0.0, 1.0, t / 8.0));
        const auto chordShift = std::floor (t / 2.0);

        const double roots[] { 110.0, 130.81, 98.0, 146.83 };
        const auto root = roots[(int) chordShift % 4];

        double left = 0.0, right = 0.0;

        for (int voice = 0; voice < 5; ++voice)
        {
            const auto harmonic = 1.0 + (double) voice * 0.5;
            const auto frequency = root * harmonic * (1.0 + 0.002 * (double) voice);
            phase[voice] += juce::MathConstants<double>::twoPi * frequency / sampleRate;

            const auto amplitude = 0.12 / (1.0 + (double) voice * 0.6);
            const auto l = amplitude * std::sin (phase[voice]);
            const auto r = amplitude * std::sin (phase[voice] + 0.35 * (double) voice);

            left += l;
            right += r;
        }

        // Noise sweep that opens and closes across the file.
        const auto sweep = 0.35 * std::exp (-std::pow ((t - 4.0) / 1.6, 2.0));
        left += sweep * (random.nextFloat() * 2.0f - 1.0f);
        right += sweep * (random.nextFloat() * 2.0f - 1.0f);

        const auto fadeIn = juce::jlimit (0.0, 1.0, t / 0.15);
        const auto fadeOut = juce::jlimit (0.0, 1.0, (8.0 - t) / 0.4);
        const auto shape = (float) (env * fadeIn * fadeOut);

        source.setSample (0, i, (float) left * shape);
        source.setSample (1, i, (float) right * shape);
    }

    processor.loadSourceFromBuffer ("VOICE_07", source, sampleRate);

    processor.setSelection ({ (int64_t) (sampleRate * 1.6), (int64_t) (sampleRate * 4.4) });
    processor.addRegionFromSelection();

    processor.setSelection ({ (int64_t) (sampleRate * 2.35), (int64_t) (sampleRate * 3.85) });
    processor.getAudioEngine().setPositionSamples ((int64_t) (sampleRate * 2.9));

    // Play a chord so the instrument panels show real voices and levels.
    processor.postMidiMessage (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100));
    processor.postMidiMessage (juce::MidiMessage::noteOn (1, 55, (juce::uint8) 90));
    processor.postMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 80));
    processor.postMidiMessage (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 70));

    {
        juce::AudioBuffer<float> block (2, 512);
        juce::MidiBuffer midi;

        for (int i = 0; i < 40; ++i)
            processor.processBlock (block, midi);
    }

    // Decompose the source so the layer controls are populated in the shots.
    if (processor.startDecomposition())
    {
        const auto deadline = juce::Time::getMillisecondCounterHiRes() + 30000.0;

        while (processor.isDecomposing()
               && juce::Time::getMillisecondCounterHiRes() < deadline)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);

        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    }

    processor.setParameterRealValue ("layerMode", 4.0f);
    processor.setParameterRealValue ("layerBlend", 0.65f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (250);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    if (editor == nullptr)
    {
        std::cerr << "Failed to create editor\n";
        return 1;
    }

    editor->setSize (1440, 900);
    editor->setVisible (true);

    juce::MessageManager::getInstance()->runDispatchLoopUntil (120);

    auto* acnaEditor = dynamic_cast<AcnaAudioProcessorEditor*> (editor.get());

    const juce::File outputDirectory = argc > 1
                                           ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                           : juce::File::getCurrentWorkingDirectory();

    outputDirectory.createDirectory();

    const juce::StringArray names { "play", "grain", "spectral_engine", "matrix", "source_wave" };

    auto writeSnapshot = [&] (const juce::String& name)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (140);

        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        const auto file = outputDirectory.getChildFile ("acna_" + name + ".png");
        file.deleteFile();

        auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream());

        if (stream == nullptr)
        {
            std::cerr << "Cannot write " << file.getFullPathName() << '\n';
            return false;
        }

        juce::PNGImageFormat png;

        if (! png.writeImageToStream (image, *stream))
        {
            std::cerr << "PNG encode failed\n";
            return false;
        }

        std::cout << "Wrote " << file.getFullPathName() << '\n';
        return true;
    };

    for (int engine = 0; engine < 5; ++engine)
    {
        if (acnaEditor != nullptr)
            acnaEditor->showEngine (engine);

        if (! writeSnapshot (names[engine]))
            return 1;
    }

    // Spectral view of the same source.
    if (acnaEditor != nullptr)
    {
        acnaEditor->showEngine (3);
        acnaEditor->showMatrixPage (1);

        if (! writeSnapshot ("matrix_mod"))
            return 1;

        acnaEditor->showMatrixPage (2);

        if (! writeSnapshot ("routing"))
            return 1;

        acnaEditor->showEngine (1);
        acnaEditor->showGrainPage (1);

        if (! writeSnapshot ("layers"))
            return 1;

        acnaEditor->showEngine (4);
        acnaEditor->showSourcePage (1);

        if (! writeSnapshot ("source_stretch"))
            return 1;

        processor.setSpectralSelection ({ (int64_t) (sampleRate * 2.1), (int64_t) (sampleRate * 3.2),
                                          900.0f, 5200.0f, true });
        acnaEditor->showEngine (2);
        acnaEditor->showViewMode (1);

        if (! writeSnapshot ("spectral"))
            return 1;

        acnaEditor->showEngine (1);
        acnaEditor->showViewMode (2);

        if (! writeSnapshot ("split"))
            return 1;

        // Render an actual 8x stretch of the selection so the screenshot shows a
        // real result rather than an empty promise.
        acnaEditor->showEngine (4);
        acnaEditor->showSourcePage (0);
        acnaEditor->showViewMode (0);

        acna::StretchSettings stretch;
        stretch.stretchRatio = 8.0f;
        stretch.fftSize = 4096;
        stretch.tonality = 0.65f;
        processor.applyStretchSettings (stretch);

        if (processor.startStretchRender())
        {
            const auto deadline = juce::Time::getMillisecondCounterHiRes() + 60000.0;

            while (processor.isRenderingStretch()
                   && juce::Time::getMillisecondCounterHiRes() < deadline)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (30);

            juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        }

        if (! writeSnapshot ("rendered"))
            return 1;
    }

    return 0;
}
