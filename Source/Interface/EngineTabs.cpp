#include "EngineTabs.h"

#include "AcnaTheme.h"

namespace acna
{

namespace
{
    struct TabName { const char* index; const char* name; const char* state; };

    const TabName tabs[]
    {
        { "01", "PLAY",     "PERF" },
        { "02", "GRAIN",    "LIVE" },
        { "03", "SPECTRAL", "LIVE" },
        { "04", "MATRIX",   "LIVE" },
        { "05", "SOURCE",   "EDIT" }
    };
}

EngineTabs::EngineTabs()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<int> EngineTabs::getTabBounds (int index) const
{
    auto bounds = getLocalBounds().reduced (10, 0);
    constexpr int width = 128;

    return { bounds.getX() + index * width, bounds.getY(), width, bounds.getHeight() };
}

int EngineTabs::tabAt (juce::Point<int> position) const
{
    for (int i = 0; i < (int) std::size (tabs); ++i)
        if (getTabBounds (i).contains (position))
            return i;

    return -1;
}

void EngineTabs::setActiveEngine (int index)
{
    index = juce::jlimit (0, (int) std::size (tabs) - 1, index);

    if (index == active)
        return;

    active = index;
    repaint();
}

void EngineTabs::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour (theme::backgroundLow.withAlpha (0.65f));
    g.fillRect (bounds);
    g.setColour (theme::edge.withAlpha (0.9f));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    for (int i = 0; i < (int) std::size (tabs); ++i)
    {
        const auto area = getTabBounds (i).toFloat().reduced (1.0f, 3.0f);
        const bool isActive = i == active;
        const bool isHovered = i == hovered;

        if (isActive)
        {
            juce::ColourGradient gradient (theme::violet.withAlpha (0.16f), area.getX(), area.getY(),
                                           theme::panelDeep, area.getX(), area.getBottom(), false);
            g.setGradientFill (gradient);
            g.fillRoundedRectangle (area, 4.0f);
        }
        else if (isHovered)
        {
            g.setColour (theme::panel.withAlpha (0.7f));
            g.fillRoundedRectangle (area, 4.0f);
        }

        auto textArea = area.reduced (10.0f, 0.0f);

        g.setFont (theme::mono (7.5f, true));
        g.setColour (isActive ? theme::violet : theme::faint);
        g.drawText (tabs[i].index, textArea.removeFromLeft (22.0f), juce::Justification::centredLeft);

        g.setFont (theme::mono (10.5f, true));
        g.setColour (isActive ? theme::text : (isHovered ? theme::text.withAlpha (0.85f) : theme::muted));
        g.drawText (tabs[i].name, textArea, juce::Justification::centredLeft);

        g.setFont (theme::mono (6.5f));
        g.setColour (isActive ? theme::cyan.withAlpha (0.8f) : theme::faint.withAlpha (0.7f));
        g.drawText (tabs[i].state, area.withTrimmedLeft (area.getWidth() - 36.0f),
                    juce::Justification::centredRight);

        if (isActive)
        {
            g.setColour (theme::violet);
            g.fillRect (juce::Rectangle<float> (area.getX() + 2.0f, area.getBottom() - 2.0f,
                                                area.getWidth() - 4.0f, 2.0f));

            g.setColour (theme::cyan);
            g.fillRect (juce::Rectangle<float> (area.getX() + 2.0f, area.getBottom() - 2.0f,
                                                22.0f, 2.0f));
        }
    }

    // Right-hand hint.
    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::faint);
    g.drawText ("INSTRUMENT FIRST / SPECTRAL SECOND", getLocalBounds().reduced (16, 0),
                juce::Justification::centredRight);
}

void EngineTabs::mouseDown (const juce::MouseEvent& event)
{
    const auto index = tabAt (event.getPosition());

    if (index >= 0 && index != active)
    {
        setActiveEngine (index);

        if (onEngineChanged != nullptr)
            onEngineChanged (index);
    }
}

void EngineTabs::mouseMove (const juce::MouseEvent& event)
{
    const auto index = tabAt (event.getPosition());

    if (index != hovered)
    {
        hovered = index;
        repaint();
    }
}

void EngineTabs::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

} // namespace acna
