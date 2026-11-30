#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace acna
{

//==============================================================================
/** Engine selector strip: WAVE / STRETCH / GRAIN / SPECTRAL / MATRIX. */
class EngineTabs final : public juce::Component
{
public:
    EngineTabs();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void setActiveEngine (int index);
    int getActiveEngine() const noexcept { return active; }

    std::function<void (int)> onEngineChanged;

private:
    juce::Rectangle<int> getTabBounds (int index) const;
    int tabAt (juce::Point<int>) const;

    int active = 0;
    int hovered = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EngineTabs)
};

} // namespace acna
