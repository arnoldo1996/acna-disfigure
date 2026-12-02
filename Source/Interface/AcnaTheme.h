#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AcnaBrandTheme.h"

namespace acna::theme
{

//==============================================================================
// Near-black indigo, electric violet, spectral cyan.
inline  juce::Colour background    { 0xff07060d };
inline  juce::Colour backgroundLow { 0xff040309 };
inline  juce::Colour panel         { 0xff0e0c18 };
inline  juce::Colour panelDeep     { 0xff0a0812 };
inline  juce::Colour panelTop      { 0xff151228 };
inline  juce::Colour edge          { 0xff231f38 };
inline  juce::Colour edgeBright    { 0xff3b3359 };
inline  juce::Colour text          { 0xffeeebf8 };
inline  juce::Colour muted         { 0xff8b86a6 };
inline  juce::Colour faint         { 0xff4b4664 };

inline const juce::Colour violet        { 0xff8b5cf6 };
inline const juce::Colour violetBright  { 0xffa78bfa };
inline const juce::Colour violetDeep    { 0xff5b21b6 };
inline const juce::Colour cyan          { 0xff22d3ee };
inline const juce::Colour cyanDeep      { 0xff0e7490 };
inline const juce::Colour pink          { 0xfff472b6 };
inline const juce::Colour amber         { 0xfffbbf24 };

//==============================================================================
inline juce::Font mono (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                          height, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font sans (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Segoe UI", height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

/** Wide-ish display lettering for the product name. */
inline juce::Font display (float height)
{
    return juce::Font (juce::FontOptions ("Segoe UI Semibold", height, juce::Font::bold));
}

//==============================================================================
inline void drawBackground (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    juce::ColourGradient gradient (background, bounds.getX(), bounds.getY(),
                                   backgroundLow, bounds.getRight(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillAll();

    // Faint measurement grid.
    g.setColour (juce::Colour (0xff151228).withAlpha (0.55f));

    for (float x = 0.0f; x < bounds.getWidth(); x += 28.0f)
        g.drawVerticalLine ((int) x, 0.0f, bounds.getHeight());

    for (float y = 0.0f; y < bounds.getHeight(); y += 28.0f)
        g.drawHorizontalLine ((int) y, 0.0f, bounds.getWidth());
}

//==============================================================================
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> bounds,
                       juce::Colour accentColour, const juce::String& title,
                       const juce::String& index = {})
{
    juce::ColourGradient gradient (panelTop, bounds.getX(), bounds.getY(),
                                   panelDeep, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (edge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    g.setColour (accentColour.withAlpha (0.9f));
    g.fillRoundedRectangle (bounds.getX() + 1.0f, bounds.getY() + 1.0f,
                            bounds.getWidth() - 2.0f, 1.6f, 1.0f);

    auto header = bounds.reduced (12.0f, 9.0f).removeFromTop (14.0f);

    if (index.isNotEmpty())
    {
        g.setFont (mono (9.0f, true));
        g.setColour (accentColour);
        g.drawText (index, header.removeFromLeft (22.0f), juce::Justification::centredLeft);
    }

    g.setFont (mono (9.0f, true));
    g.setColour (text.withAlpha (0.88f));
    g.drawText (title.toUpperCase(), header, juce::Justification::centredLeft);
}

//==============================================================================
/** The DISFIGURE mark: a spectral prism with the light fanned into bands. */
inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    juce::Path triangle;
    triangle.startNewSubPath (bounds.getCentreX(), bounds.getY());
    triangle.lineTo (bounds.getRight(), bounds.getBottom());
    triangle.lineTo (bounds.getX(), bounds.getBottom());
    triangle.closeSubPath();

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (triangle);

    juce::ColourGradient gradient (violetBright, bounds.getX(), bounds.getY(),
                                   cyan, bounds.getRight(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRect (bounds);

    // Spectral banding cut out of the prism.
    g.setColour (background);
    const float lineHeight = juce::jmax (1.5f, bounds.getHeight() * 0.035f);
    const int bands = 7;

    for (int band = 0; band < bands; ++band)
    {
        const auto y = bounds.getY() + bounds.getHeight() * (0.32f + 0.6f * (float) band / (float) bands);
        const auto width = bounds.getWidth() * (0.42f + 0.06f * (float) band);
        g.fillRect (juce::Rectangle<float> (bounds.getCentreX() - width * 0.5f, y, width, lineHeight));
    }
}

//==============================================================================
inline void drawGrip (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (faint.withAlpha (0.65f));

    for (int row = 0; row < 3; ++row)
    {
        const float y = area.getY() + 1.0f + (float) row * 3.5f;

        for (int column = 0; column < 3; ++column)
            g.fillEllipse (area.getX() + (float) column * 3.5f, y, 1.4f, 1.4f);
    }
}

//==============================================================================
/** Small technical chip used in the header and status rows. */
inline void drawChip (juce::Graphics& g, juce::Rectangle<float> bounds,
                      const juce::String& label, const juce::String& value,
                      juce::Colour accent)
{
    g.setColour (panelDeep.withAlpha (0.85f));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (edge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    auto inner = bounds.reduced (8.0f, 3.0f);
    auto labelRow = inner.removeFromTop (inner.getHeight() * 0.45f);

    g.setFont (mono (7.5f, true));
    g.setColour (faint.brighter (0.25f));
    g.drawText (label, labelRow, juce::Justification::centredLeft);

    g.setFont (mono (10.0f, true));
    g.setColour (accent.withAlpha (0.95f));
    g.drawText (value, inner, juce::Justification::centredLeft);
}


inline void refreshBrandPalette()
{
    const auto& p = acna::brandtheme::palette();
    background = p.background;
    backgroundLow = p.backgroundAlt;
    panel = p.surface;
    panelDeep = p.backgroundAlt;
    panelTop = p.surfaceAlt;
    edge = p.border;
    edgeBright = p.borderStrong;
    text = p.text;
    muted = p.textMuted;
    faint = p.textFaint;
}

inline struct BrandThemeInit
{
    BrandThemeInit()
    {
        acna::brandtheme::initProduct (acna::brandtheme::Product::Disfigure);
        refreshBrandPalette();
        acna::brandtheme::addListener ([] { refreshBrandPalette(); });
    }
} brandThemeInit;
} // namespace acna::theme

