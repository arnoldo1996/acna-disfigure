#include "AcnaLookAndFeel.h"

#include "AcnaTheme.h"

namespace acna
{

using namespace theme;

AcnaLookAndFeel::AcnaLookAndFeel()
{
    setColourScheme ({
        background,       // windowBackground
        panel,            // widgetBackground
        panel,            // menuBackground
        edge,             // outline
        text,             // defaultText
        panelTop,         // defaultFill
        background,       // highlightedText
        violet,           // highlightedFill
        text              // menuText
    });

    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, violet.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, background);
    setColour (juce::Slider::rotarySliderFillColourId, violet);
    setColour (juce::Slider::rotarySliderOutlineColourId, edge);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, panelDeep);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, edge);
    setColour (juce::TextEditor::highlightColourId, violet.withAlpha (0.4f));
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, violet);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, background);
    setColour (juce::ComboBox::backgroundColourId, panelDeep);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, edge);
    setColour (juce::ComboBox::arrowColourId, muted);
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::ScrollBar::thumbColourId, edgeBright.withAlpha (0.7f));
}

//==============================================================================
void AcnaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float rotaryStartAngle,
                                        float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (5.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const juce::Point<float> centre (bounds.getCentreX(), bounds.getCentreY());
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const bool enabled = slider.isEnabled();
    const auto fillColour = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const auto accent = enabled ? fillColour : fillColour.withAlpha (0.3f);

    // Track.
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f,
                         0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (edge.withAlpha (0.9f));
    g.strokePath (track, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    // Active arc with a violet-to-cyan sweep.
    if (sliderPos > 0.001f)
    {
        juce::Path active;
        active.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f,
                              0.0f, rotaryStartAngle, angle, true);

        juce::ColourGradient gradient (accent.brighter (0.15f), bounds.getX(), bounds.getY(),
                                       cyan.withAlpha (enabled ? 0.9f : 0.3f),
                                       bounds.getRight(), bounds.getBottom(), false);
        g.setGradientFill (gradient);
        g.strokePath (active, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
    }

    // Body.
    const auto body = juce::Rectangle<float> (radius * 1.16f, radius * 1.16f).withCentre (centre);
    juce::ColourGradient bodyGradient (panelTop, body.getX(), body.getY(),
                                       backgroundLow, body.getRight(), body.getBottom(), false);
    g.setGradientFill (bodyGradient);
    g.fillEllipse (body);
    g.setColour (edgeBright.withAlpha (0.55f));
    g.drawEllipse (body.reduced (0.5f), 1.0f);

    // Pointer.
    const float pointerLength = radius * 0.55f;
    const juce::Point<float> tip (centre.x + std::sin (angle) * pointerLength,
                                  centre.y - std::cos (angle) * pointerLength);
    g.setColour (enabled ? text.withAlpha (0.85f) : faint);
    g.drawLine ({ centre, tip }, 1.8f);
    g.setColour (accent);
    g.fillEllipse (juce::Rectangle<float> (3.2f, 3.2f).withCentre (tip));
}

void AcnaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                            const juce::Colour& backgroundColour,
                                            bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto colour = backgroundColour;

    if (down)
        colour = colour.brighter (0.16f);
    else if (highlighted)
        colour = colour.brighter (0.07f);

    g.setColour (colour);
    g.fillRoundedRectangle (bounds, 3.0f);

    const bool on = button.getToggleState();
    g.setColour (on ? theme::violet.withAlpha (0.95f) : theme::edge);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    if (on)
    {
        g.setColour (theme::violet.withAlpha (0.16f));
        g.fillRoundedRectangle (bounds.reduced (1.0f), 2.5f);
    }
}

void AcnaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                        bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();

    g.setColour (on ? theme::violet.withAlpha (0.2f) : theme::panelDeep);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (on ? theme::violet : theme::edge);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    g.setFont (mono (9.0f, true));
    g.setColour (on ? theme::text : (highlighted || down ? theme::text : theme::muted));
    g.drawText (button.getButtonText(), bounds.reduced (4.0f, 0.0f), juce::Justification::centred);
}

void AcnaLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                    int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (box.isEnabled() ? theme::edge : theme::edge.withAlpha (0.5f));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    const float arrowX = (float) width - 11.0f;
    const float arrowY = (float) height * 0.5f;

    juce::Path arrow;
    arrow.addTriangle (arrowX - 3.0f, arrowY - 2.0f, arrowX + 3.0f, arrowY - 2.0f, arrowX, arrowY + 2.5f);
    g.setColour (box.isEnabled() ? theme::cyan : theme::faint);
    g.fillPath (arrow);
}

void AcnaLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (7, 1, box.getWidth() - 20, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

juce::Font AcnaLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return mono (10.5f);
}

juce::Font AcnaLookAndFeel::getPopupMenuFont()
{
    return mono (11.0f);
}

juce::Font AcnaLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return mono (9.0f, true);
}

} // namespace acna
