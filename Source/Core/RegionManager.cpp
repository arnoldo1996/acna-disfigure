#include "RegionManager.h"

namespace acna
{

namespace
{
    const std::array<juce::uint32, 5> regionColours
    {
        0xff8b5cf6, 0xff22d3ee, 0xfff472b6, 0xffa3e635, 0xfffbbf24
    };
}

void RegionManager::setTotalLength (int64_t samples)
{
    totalLength = juce::jmax ((int64_t) 0, samples);

    selection = selection.clampedTo (totalLength);

    for (auto& region : regions)
    {
        region.start = juce::jlimit ((int64_t) 0, totalLength, region.start);
        region.end = juce::jlimit (region.start, totalLength, region.end);
    }

    regions.erase (std::remove_if (regions.begin(), regions.end(),
                                   [] (const Region& r) { return r.length() <= 0; }),
                   regions.end());
}

void RegionManager::setSelection (TimeSelection newSelection)
{
    selection = newSelection.clampedTo (totalLength);
}

void RegionManager::selectAll()
{
    selection = { 0, totalLength };
}

int RegionManager::addRegionFromSelection (juce::String name)
{
    if (selection.length() <= 0)
        return 0;

    Region region;
    region.id = nextRegionId++;
    region.start = selection.start;
    region.end = selection.end;
    region.colour = regionColours[(size_t) (region.id - 1) % regionColours.size()];

    if (name.isEmpty())
        name = "R" + juce::String (region.id).paddedLeft ('0', 2);

    region.name = std::move (name);

    regions.push_back (region);
    return region.id;
}

void RegionManager::addExistingRegion (const Region& region)
{
    if (region.length() <= 0)
        return;

    Region copy = region;

    if (copy.id <= 0)
        copy.id = nextRegionId;

    nextRegionId = juce::jmax (nextRegionId, copy.id + 1);
    regions.push_back (copy);
}

bool RegionManager::removeRegion (int id)
{
    const auto before = regions.size();

    regions.erase (std::remove_if (regions.begin(), regions.end(),
                                   [id] (const Region& r) { return r.id == id; }),
                   regions.end());

    return regions.size() != before;
}

bool RegionManager::renameRegion (int id, const juce::String& newName)
{
    for (auto& region : regions)
    {
        if (region.id == id)
        {
            region.name = newName;
            return true;
        }
    }

    return false;
}

void RegionManager::clearRegions()
{
    regions.clear();
    nextRegionId = 1;
}

const Region* RegionManager::findRegionAt (int64_t sample) const
{
    for (const auto& region : regions)
        if (region.contains (sample))
            return &region;

    return nullptr;
}

} // namespace acna
