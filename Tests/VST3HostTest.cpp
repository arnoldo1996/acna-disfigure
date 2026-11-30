#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <cmath>
#include <iostream>
#include <memory>

namespace
{
    int failures = 0;

    void check (bool condition, const juce::String& message)
    {
        if (condition)
        {
            std::cout << "PASS  " << message.toStdString() << '\n';
        }
        else
        {
            ++failures;
            std::cout << "FAIL  " << message.toStdString() << '\n';
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    juce::AudioPluginFormatManager formatManager;
    formatManager.addDefaultFormats();

    const auto pluginFile = argc > 1
                                ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                : juce::File::getCurrentWorkingDirectory()
                                      .getChildFile ("build/ACNA_DISFIGURE_artefacts/Release/VST3/ACNA DISFIGURE.vst3");

    check (pluginFile.exists(), "VST3 bundle exists");

    juce::OwnedArray<juce::PluginDescription> descriptions;

    for (int i = 0; i < formatManager.getNumFormats(); ++i)
    {
        auto* format = formatManager.getFormat (i);

        if (format->getName() == "VST3")
        {
            format->findAllTypesForFile (descriptions, pluginFile.getFullPathName());

            if (descriptions.isEmpty())
            {
                format->findAllTypesForFile (
                    descriptions,
                    pluginFile.getChildFile ("Contents/x86_64-win/ACNA DISFIGURE.vst3").getFullPathName());
            }
        }
    }

    check (! descriptions.isEmpty(), "VST3 type discovered");

    if (descriptions.isEmpty())
        return 1;

    juce::String error;
    std::unique_ptr<juce::AudioPluginInstance> instance (
        formatManager.createPluginInstance (*descriptions[0], 48000.0, 512, error));

    check (instance != nullptr, "VST3 instance created" + (error.isNotEmpty() ? ": " + error : juce::String()));

    if (instance == nullptr)
        return 1;

    instance->enableAllBuses();
    instance->prepareToPlay (48000.0, 512);

    check (instance->getParameters().size() >= 7, "VST3 exposes the parameter set");
    check (instance->getNumPrograms() >= 5, "VST3 exposes the factory patches");
    check (instance->getProgramName (1).isNotEmpty(), "Program names are populated");

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    bool finite = true;

    for (int block = 0; block < 20; ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            const auto value = 0.3f * std::sin (juce::MathConstants<float>::twoPi * 440.0f
                                                * (float) (block * 512 + i) / 48000.0f);
            buffer.setSample (0, i, value);
            buffer.setSample (1, i, value);
        }

        instance->processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                finite = finite && std::isfinite (buffer.getSample (ch, i));
    }

    check (finite, "VST3 processBlock produces finite output");

    juce::MemoryBlock state;
    instance->getStateInformation (state);
    check (state.getSize() > 0, "VST3 serialises state");

    instance->setStateInformation (state.getData(), (int) state.getSize());
    check (instance->getParameters().size() >= 7, "VST3 restores state without losing parameters");

    if (instance->hasEditor())
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (instance->createEditorIfNeeded());
        check (editor != nullptr, "VST3 editor created");

        if (editor != nullptr)
            check (editor->getWidth() == 1440 && editor->getHeight() == 900,
                   "VST3 editor uses the 1440x900 layout");
    }

    std::cout << (failures == 0 ? "VST3 host validation passed.\n" : "VST3 host validation FAILED.\n");
    return failures == 0 ? 0 : 1;
}
