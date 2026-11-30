#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Plugin/PluginProcessor.h"

namespace acna
{

//==============================================================================
/** The source workspace: ruler, regions, stereo waveform and spectral ribbon.

    The view owns only presentation state (zoom, scroll, hover, view mode). All
    audio lives in the processor and is read through immutable snapshots, so
    repainting can never block or corrupt playback.
*/
class WaveformView final : public juce::Component,
                           public juce::FileDragAndDropTarget
{
public:
    explicit WaveformView (AcnaAudioProcessor&);
    ~WaveformView() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();
    void zoomToFit();
    void zoomBy (double factor, float anchorX = -1.0f);
    void setViewMode (int mode);
    int getViewMode() const noexcept { return viewMode; }
    bool isViewingSpectral() const noexcept { return viewMode != 0; }

    void setPaintMode (bool shouldPaint);
    bool isPaintMode() const noexcept { return paintMode; }

    void setFollowPlayhead (bool shouldFollow);
    bool isFollowingPlayhead() const noexcept { return followPlayhead; }

    std::function<void()> onSelectionChanged;
    std::function<void()> onViewChanged;
    std::function<void (const juce::String&)> onStatus;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    enum class DragMode { none, select, pan, playhead, spectral };

    void rebuildSpectralLayer();
    void updateSelectionFromMouse (float x, bool extend);
    void paintToolbar (juce::Graphics&, juce::Rectangle<int>);
    void paintRuler (juce::Graphics&, juce::Rectangle<int>);
    void paintRegions (juce::Graphics&, juce::Rectangle<int>);
    void paintLanes (juce::Graphics&, juce::Rectangle<int>);
    void paintLane (juce::Graphics&, juce::Rectangle<int> lane, int channel);
    void paintSelectionOverlay (juce::Graphics&, juce::Rectangle<int> contentArea);
    void paintPlayhead (juce::Graphics&, juce::Rectangle<int> contentArea);
    void paintSpectralBand (juce::Graphics&);
    void paintEmptyState (juce::Graphics&, juce::Rectangle<int>);

    juce::Rectangle<int> getToolbarArea() const;
    juce::Rectangle<int> getRulerArea() const;
    juce::Rectangle<int> getRegionArea() const;
    juce::Rectangle<int> getLaneArea() const;
    juce::Rectangle<int> getModeButton (int index) const;
    juce::Rectangle<int> getPaintButton() const;
    juce::Rectangle<int> getFitButton() const;
    juce::Rectangle<int> getZoomInButton() const;
    juce::Rectangle<int> getZoomOutButton() const;

    juce::Rectangle<int> getSpectrumAreaAt (juce::Point<int> position) const;
    float hzToY (float frequency, juce::Rectangle<int> area) const;
    float yToHz (float y, juce::Rectangle<int> area) const;

    float sampleToX (double sample) const;
    double xToSample (float x) const;
    double getVisibleSamples() const;
    void clampView();

    AcnaAudioProcessor& processor;

    double viewStart = 0.0;
    double samplesPerPixel = 256.0;
    int viewMode = 0; // 0 wave, 1 spectral, 2 split
    bool followPlayhead = true;
    bool fileDragActive = false;

    DragMode dragMode = DragMode::none;
    int64_t dragAnchor = 0;
    float lastMouseX = 0.0f;
    float hoverX = -1.0f;
    bool hasHover = false;

    bool paintMode = false;
    int64_t spectralAnchorSample = 0;
    float spectralAnchorHz = 0.0f;
    juce::Rectangle<int> spectralDragArea;

    juce::Image spectralLayer;
    juce::String cachedSourceName;
    int cachedLength = 0;
    int cachedViewWidth = 0;
    const void* cachedBufferIdentity = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformView)
};

} // namespace acna
