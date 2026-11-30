#include "PeakCache.h"

namespace acna
{

void PeakCache::clear() noexcept
{
    channels.clear();
    numSamples = 0;
    sampleRate = 48000.0;
}

void PeakCache::build (const SampleBuffer& buffer)
{
    clear();

    numSamples = buffer.getNumSamples();
    sampleRate = buffer.sampleRate;

    if (numSamples <= 0)
        return;

    const int numChannels = juce::jmax (1, buffer.getNumChannels());
    const auto blocks = (numSamples + baseBlockSize - 1) / baseBlockSize;

    channels.resize ((size_t) numChannels);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto& peaks = channels[(size_t) channel];
        peaks.minimum.assign ((size_t) blocks, 0.0f);
        peaks.maximum.assign ((size_t) blocks, 0.0f);

        const auto* data = buffer.audio.getReadPointer (juce::jmin (channel, buffer.audio.getNumChannels() - 1));

        for (int64_t block = 0; block < blocks; ++block)
        {
            const auto start = block * baseBlockSize;
            const auto end = juce::jmin (start + baseBlockSize, numSamples);

            float minimum = 0.0f;
            float maximum = 0.0f;

            for (auto sample = start; sample < end; ++sample)
            {
                const auto value = data[sample];
                minimum = juce::jmin (minimum, value);
                maximum = juce::jmax (maximum, value);
            }

            peaks.minimum[(size_t) block] = minimum;
            peaks.maximum[(size_t) block] = maximum;
        }
    }
}

void PeakCache::getMinMax (int channel, int64_t startSample, int64_t endSample,
                           float& minValue, float& maxValue) const noexcept
{
    minValue = 0.0f;
    maxValue = 0.0f;

    if (isEmpty() || channels.empty())
        return;

    const auto& peaks = channels[(size_t) juce::jlimit (0, (int) channels.size() - 1, channel)];

    const auto start = juce::jlimit ((int64_t) 0, numSamples, startSample);
    const auto end = juce::jlimit (start, numSamples, endSample);

    if (end <= start)
        return;

    const auto firstBlock = start / baseBlockSize;
    const auto lastBlock = (end - 1) / baseBlockSize;

    float minimum = 0.0f;
    float maximum = 0.0f;

    for (auto block = firstBlock; block <= lastBlock; ++block)
    {
        minimum = juce::jmin (minimum, peaks.minimum[(size_t) block]);
        maximum = juce::jmax (maximum, peaks.maximum[(size_t) block]);
    }

    minValue = minimum;
    maxValue = maximum;
}

size_t PeakCache::getMemoryUsage() const noexcept
{
    size_t bytes = 0;

    for (const auto& channel : channels)
        bytes += (channel.minimum.size() + channel.maximum.size()) * sizeof (float);

    return bytes;
}

} // namespace acna
