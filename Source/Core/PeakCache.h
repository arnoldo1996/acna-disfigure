#pragma once

#include "AcnaTypes.h"

#include <vector>

namespace acna
{

//==============================================================================
/** Multiresolution min/max peak data for waveform drawing.

    A full-resolution stereo file can hold tens of millions of samples; scanning
    all of them on every repaint is not viable. Peaks are reduced once per
    buffer into 256-sample blocks, and the view aggregates those blocks per
    pixel. When the view is zoomed in past the block size the view reads raw
    samples instead.
*/
class PeakCache
{
public:
    static constexpr int baseBlockSize = 256;

    void build (const SampleBuffer& buffer);
    void clear() noexcept;

    bool isEmpty() const noexcept { return numSamples <= 0 || channels.empty(); }
    int64_t getNumSamples() const noexcept { return numSamples; }
    int getNumChannels() const noexcept { return (int) channels.size(); }
    double getSampleRate() const noexcept { return sampleRate; }

    /** Peak range for [startSample, endSample). Clamped internally. */
    void getMinMax (int channel, int64_t startSample, int64_t endSample,
                    float& minValue, float& maxValue) const noexcept;

    size_t getMemoryUsage() const noexcept;

private:
    struct ChannelPeaks
    {
        std::vector<float> minimum;
        std::vector<float> maximum;
    };

    std::vector<ChannelPeaks> channels;
    int64_t numSamples = 0;
    double sampleRate = 48000.0;
};

} // namespace acna
