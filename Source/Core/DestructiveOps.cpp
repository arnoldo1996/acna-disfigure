#include "DestructiveOps.h"

#include <cmath>
#include <limits>

namespace acna::ops
{

namespace
{
    int64_t clampLength (const juce::AudioBuffer<float>& buffer, int64_t start, int64_t end,
                         int64_t& clampedStart, int64_t& clampedEnd) noexcept
    {
        const auto total = (int64_t) buffer.getNumSamples();
        clampedStart = juce::jlimit ((int64_t) 0, total, start);
        clampedEnd = juce::jlimit (clampedStart, total, end);
        return clampedEnd - clampedStart;
    }

    juce::AudioBuffer<float> makeLike (const juce::AudioBuffer<float>& source, int64_t length)
    {
        juce::AudioBuffer<float> result (source.getNumChannels(), (int) juce::jmax ((int64_t) 0, length));
        result.clear();
        return result;
    }
}

//==============================================================================
void reverse (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample)
{
    int64_t start = 0, end = 0;

    if (clampLength (buffer, startSample, endSample, start, end) <= 0)
        return;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* data = buffer.getWritePointer (channel);
        std::reverse (data + start, data + end);
    }
}

void applyGain (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample,
                float gainDecibels)
{
    int64_t start = 0, end = 0;

    if (clampLength (buffer, startSample, endSample, start, end) <= 0)
        return;

    const auto gain = decibelsToGain (gainDecibels);

    buffer.applyGain ((int) start, (int) (end - start), gain);
}

void applyFade (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample,
                bool fadeIn, float curve)
{
    int64_t start = 0, end = 0;

    const auto length = clampLength (buffer, startSample, endSample, start, end);

    if (length <= 0)
        return;

    curve = juce::jlimit (0.1f, 8.0f, curve);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* data = buffer.getWritePointer (channel);

        for (int64_t i = 0; i < length; ++i)
        {
            const auto position = (float) i / (float) juce::jmax ((int64_t) 1, length - 1);
            const auto amount = fadeIn ? position : 1.0f - position;
            data[start + i] *= std::pow (amount, curve);
        }
    }
}

void normalize (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample,
                float targetPeakDecibels)
{
    int64_t start = 0, end = 0;

    if (clampLength (buffer, startSample, endSample, start, end) <= 0)
        return;

    float peak = 0.0f;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        peak = juce::jmax (peak, buffer.getMagnitude (channel, (int) start, (int) (end - start)));

    if (peak <= 0.000001f)
        return;

    const auto target = decibelsToGain (targetPeakDecibels);
    buffer.applyGain ((int) start, (int) (end - start), target / peak);
}

void silence (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample)
{
    int64_t start = 0, end = 0;

    if (clampLength (buffer, startSample, endSample, start, end) <= 0)
        return;

    buffer.clear ((int) start, (int) (end - start));
}

juce::AudioBuffer<float> extract (const juce::AudioBuffer<float>& buffer,
                                  int64_t startSample, int64_t endSample)
{
    int64_t start = 0, end = 0;

    if (clampLength (buffer, startSample, endSample, start, end) <= 0)
        return makeLike (buffer, 0);

    auto result = makeLike (buffer, end - start);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        result.copyFrom (channel, 0, buffer, channel, (int) start, (int) (end - start));

    return result;
}

juce::AudioBuffer<float> removeRange (const juce::AudioBuffer<float>& buffer,
                                      int64_t startSample, int64_t endSample)
{
    int64_t start = 0, end = 0;

    const auto removed = clampLength (buffer, startSample, endSample, start, end);

    if (removed <= 0)
    {
        auto result = makeLike (buffer, (int64_t) buffer.getNumSamples());

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            result.copyFrom (channel, 0, buffer, channel, 0, buffer.getNumSamples());

        return result;
    }

    const auto total = (int64_t) buffer.getNumSamples();
    auto result = makeLike (buffer, total - removed);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* destination = result.getWritePointer (channel);
        const auto* source = buffer.getReadPointer (channel);

        juce::FloatVectorOperations::copy (destination, source, (int) start);
        juce::FloatVectorOperations::copy (destination + start,
                                           source + end,
                                           (int) (total - end));
    }

    return result;
}

juce::AudioBuffer<float> insertBuffer (const juce::AudioBuffer<float>& buffer,
                                       int64_t atSample,
                                       const juce::AudioBuffer<float>& inserted)
{
    const auto total = (int64_t) buffer.getNumSamples();
    const auto position = juce::jlimit ((int64_t) 0, total, atSample);
    const auto insertedLength = (int64_t) inserted.getNumSamples();

    auto result = makeLike (buffer, total + insertedLength);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* destination = result.getWritePointer (channel);
        const auto* source = buffer.getReadPointer (channel);

        juce::FloatVectorOperations::copy (destination, source, (int) position);
        juce::FloatVectorOperations::copy (destination + position + insertedLength,
                                           source + position,
                                           (int) (total - position));
    }

    if (insertedLength > 0)
    {
        for (int channel = 0; channel < result.getNumChannels(); ++channel)
        {
            const int sourceChannel = juce::jmin (channel, inserted.getNumChannels() - 1);

            if (sourceChannel >= 0)
                result.copyFrom (channel, (int) position, inserted, sourceChannel,
                                 0, (int) insertedLength);
        }
    }

    return result;
}

juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& buffer,
                                   double fromSampleRate,
                                   double toSampleRate)
{
    if (buffer.getNumSamples() == 0 || fromSampleRate <= 0.0 || toSampleRate <= 0.0)
        return makeLike (buffer, 0);

    if (std::abs (fromSampleRate - toSampleRate) < 0.5)
    {
        auto result = makeLike (buffer, (int64_t) buffer.getNumSamples());

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            result.copyFrom (channel, 0, buffer, channel, 0, buffer.getNumSamples());

        return result;
    }

    const auto outputLength = (int64_t) std::llround ((double) buffer.getNumSamples()
                                                      * toSampleRate / fromSampleRate);

    auto result = makeLike (buffer, outputLength);
    const auto speedRatio = fromSampleRate / toSampleRate;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        juce::LagrangeInterpolator interpolator;
        interpolator.reset();
        interpolator.process (speedRatio,
                              buffer.getReadPointer (channel),
                              result.getWritePointer (channel),
                              (int) outputLength);
    }

    return result;
}

int64_t findZeroCrossing (const juce::AudioBuffer<float>& buffer,
                          int64_t nearSample,
                          int64_t searchWindow)
{
    const auto total = (int64_t) buffer.getNumSamples();

    if (total < 2 || buffer.getNumChannels() == 0)
        return juce::jlimit ((int64_t) 0, total, nearSample);

    const auto* data = buffer.getReadPointer (0);
    const auto from = juce::jlimit ((int64_t) 1, total - 1, nearSample - searchWindow);
    const auto to = juce::jlimit ((int64_t) 1, total - 1, nearSample + searchWindow);

    int64_t best = juce::jlimit ((int64_t) 0, total, nearSample);
    int64_t bestDistance = std::numeric_limits<int64_t>::max();

    for (auto i = from; i <= to; ++i)
    {
        const bool signChange = (data[i - 1] <= 0.0f && data[i] > 0.0f)
                             || (data[i - 1] >= 0.0f && data[i] < 0.0f);

        if (! signChange)
            continue;

        const auto distance = std::abs (i - nearSample);

        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = i;
        }
    }

    return best;
}

float getPeak (const juce::AudioBuffer<float>& buffer, int channel,
               int64_t startSample, int64_t numSamples)
{
    if (channel < 0 || channel >= buffer.getNumChannels() || numSamples <= 0)
        return 0.0f;

    const auto start = juce::jlimit ((int64_t) 0, (int64_t) buffer.getNumSamples(), startSample);
    const auto count = juce::jlimit ((int64_t) 0, (int64_t) buffer.getNumSamples() - start, numSamples);

    return count > 0 ? buffer.getMagnitude (channel, (int) start, (int) count) : 0.0f;
}

float getRms (const juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t numSamples)
{
    if (buffer.getNumChannels() <= 0 || numSamples <= 0)
        return 0.0f;

    const auto total = (int64_t) buffer.getNumSamples();
    const auto start = juce::jlimit ((int64_t) 0, total, startSample);
    const auto count = juce::jlimit ((int64_t) 0, total - start, numSamples);

    if (count <= 0)
        return 0.0f;

    double sum = 0.0;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer (channel) + start;

        for (int64_t i = 0; i < count; ++i)
            sum += (double) data[i] * (double) data[i];
    }

    return (float) std::sqrt (sum / (double) (count * buffer.getNumChannels()));
}

} // namespace acna::ops
