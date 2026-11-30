#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Plugin/PluginProcessor.h"

namespace acna
{

//==============================================================================
/** Global toolbar: identity, source readouts, patch selection and import. */
class HeaderBar final : public juce::Component
{
public:
    explicit HeaderBar (AcnaAudioProcessor&);
    ~HeaderBar() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();

    std::function<void()> onImport;
    std::function<void()> onSettings;
    std::function<void()> onSavePreset;
    std::function<void()> onLoadPreset;

private:
    AcnaAudioProcessor& processor;

    juce::TextButton importButton { "IMPORT" };
    juce::ComboBox presetBox;
    juce::TextButton settingsButton { "INFO" };
    juce::Array<juce::File> userPresets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeaderBar)
};

} // namespace acna
