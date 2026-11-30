#include "WaveformView.h"

#include "AcnaTheme.h"
#include "Core/PeakCache.h"

#include <cmath>
#include <iterator>
#include <vector>

namespace acna
{

namespace
{
    constexpr int toolbarHeight = 24;
    constexpr int rulerHeight = 22;
    constexpr int regionHeight = 13;
    constexpr int gutter = 22;

    juce::Colour heatColour (float value, float alpha)
    {
        value = juce::jlimit (0.0f, 1.0f, value);

        const auto clear = theme::violetDeep.withAlpha (0.0f);
        const auto indigo = juce::Colour (0xff241a5e).withAlpha (0.62f * alpha);
        const auto violet = theme::violet.withAlpha (0.8f * alpha);
        const auto cyan = theme::cyan.withAlpha (0.88f * alpha);
        const auto pale = juce::Colour (0xffc9f7ff).withAlpha (alpha);

        if (value < 0.2f)
            return clear.interpolatedWith (indigo, value / 0.2f);

        if (value < 0.5f)
            return indigo.interpolatedWith (violet, (value - 0.2f) / 0.3f);

        if (value < 0.82f)
            return violet.interpolatedWith (cyan, (value - 0.5f) / 0.32f);

        return cyan.interpolatedWith (pale, (value - 0.82f) / 0.18f);
    }

    juce::String timeTickLabel (double seconds, double step)
    {
        if (step < 0.1)
            return juce::String (seconds, 3) + "s";

        if (step < 1.0)
            return juce::String (seconds, 2) + "s";

        const int totalSeconds = (int) std::round (seconds);

        if (step >= 60.0)
            return juce::String (totalSeconds / 60) + ":"
                 + juce::String (totalSeconds % 60).paddedLeft ('0', 2);

        return juce::String (totalSeconds) + "s";
    }

    double chooseTickStep (double visibleSeconds, double pixelsPerSecond)
    {
        static const double candidates[]
        {
            0.0005, 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5,
            1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0
        };

        const double minimumSpacing = 78.0;

        for (auto candidate : candidates)
            if (candidate * pixelsPerSecond >= minimumSpacing)
                return candidate;

        juce::ignoreUnused (visibleSeconds);
        return candidates[std::size (candidates) - 1];
    }
}

//==============================================================================
WaveformView::WaveformView (AcnaAudioProcessor& owner)
    : processor (owner)
{
    setWantsKeyboardFocus (true);
    setOpaque (false);
}

//==============================================================================
void WaveformView::refresh()
{
    const auto length = (int) processor.getWorkingLength();
    const auto name = processor.getSourceName();
    const auto* identity = processor.getWorkingBuffer().get();

    const bool lengthChanged = length != cachedLength || name != cachedSourceName;
    const bool contentChanged = identity != cachedBufferIdentity;

    cachedLength = length;
    cachedSourceName = name;
    cachedBufferIdentity = identity;

    if (lengthChanged)
        zoomToFit();
    else if (getWidth() != cachedViewWidth)
        clampView();

    if (lengthChanged || contentChanged)
        rebuildSpectralLayer();

    repaint();
}

void WaveformView::zoomToFit()
{
    const auto width = juce::jmax (1, getLaneArea().getWidth());
    const auto total = (double) juce::jmax ((int64_t) 1, processor.getWorkingLength());

    viewStart = 0.0;
    samplesPerPixel = total / (double) width;
    cachedViewWidth = getWidth();
}

void WaveformView::zoomBy (double factor, float anchorX)
{
    const auto total = (double) juce::jmax ((int64_t) 1, processor.getWorkingLength());
    const auto laneArea = getLaneArea();
    const auto width = juce::jmax (1, laneArea.getWidth());

    const auto anchor = anchorX >= 0.0f ? anchorX : (float) laneArea.getCentreX();
    const auto anchorSample = viewStart + (double) (anchor - (float) laneArea.getX()) * samplesPerPixel;

    samplesPerPixel = juce::jlimit (0.02, total / (double) width, samplesPerPixel / factor);

    viewStart = anchorSample - (double) (anchor - (float) laneArea.getX()) * samplesPerPixel;
    clampView();
    repaint();
}

void WaveformView::clampView()
{
    const auto total = (double) juce::jmax ((int64_t) 1, processor.getWorkingLength());
    const auto width = juce::jmax (1, getLaneArea().getWidth());
    const auto visible = samplesPerPixel * (double) width;

    if (visible >= total)
    {
        viewStart = 0.0;
        return;
    }

    viewStart = juce::jlimit (0.0, total - visible, viewStart);
}

void WaveformView::rebuildSpectralLayer()
{
    const auto& image = processor.getSpectralImage();

    if (image.isEmpty() || processor.getWorkingLength() <= 0)
    {
        spectralLayer = {};
        return;
    }

    const int width = 1024;
    const int height = 220;
    spectralLayer = juce::Image (juce::Image::ARGB, width, height, true);
    juce::Graphics g (spectralLayer);

    for (int x = 0; x < width; ++x)
    {
        const int column = juce::jlimit (0, image.columns - 1, x * image.columns / width);

        for (int y = 0; y < height; ++y)
        {
            // Top of the image is the highest frequency.
            const int band = juce::jlimit (0, image.bands - 1,
                                           (image.bands - 1) - y * image.bands / height);
            const auto value = image.get (column, band);

            if (value <= 0.02f)
                continue;

            const auto boosted = std::pow (value, 0.85f);
            const auto alpha = juce::jlimit (0.0f, 1.0f, 0.16f + 0.84f * boosted);
            g.setColour (heatColour (boosted, alpha));
            g.fillRect (x, y, 1, 1);
        }
    }
}

void WaveformView::setViewMode (int mode)
{
    mode = juce::jlimit (0, 2, mode);

    if (mode == viewMode)
        return;

    viewMode = mode;
    repaint();

    if (onViewChanged != nullptr)
        onViewChanged();
}

void WaveformView::setFollowPlayhead (bool shouldFollow)
{
    followPlayhead = shouldFollow;
}

void WaveformView::setPaintMode (bool shouldPaint)
{
    paintMode = shouldPaint;

    if (paintMode && viewMode == 0)
        setViewMode (1);

    setMouseCursor (paintMode ? juce::MouseCursor::CrosshairCursor
                              : juce::MouseCursor::NormalCursor);
    repaint();

    if (onViewChanged != nullptr)
        onViewChanged();
}

juce::Rectangle<int> WaveformView::getSpectrumAreaAt (juce::Point<int> position) const
{
    if (viewMode == 0)
        return {};

    auto areaFor = [] (juce::Rectangle<int> lane, int mode)
    {
        if (mode == 1)
            return lane;

        if (mode == 2)
            return lane.withHeight ((int) ((float) lane.getHeight() * 0.52f));

        return juce::Rectangle<int>();
    };

    const auto lanes = getLaneArea();
    const auto channels = juce::jlimit (1, 2, processor.getSource() != nullptr
                                              ? processor.getSource()->getNumChannels()
                                              : 2);

    if (channels <= 1)
        return areaFor (lanes, viewMode);

    const auto half = lanes.getHeight() / 2;

    if (position.y < lanes.getY() + half)
        return areaFor (lanes.withHeight (half - 1), viewMode);

    return areaFor (lanes.withTrimmedTop (half + 1), viewMode);
}

float WaveformView::hzToY (float frequency, juce::Rectangle<int> area) const
{
    const auto& image = processor.getSpectralImage();
    const auto low = (float) (image.columns > 0 ? image.lowFrequency : 40.0);
    const auto high = (float) (image.columns > 0 ? image.highFrequency : 18000.0);

    const auto clamped = juce::jlimit (low * 1.001f, high * 0.999f, frequency);
    const auto normalised = std::log (clamped / low) / std::log (high / low);

    return (float) area.getBottom() - (float) normalised * (float) area.getHeight();
}

float WaveformView::yToHz (float y, juce::Rectangle<int> area) const
{
    const auto& image = processor.getSpectralImage();
    const auto low = (float) (image.columns > 0 ? image.lowFrequency : 40.0);
    const auto high = (float) (image.columns > 0 ? image.highFrequency : 18000.0);

    const auto normalised = juce::jlimit (0.0f, 1.0f,
                                          ((float) area.getBottom() - y) / (float) area.getHeight());

    return low * std::pow (high / low, normalised);
}

//==============================================================================
juce::Rectangle<int> WaveformView::getToolbarArea() const
{
    return getLocalBounds().reduced (10, 8).withTrimmedTop (20).removeFromTop (toolbarHeight);
}

juce::Rectangle<int> WaveformView::getRulerArea() const
{
    auto bounds = getLocalBounds().reduced (10, 8);
    bounds.removeFromTop (20 + toolbarHeight);
    return bounds.removeFromTop (rulerHeight);
}

juce::Rectangle<int> WaveformView::getRegionArea() const
{
    auto bounds = getLocalBounds().reduced (10, 8);
    bounds.removeFromTop (20 + toolbarHeight + rulerHeight);
    return bounds.removeFromTop (regionHeight);
}

juce::Rectangle<int> WaveformView::getLaneArea() const
{
    auto bounds = getLocalBounds().reduced (10, 8);
    bounds.removeFromTop (20 + toolbarHeight + rulerHeight + regionHeight);
    bounds.removeFromBottom (2);
    return bounds;
}

juce::Rectangle<int> WaveformView::getModeButton (int index) const
{
    auto toolbar = getToolbarArea();
    const auto groupRight = toolbar.getRight() - (18 + 2 + 18 + 4 + 44 + 8);
    const auto groupLeft = groupRight - (4 * 46);

    return juce::Rectangle<int> (groupLeft + index * 46, toolbar.getY(), 46, toolbar.getHeight())
               .reduced (2, 2);
}

juce::Rectangle<int> WaveformView::getPaintButton() const
{
    return getModeButton (3);
}

juce::Rectangle<int> WaveformView::getFitButton() const
{
    auto toolbar = getToolbarArea();
    const auto right = toolbar.getRight() - (18 + 2 + 18 + 4);

    return juce::Rectangle<int> (right - 44, toolbar.getY(), 44, toolbar.getHeight()).reduced (2, 2);
}

juce::Rectangle<int> WaveformView::getZoomInButton() const
{
    auto toolbar = getToolbarArea();

    return juce::Rectangle<int> (toolbar.getRight() - 18, toolbar.getY(), 18, toolbar.getHeight())
               .reduced (1, 2);
}

juce::Rectangle<int> WaveformView::getZoomOutButton() const
{
    auto toolbar = getToolbarArea();

    return juce::Rectangle<int> (toolbar.getRight() - 18 - 2 - 18, toolbar.getY(), 18, toolbar.getHeight())
               .reduced (1, 2);
}

//==============================================================================
float WaveformView::sampleToX (double sample) const
{
    const auto lane = getLaneArea();
    return (float) lane.getX()
         + (float) ((sample - viewStart) / samplesPerPixel);
}

double WaveformView::xToSample (float x) const
{
    const auto lane = getLaneArea();
    return viewStart + (double) (x - (float) lane.getX()) * samplesPerPixel;
}

double WaveformView::getVisibleSamples() const
{
    return samplesPerPixel * (double) juce::jmax (1, getLaneArea().getWidth());
}

//==============================================================================
void WaveformView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    theme::drawPanel (g, bounds, theme::violet,
                      "SOURCE / " + processor.getSourceName(), "01");

    paintToolbar (g, getToolbarArea());

    if (processor.getWorkingLength() <= 0)
    {
        paintEmptyState (g, getLaneArea());
        return;
    }

    paintRuler (g, getRulerArea());
    paintRegions (g, getRegionArea());
    paintLanes (g, getLaneArea());

    auto content = getRulerArea().getUnion (getRegionArea().getUnion (getLaneArea()));
    paintSelectionOverlay (g, content);
    paintSpectralBand (g);
    paintPlayhead (g, content);

    if (fileDragActive)
    {
        g.setColour (theme::cyan.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 6.0f);
        g.setColour (theme::cyan.withAlpha (0.7f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.5f), 6.0f, 1.5f);
    }
}

void WaveformView::paintToolbar (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setFont (theme::mono (8.0f, true));
    g.setColour (theme::faint.brighter (0.2f));
    g.drawText ("SOURCE MATERIAL", area.removeFromLeft (200),
                juce::Justification::centredLeft);

    const juce::StringArray modes { "WAVE", "SPEC", "SPLIT", "PAINT" };

    for (int i = 0; i < 4; ++i)
    {
        const auto button = getModeButton (i);
        const bool active = i == 3 ? paintMode : viewMode == i;

        g.setColour (active ? theme::violet.withAlpha (0.18f) : theme::panelDeep);
        g.fillRoundedRectangle (button.toFloat(), 2.5f);
        g.setColour (active ? theme::violet : theme::edge);
        g.drawRoundedRectangle (button.toFloat().reduced (0.5f), 2.5f, 1.0f);

        g.setFont (theme::mono (8.0f, true));
        g.setColour (active ? theme::text : theme::muted);
        g.drawText (modes[i], button, juce::Justification::centred);
    }

    const auto fit = getFitButton();
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (fit.toFloat(), 2.5f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (fit.toFloat().reduced (0.5f), 2.5f, 1.0f);
    g.setFont (theme::mono (8.0f, true));
    g.setColour (theme::cyan);
    g.drawText ("FIT", fit, juce::Justification::centred);

    for (auto button : { getZoomOutButton(), getZoomInButton() })
    {
        const bool zoomIn = button == getZoomInButton();

        g.setColour (theme::panelDeep);
        g.fillRoundedRectangle (button.toFloat(), 2.5f);
        g.setColour (theme::edge);
        g.drawRoundedRectangle (button.toFloat().reduced (0.5f), 2.5f, 1.0f);
        g.setColour (theme::muted);
        g.setFont (theme::mono (11.0f, true));
        g.drawText (zoomIn ? "+" : "-", button, juce::Justification::centred);
    }

    const auto selection = processor.getSelection();
    const auto rate = juce::jmax (1.0, processor.getWorkingSampleRate());

    g.setFont (theme::mono (8.0f));
    g.setColour (selection.length() > 0 ? theme::cyan : theme::faint);
    g.drawText (selection.length() > 0
                    ? "SEL  " + formatTimecode ((double) selection.length() / rate)
                    : juce::String ("NO SELECTION"),
                juce::Rectangle<int> (240, area.getY(), 170, area.getHeight()),
                juce::Justification::centredLeft);
}

void WaveformView::paintRuler (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (theme::panelDeep.withAlpha (0.9f));
    g.fillRect (area);
    g.setColour (theme::edge);
    g.drawHorizontalLine (area.getBottom() - 1, (float) area.getX(), (float) area.getRight());

    const auto lane = getLaneArea();
    const auto rate = juce::jmax (1.0, processor.getWorkingSampleRate());
    const auto pixelsPerSecond = (double) lane.getWidth() / juce::jmax (1.0e-6, getVisibleSamples() / rate);
    const auto step = chooseTickStep (getVisibleSamples() / rate, pixelsPerSecond);

    const auto firstTick = std::floor ((viewStart / rate) / step) * step;
    const auto lastTick = (viewStart + getVisibleSamples()) / rate;

    g.setFont (theme::mono (8.0f));

    for (double t = firstTick; t <= lastTick + step; t += step)
    {
        const auto sample = t * rate;
        const auto x = sampleToX (sample);

        if (x < (float) lane.getX() - 1.0f || x > (float) lane.getRight())
            continue;

        g.setColour (theme::edge.brighter (0.2f));
        g.drawVerticalLine ((int) x, (float) area.getY() + 10.0f, (float) area.getBottom());
        g.setColour (theme::faint.brighter (0.25f));
        g.drawText (timeTickLabel (t, step), (int) x + 4, area.getY() + 2, 70, 10,
                    juce::Justification::topLeft);
    }

    // Playhead marker in the ruler.
    const auto playheadX = sampleToX ((double) processor.getAudioEngine().getPositionSamples());

    if (playheadX >= (float) lane.getX() && playheadX <= (float) lane.getRight())
    {
        juce::Path marker;
        marker.addTriangle (playheadX - 4.0f, (float) area.getY(),
                            playheadX + 4.0f, (float) area.getY(),
                            playheadX, (float) area.getY() + 6.0f);
        g.setColour (theme::cyan);
        g.fillPath (marker);
    }
}

void WaveformView::paintRegions (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (theme::backgroundLow.withAlpha (0.6f));
    g.fillRect (area);

    const auto& regions = processor.getRegions().getRegions();

    for (const auto& region : regions)
    {
        const auto x1 = sampleToX ((double) region.start);
        const auto x2 = sampleToX ((double) region.end);

        if (x2 < (float) area.getX() || x1 > (float) area.getRight())
            continue;

        juce::Rectangle<float> bar (x1, (float) area.getY() + 2.0f,
                                    juce::jmax (2.0f, x2 - x1), (float) area.getHeight() - 5.0f);

        const auto colour = juce::Colour (region.colour);
        g.setColour (colour.withAlpha (0.22f));
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (colour.withAlpha (0.8f));
        g.drawRoundedRectangle (bar.reduced (0.5f), 2.0f, 1.0f);

        if (bar.getWidth() > 46.0f)
        {
            g.setFont (theme::mono (7.0f, true));
            g.setColour (colour.brighter (0.2f));
            g.drawText (region.name, bar.toNearestInt().reduced (5, 0).withTrimmedRight (2),
                        juce::Justification::centredLeft);
        }
    }

    g.setColour (theme::edge.withAlpha (0.7f));
    g.drawHorizontalLine (area.getBottom() - 1, (float) area.getX(), (float) area.getRight());
}

void WaveformView::paintLanes (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto channels = juce::jlimit (1, 2, processor.getSource() != nullptr
                                              ? processor.getSource()->getNumChannels()
                                              : 2);

    if (channels == 1)
    {
        paintLane (g, area, 0);
        return;
    }

    const int half = area.getHeight() / 2;
    paintLane (g, area.withHeight (half - 1), 0);
    paintLane (g, area.withTrimmedTop (half + 1), 1);
}

void WaveformView::paintLane (juce::Graphics& g, juce::Rectangle<int> lane, int channel)
{
    if (lane.getHeight() <= 2)
        return;

    const auto laneF = lane.toFloat();

    g.setColour (theme::backgroundLow.withAlpha (0.85f));
    g.fillRect (laneF);

    const bool showSpectrum = viewMode != 0;
    const bool showWave = viewMode != 1;

    auto spectrumArea = laneF;
    auto waveArea = laneF;

    if (viewMode == 2)
    {
        spectrumArea = laneF.withHeight (laneF.getHeight() * 0.52f);
        waveArea = laneF.withTrimmedTop (laneF.getHeight() * 0.54f);
    }

    // Horizontal guides sit behind the waveform only, so they never cut across
    // the spectral view.
    g.setColour (theme::edge.withAlpha (0.55f));

    for (float fraction : { 0.25f, 0.75f })
        g.drawHorizontalLine ((int) (waveArea.getY() + waveArea.getHeight() * fraction),
                              laneF.getX(), laneF.getRight());

    g.setColour (theme::edgeBright.withAlpha (0.6f));
    g.drawHorizontalLine ((int) waveArea.getCentreY(), laneF.getX(), laneF.getRight());

    if (showSpectrum && spectralLayer.isValid())
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (spectrumArea.toNearestInt());
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);

        g.setOpacity (viewMode == 1 ? 0.98f : 0.9f);
        g.drawImage (spectralLayer, spectrumArea, juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);

        // Frequency ruler on the right edge of the spectral area.
        const auto& image = processor.getSpectralImage();

        if (image.columns > 0 && spectrumArea.getWidth() > 180.0f)
        {
            g.setFont (theme::mono (6.5f));
            g.setColour (theme::text.withAlpha (0.4f));

            const double range = std::log (image.highFrequency / image.lowFrequency);
            const double marks[] { 16000.0, 4000.0, 1000.0, 250.0, 62.0 };

            for (auto frequency : marks)
            {
                if (frequency >= image.highFrequency || frequency <= image.lowFrequency)
                    continue;

                const auto normalised = std::log (frequency / image.lowFrequency) / range;
                const auto markY = spectrumArea.getBottom() - (float) normalised * spectrumArea.getHeight();

                g.drawText (frequency >= 1000.0 ? juce::String (frequency / 1000.0, 0) + "k"
                                                : juce::String (frequency, 0),
                            (int) spectrumArea.getRight() - 24, (int) markY - 5, 22, 9,
                            juce::Justification::centredRight);
            }
        }
    }

    if (! showWave)
        return;

    const auto buffer = processor.getWorkingBuffer();

    if (buffer == nullptr || buffer->isEmpty())
        return;

    const auto& peaks = processor.getPeakCache();
    const auto laneCentre = waveArea.getCentreY();
    const auto amplitudeScale = waveArea.getHeight() * 0.47f;

    const int startX = juce::jmax ((int) waveArea.getX(), getLocalBounds().getX());
    const int endX = juce::jmin ((int) waveArea.getRight(), getLocalBounds().getRight());

    std::vector<juce::Point<float>> topPoints;
    std::vector<juce::Point<float>> bottomPoints;
    topPoints.reserve ((size_t) juce::jmax (0, endX - startX));

    for (int x = startX; x < endX; ++x)
    {
        const auto sampleStart = xToSample ((float) x);
        const auto sampleEnd = sampleStart + samplesPerPixel;

        float minimum = 0.0f, maximum = 0.0f;

        if (samplesPerPixel >= 2.0 && ! peaks.isEmpty())
        {
            peaks.getMinMax (channel, (int64_t) std::floor (sampleStart),
                             (int64_t) std::ceil (sampleEnd), minimum, maximum);
        }
        else
        {
            const auto& audio = buffer->audio;
            const int sourceChannel = juce::jmin (channel, audio.getNumChannels() - 1);
            const auto from = juce::jlimit ((int64_t) 0, buffer->getNumSamples() - 1,
                                            (int64_t) std::floor (sampleStart));
            const auto to = juce::jlimit (from, buffer->getNumSamples() - 1,
                                          (int64_t) std::ceil (sampleEnd));

            for (auto sample = from; sample <= to; ++sample)
            {
                const auto value = audio.getSample (sourceChannel, (int) sample);
                minimum = juce::jmin (minimum, value);
                maximum = juce::jmax (maximum, value);
            }
        }

        topPoints.emplace_back ((float) x, laneCentre - maximum * amplitudeScale);
        bottomPoints.emplace_back ((float) x, laneCentre - minimum * amplitudeScale);
    }

    if (topPoints.empty())
        return;

    juce::Path topPath;
    topPath.startNewSubPath (topPoints.front());

    for (size_t i = 1; i < topPoints.size(); ++i)
        topPath.lineTo (topPoints[i]);

    juce::Path shape (topPath);

    for (auto it = bottomPoints.rbegin(); it != bottomPoints.rend(); ++it)
        shape.lineTo (*it);

    shape.closeSubPath();

    juce::ColourGradient fill (theme::cyan.withAlpha (0.26f), laneF.getX(), waveArea.getY(),
                               theme::violet.withAlpha (0.52f), laneF.getX(), waveArea.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (shape);

    juce::ColourGradient strokeGradient (theme::cyan.withAlpha (0.95f), laneF.getX(), waveArea.getY(),
                                         theme::violetBright.withAlpha (0.9f), laneF.getX(), waveArea.getBottom(), false);
    g.setGradientFill (strokeGradient);
    g.strokePath (topPath, juce::PathStrokeType (0.9f));

    // Channel tag.
    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::faint.brighter (0.35f));
    g.drawText (channel == 0 ? "L" : "R", lane.removeFromLeft (gutter).reduced (0, 4),
                juce::Justification::centredTop);

    g.setColour (theme::edge.withAlpha (0.7f));
    g.drawHorizontalLine (lane.getBottom() - 1, laneF.getX(), laneF.getRight());
}

void WaveformView::paintSelectionOverlay (juce::Graphics& g, juce::Rectangle<int> contentArea)
{
    const auto selection = processor.getSelection();

    if (selection.length() <= 0)
        return;

    const auto x1 = sampleToX ((double) selection.start);
    const auto x2 = sampleToX ((double) selection.end);

    juce::Rectangle<float> area (x1, (float) contentArea.getY(),
                                 juce::jmax (1.0f, x2 - x1), (float) contentArea.getHeight());

    g.setColour (theme::violet.withAlpha (0.12f));
    g.fillRect (area);

    g.setColour (theme::cyan.withAlpha (0.9f));
    g.drawVerticalLine ((int) x1, area.getY(), area.getBottom());
    g.drawVerticalLine ((int) x2, area.getY(), area.getBottom());

    // Grip caps.
    g.setColour (theme::cyan);
    g.fillRect (juce::Rectangle<float> (x1 - 1.5f, area.getY(), 3.0f, 7.0f));
    g.fillRect (juce::Rectangle<float> (x2 - 1.5f, area.getY(), 3.0f, 7.0f));
    g.fillRect (juce::Rectangle<float> (x1 - 1.5f, area.getBottom() - 7.0f, 3.0f, 7.0f));
    g.fillRect (juce::Rectangle<float> (x2 - 1.5f, area.getBottom() - 7.0f, 3.0f, 7.0f));

    // Time chip above the selection.
    const auto rate = juce::jmax (1.0, processor.getWorkingSampleRate());
    const auto text = formatTimecode ((double) selection.length() / rate);
    const auto chipWidth = (float) juce::jmax (52, (int) text.length() * 6 + 14);

    juce::Rectangle<float> chip (x1, (float) getRulerArea().getY() + 2.0f, chipWidth, 13.0f);

    if (chip.getRight() > (float) contentArea.getRight())
        chip.setX ((float) contentArea.getRight() - chipWidth);

    g.setColour (theme::violet.withAlpha (0.9f));
    g.fillRoundedRectangle (chip, 2.0f);
    g.setColour (theme::background);
    g.setFont (theme::mono (8.0f, true));
    g.drawText (text, chip.toNearestInt(), juce::Justification::centred);
}

void WaveformView::paintPlayhead (juce::Graphics& g, juce::Rectangle<int> contentArea)
{
    const auto rate = juce::jmax (1.0, processor.getWorkingSampleRate());

    const auto playheadX = sampleToX ((double) processor.getAudioEngine().getPositionSamples());

    if (playheadX >= (float) getLaneArea().getX() - 1.0f
        && playheadX <= (float) getLaneArea().getRight() + 1.0f)
    {
        g.setColour (theme::cyan.withAlpha (0.22f));
        g.drawVerticalLine ((int) playheadX - 1, (float) contentArea.getY(),
                            (float) contentArea.getBottom());
        g.setColour (theme::cyan);
        g.drawVerticalLine ((int) playheadX, (float) contentArea.getY(),
                            (float) contentArea.getBottom());
    }

    if (! hasHover)
        return;

    g.setColour (theme::text.withAlpha (0.18f));
    g.drawVerticalLine ((int) hoverX, (float) contentArea.getY(),
                        (float) contentArea.getBottom());

    const auto hoverSample = xToSample (hoverX);

    if (hoverSample < 0.0 || hoverSample > (double) processor.getWorkingLength())
        return;

    const auto label = formatTimecode (hoverSample / rate);
    const int width = 62;

    juce::Rectangle<int> tag ((int) juce::jlimit ((float) getLaneArea().getX(),
                                                  (float) getLaneArea().getRight() - (float) width,
                                                  hoverX - (float) width * 0.5f),
                              getLaneArea().getBottom() - 15, width, 13);

    g.setColour (theme::panel.withAlpha (0.95f));
    g.fillRoundedRectangle (tag.toFloat(), 2.0f);
    g.setColour (theme::muted);
    g.setFont (theme::mono (7.5f));
    g.drawText (label, tag, juce::Justification::centred);
}

void WaveformView::paintSpectralBand (juce::Graphics& g)
{
    const auto selection = processor.getSpectralSelection();

    if (! selection.isValid() || viewMode == 0)
        return;

    auto formatFrequency = [] (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz"
                             : juce::String (hz, 0) + " Hz";
    };

    const auto lanes = getLaneArea();
    const auto channels = juce::jlimit (1, 2, processor.getSource() != nullptr
                                              ? processor.getSource()->getNumChannels()
                                              : 2);

    const auto x1 = sampleToX ((double) selection.start);
    const auto x2 = sampleToX ((double) selection.end);

    auto drawBandIn = [&] (juce::Rectangle<int> lane, bool drawLabel)
    {
        auto area = viewMode == 1 ? lane
                                  : lane.withHeight ((int) ((float) lane.getHeight() * 0.52f));

        if (area.getHeight() <= 2)
            return;

        if (x2 < (float) area.getX() || x1 > (float) area.getRight())
            return;

        const auto yHigh = hzToY (selection.highHz, area);
        const auto yLow = hzToY (selection.lowHz, area);

        juce::Rectangle<float> rect (x1, yHigh,
                                     juce::jmax (2.0f, x2 - x1),
                                     juce::jmax (2.0f, yLow - yHigh));

        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (area);

            g.setColour (theme::violet.withAlpha (0.16f));
            g.fillRect (rect);

            g.setColour (theme::cyan.withAlpha (0.9f));
            g.drawRect (rect, 1.2f);

            // Corner ticks.
            const auto tick = 6.0f;
            g.setColour (theme::cyan);

            for (auto corner : { rect.getTopLeft(), rect.getTopRight(),
                                 rect.getBottomLeft(), rect.getBottomRight() })
            {
                const auto dx = corner.x <= rect.getCentreX() ? tick : -tick;
                const auto dy = corner.y <= rect.getCentreY() ? tick : -tick;
                g.drawLine (corner.x, corner.y, corner.x + dx, corner.y, 1.6f);
                g.drawLine (corner.x, corner.y, corner.x, corner.y + dy, 1.6f);
            }

            if (! drawLabel)
                return;

            const auto bandText = formatFrequency (selection.lowHz) + " - "
                                + formatFrequency (selection.highHz);
            const auto width = juce::jmax (86.0f, (float) bandText.length() * 5.2f + 12.0f);
            juce::Rectangle<float> chip (rect.getX() + 4.0f, rect.getY() + 4.0f, width, 14.0f);

            if (chip.getRight() > (float) area.getRight() - 4.0f)
                chip.setX ((float) area.getRight() - width - 4.0f);

            g.setColour (theme::violet.withAlpha (0.92f));
            g.fillRoundedRectangle (chip, 2.0f);
            g.setColour (theme::background);
            g.setFont (theme::mono (7.5f, true));
            g.drawText (bandText, chip.toNearestInt(), juce::Justification::centred);
        }
    };

    if (channels <= 1)
    {
        drawBandIn (lanes, true);
    }
    else
    {
        const auto half = lanes.getHeight() / 2;
        drawBandIn (lanes.withHeight (half - 1), true);
        drawBandIn (lanes.withTrimmedTop (half + 1), false);
    }
}

void WaveformView::paintEmptyState (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (theme::panelDeep.withAlpha (0.5f));
    g.fillRoundedRectangle (area.toFloat().reduced (1.0f), 4.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 4.0f, 1.0f);

    auto centre = area.withSizeKeepingCentre (juce::jmin (area.getWidth() - 40, 520), 120);

    g.setFont (theme::mono (10.0f, true));
    g.setColour (theme::violet);
    g.drawText ("SOURCE EMPTY", centre.removeFromTop (22), juce::Justification::centred);

    g.setFont (theme::sans (15.0f));
    g.setColour (theme::text.withAlpha (0.85f));
    g.drawText ("Import a recording or drop a WAV / AIFF / FLAC file here",
                centre.removeFromTop (30), juce::Justification::centred);

    g.setFont (theme::mono (8.5f));
    g.setColour (theme::faint.brighter (0.2f));
    g.drawText ("THE SPECTRAL SELECTION BRIDGE APPEARS ONCE AUDIO IS LOADED",
                centre.removeFromTop (20), juce::Justification::centred);

    // Decorative spectral bars.
    auto bars = area.withSizeKeepingCentre (juce::jmin (area.getWidth() - 80, 320), 26)
                    .translated (0, 90);

    for (int i = 0; i < 28; ++i)
    {
        const auto height = 0.15f + 0.85f * std::abs (std::sin ((float) i * 0.37f));
        juce::Rectangle<float> bar ((float) bars.getX() + (float) i * (float) bars.getWidth() / 28.0f,
                                    (float) bars.getCentreY() - height * 12.0f,
                                    (float) bars.getWidth() / 40.0f, height * 24.0f);
        g.setColour (theme::violet.withAlpha (0.12f + 0.5f * height));
        g.fillRect (bar);
    }
}

//==============================================================================
void WaveformView::resized()
{
    cachedViewWidth = getWidth();

    if (cachedLength != (int) processor.getWorkingLength())
        refresh();
    else
        clampView();
}

void WaveformView::mouseDown (const juce::MouseEvent& event)
{
    grabKeyboardFocus();

    for (int i = 0; i < 3; ++i)
    {
        if (getModeButton (i).contains (event.getPosition()))
        {
            setViewMode (i);
            return;
        }
    }

    if (getFitButton().contains (event.getPosition()))
    {
        zoomToFit();
        repaint();
        return;
    }

    if (getZoomInButton().contains (event.getPosition()))
    {
        zoomBy (1.6, (float) event.x);
        return;
    }

    if (getZoomOutButton().contains (event.getPosition()))
    {
        zoomBy (1.0 / 1.6, (float) event.x);
        return;
    }

    if (getPaintButton().contains (event.getPosition()))
    {
        setPaintMode (! paintMode);
        return;
    }

    if (processor.getWorkingLength() <= 0)
        return;

    if (paintMode)
    {
        const auto area = getSpectrumAreaAt (event.getPosition());

        if (! area.isEmpty())
        {
            dragMode = DragMode::spectral;
            spectralDragArea = area;
            spectralAnchorSample = juce::jlimit ((int64_t) 0, processor.getWorkingLength(),
                                                 (int64_t) std::llround (xToSample ((float) event.x)));
            spectralAnchorHz = yToHz ((float) juce::jlimit (area.getY(), area.getBottom(), event.y), area);
            processor.clearSpectralSelection();
            repaint();
            return;
        }
    }

    if (event.mods.isPopupMenu() || event.mods.isAltDown())
    {
        dragMode = DragMode::pan;
        lastMouseX = (float) event.x;
        return;
    }

    if (getRulerArea().contains (event.getPosition()))
    {
        dragMode = DragMode::playhead;
        const auto sample = juce::jlimit ((int64_t) 0, processor.getWorkingLength(),
                                          (int64_t) std::llround (xToSample ((float) event.x)));
        processor.getAudioEngine().setPositionSamples (sample);
        repaint();
        return;
    }

    dragMode = DragMode::select;
    const auto sample = juce::jlimit ((int64_t) 0, processor.getWorkingLength(),
                                      (int64_t) std::llround (xToSample ((float) event.x)));

    if (! event.mods.isShiftDown())
        dragAnchor = sample;

    const auto start = juce::jmin (dragAnchor, sample);
    const auto end = juce::jmax (dragAnchor, sample);

    processor.setSelection ({ start, end });
    repaint();

    if (onSelectionChanged != nullptr)
        onSelectionChanged();
}

void WaveformView::mouseDrag (const juce::MouseEvent& event)
{
    if (dragMode == DragMode::pan)
    {
        const auto delta = (float) event.x - lastMouseX;
        viewStart -= (double) delta * samplesPerPixel;
        lastMouseX = (float) event.x;
        clampView();
        repaint();
        return;
    }

    if (dragMode == DragMode::select)
    {
        updateSelectionFromMouse ((float) event.x, true);
        return;
    }

    if (dragMode == DragMode::spectral)
    {
        if (spectralDragArea.isEmpty())
            return;

        const auto sample = juce::jlimit ((int64_t) 0, processor.getWorkingLength(),
                                          (int64_t) std::llround (xToSample ((float) event.x)));
        const auto hz = yToHz ((float) juce::jlimit (spectralDragArea.getY(), spectralDragArea.getBottom(),
                                                     event.y), spectralDragArea);

        SpectralSelection selection;
        selection.start = juce::jmin (spectralAnchorSample, sample);
        selection.end = juce::jmax (spectralAnchorSample, sample);
        selection.lowHz = juce::jmin (spectralAnchorHz, hz);
        selection.highHz = juce::jmax (spectralAnchorHz, hz);
        selection.active = true;

        processor.setSpectralSelection (selection);
        repaint();
        return;
    }

    if (dragMode == DragMode::playhead)
    {
        const auto sample = juce::jlimit ((int64_t) 0, processor.getWorkingLength(),
                                          (int64_t) std::llround (xToSample ((float) event.x)));
        processor.getAudioEngine().setPositionSamples (sample);
        repaint();
    }
}

void WaveformView::updateSelectionFromMouse (float x, bool extend)
{
    const auto sample = juce::jlimit ((int64_t) 0, processor.getWorkingLength(),
                                      (int64_t) std::llround (xToSample (x)));

    if (! extend)
        dragAnchor = sample;

    processor.setSelection ({ juce::jmin (dragAnchor, sample), juce::jmax (dragAnchor, sample) });
    repaint();

    if (onSelectionChanged != nullptr)
        onSelectionChanged();
}

void WaveformView::mouseUp (const juce::MouseEvent&)
{
    if (dragMode == DragMode::spectral)
    {
        const auto selection = processor.getSpectralSelection();

        if (selection.length() < 8 || selection.highHz - selection.lowHz < 20.0f)
            processor.clearSpectralSelection();
    }

    dragMode = DragMode::none;
    repaint();
}

void WaveformView::mouseMove (const juce::MouseEvent& event)
{
    if (! getLaneArea().contains (event.getPosition()))
    {
        if (hasHover)
        {
            hasHover = false;
            repaint();
        }

        return;
    }

    hoverX = (float) event.x;
    hasHover = true;
    repaint();
}

void WaveformView::mouseExit (const juce::MouseEvent&)
{
    hasHover = false;
    repaint();
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent& event)
{
    if (getLaneArea().contains (event.getPosition()))
    {
        processor.selectAll();
        repaint();

        if (onSelectionChanged != nullptr)
            onSelectionChanged();
    }
}

void WaveformView::mouseWheelMove (const juce::MouseEvent& event,
                                   const juce::MouseWheelDetails& wheel)
{
    if (processor.getWorkingLength() <= 0)
        return;

    if (event.mods.isCtrlDown() || event.mods.isCommandDown() || event.mods.isAltDown())
    {
        const auto factor = std::pow (1.35, (double) wheel.deltaY * 3.0);
        zoomBy (factor, (float) event.x);
        return;
    }

    if (event.mods.isShiftDown())
    {
        const auto factor = std::pow (1.35, (double) wheel.deltaY * 3.0);
        zoomBy (factor, (float) event.x);
        return;
    }

    const auto direction = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;

    if (direction == 0.0f)
        return;

    viewStart -= (double) direction * getVisibleSamples() * 0.18;
    clampView();
    repaint();
}

//==============================================================================
bool WaveformView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& path : files)
    {
        const auto extension = juce::File (path).getFileExtension().toLowerCase().trimCharactersAtStart (".");

        if (SourceManager::getSupportedExtensions().contains (extension))
            return true;
    }

    return false;
}

void WaveformView::fileDragEnter (const juce::StringArray&, int, int)
{
    fileDragActive = true;
    repaint();
}

void WaveformView::fileDragExit (const juce::StringArray&)
{
    fileDragActive = false;
    repaint();
}

void WaveformView::filesDropped (const juce::StringArray& files, int, int)
{
    fileDragActive = false;

    if (files.isEmpty())
        return;

    const auto file = juce::File (files[0]);
    juce::String error;

    if (! processor.loadSourceFile (file, error))
        if (onStatus != nullptr)
            onStatus (error);

    refresh();
}

} // namespace acna
