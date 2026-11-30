#pragma once

#include "AcnaTypes.h"

#include <vector>

namespace acna
{

//==============================================================================
/** A named, sample-accurate range of the working buffer.

    Regions are first-class so one selection can be sent to Stretch, Granular
    and Spectral without copying or re-deriving the audio.
*/
struct Region
{
    int id = 0;
    juce::String name;
    int64_t start = 0;
    int64_t end = 0;
    juce::uint32 colour = 0xff8b5cf6;

    int64_t length() const noexcept { return end > start ? end - start : 0; }
    TimeSelection toSelection() const noexcept { return { start, end }; }
    bool contains (int64_t sample) const noexcept { return sample >= start && sample < end; }
};

//==============================================================================
class RegionManager
{
public:
    RegionManager() = default;

    void setTotalLength (int64_t samples);
    int64_t getTotalLength() const noexcept { return totalLength; }

    void setSelection (TimeSelection newSelection);
    const TimeSelection& getSelection() const noexcept { return selection; }
    void selectAll();

    int addRegionFromSelection (juce::String name = {});
    void addExistingRegion (const Region& region);
    bool removeRegion (int id);
    bool renameRegion (int id, const juce::String& newName);
    void clearRegions();

    const std::vector<Region>& getRegions() const noexcept { return regions; }
    const Region* findRegionAt (int64_t sample) const;

private:
    int64_t totalLength = 0;
    TimeSelection selection;
    std::vector<Region> regions;
    int nextRegionId = 1;
};

} // namespace acna
