#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <iostream>
#include <vector>

namespace acna::test
{

//==============================================================================
/** Tiny assertion harness.

    The project deliberately avoids a third-party test framework: the DSP and
    editing layers are plain C++ and the checks below are enough to keep them
    honest without adding a dependency to the build.
*/
class Runner
{
public:
    void section (const juce::String& name)
    {
        std::cout << "\n== " << name.toStdString() << " ==\n";
    }

    void check (bool condition, const juce::String& description)
    {
        ++checks;

        if (condition)
        {
            std::cout << "PASS  " << description.toStdString() << '\n';
        }
        else
        {
            ++failures;
            std::cout << "FAIL  " << description.toStdString() << '\n';
        }
    }

    void checkClose (double actual, double expected, double tolerance, const juce::String& description)
    {
        const bool ok = std::abs (actual - expected) <= tolerance;

        check (ok, description
                   + (ok ? juce::String()
                         : "  [actual " + juce::String (actual, 6)
                               + ", expected " + juce::String (expected, 6)
                               + ", tolerance " + juce::String (tolerance, 6) + "]"));
    }

    void checkGreater (double actual, double threshold, const juce::String& description)
    {
        const bool ok = actual > threshold;

        check (ok, description
                   + (ok ? juce::String()
                         : "  [actual " + juce::String (actual, 6)
                               + ", threshold " + juce::String (threshold, 6) + "]"));
    }

    int finish (const juce::String& suiteName) const
    {
        std::cout << "\n" << suiteName.toStdString() << ": "
                  << (checks - failures) << "/" << checks << " checks passed.\n";

        if (failures == 0)
        {
            std::cout << suiteName.toStdString() << " passed.\n";
            return 0;
        }

        std::cout << suiteName.toStdString() << " FAILED.\n";
        return 1;
    }

    int getFailures() const noexcept { return failures; }

private:
    int checks = 0;
    int failures = 0;
};

//==============================================================================
inline juce::AudioBuffer<float> makeRamp (int numSamples, int numChannels = 1, float scale = 1.0f)
{
    juce::AudioBuffer<float> buffer (numChannels, numSamples);

    for (int channel = 0; channel < numChannels; ++channel)
        for (int i = 0; i < numSamples; ++i)
            buffer.setSample (channel, i, scale * (float) i / (float) juce::jmax (1, numSamples - 1));

    return buffer;
}

inline juce::AudioBuffer<float> makeSine (int numSamples, double sampleRate, double frequency,
                                          int numChannels = 2, float amplitude = 0.5f){
    juce::AudioBuffer<float> buffer (numChannels, numSamples);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* data = buffer.getWritePointer (channel);

        for (int i = 0; i < numSamples; ++i)
            data[i] = amplitude * (float) std::sin (juce::MathConstants<double>::twoPi
                                                    * frequency * (double) i / sampleRate);
    }

    return buffer;
}

inline void fillWithTone (juce::AudioBuffer<float>& buffer, int blockIndex,
                          double frequency = 220.0, float amplitude = 0.3f,
                          double sampleRate = 48000.0)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto t = (double) (blockIndex * buffer.getNumSamples() + i) / sampleRate;
            buffer.setSample (channel, i,
                              amplitude * (float) std::sin (juce::MathConstants<double>::twoPi
                                                            * frequency * t));
        }
}

inline juce::String hashBuffer (const juce::AudioBuffer<float>& buffer)
{
    // FNV-1a over the raw float bytes: dependency-free and stable for tests.
    juce::uint64 hash = 1469598103934665603ull;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* bytes = reinterpret_cast<const juce::uint8*> (buffer.getReadPointer (channel));

        for (size_t i = 0; i < (size_t) buffer.getNumSamples() * sizeof (float); ++i)
        {
            hash ^= (juce::uint64) bytes[i];
            hash *= 1099511628211ull;
        }
    }

    return juce::String::toHexString ((juce::int64) hash);
}

inline float rms (const juce::AudioBuffer<float>& buffer, int64_t start = 0, int64_t count = -1)
{
    if (count < 0)
        count = buffer.getNumSamples();

    const auto startIndex = juce::jlimit ((int64_t) 0, (int64_t) buffer.getNumSamples(), start);
    const auto numSamples = juce::jlimit ((int64_t) 0, (int64_t) buffer.getNumSamples() - startIndex, count);

    if (numSamples <= 0 || buffer.getNumChannels() <= 0)
        return 0.0f;

    double sum = 0.0;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer (channel) + startIndex;

        for (int64_t i = 0; i < numSamples; ++i)
            sum += (double) data[i] * (double) data[i];
    }

    return (float) std::sqrt (sum / (double) (numSamples * buffer.getNumChannels()));
}

inline float correlation (const juce::AudioBuffer<float>& a, int channelA,
                          const juce::AudioBuffer<float>& b, int channelB,
                          int64_t start, int64_t count)
{
    const auto samples = juce::jmin (juce::jmin ((int64_t) a.getNumSamples(), (int64_t) b.getNumSamples()),
                                     start + count) - start;

    if (samples <= 0)
        return 0.0f;

    const auto* x = a.getReadPointer (channelA) + start;
    const auto* y = b.getReadPointer (channelB) + start;

    double sumXY = 0.0, sumXX = 0.0, sumYY = 0.0;

    for (int64_t i = 0; i < samples; ++i)
    {
        sumXY += (double) x[i] * (double) y[i];
        sumXX += (double) x[i] * (double) x[i];
        sumYY += (double) y[i] * (double) y[i];
    }

    if (sumXX <= 0.0 || sumYY <= 0.0)
        return 0.0f;

    return (float) (sumXY / std::sqrt (sumXX * sumYY));
}

/** Zero-crossing frequency estimate, adequate for checking a clean dominant tone. */
inline double estimateFrequency (const juce::AudioBuffer<float>& buffer, int channel, double sampleRate)
{
    const auto* data = buffer.getReadPointer (channel);
    const auto numSamples = buffer.getNumSamples();

    int64_t firstCrossing = -1;
    int64_t lastCrossing = -1;
    int crossings = 0;

    for (int i = 1; i < numSamples; ++i)
    {
        if (data[i - 1] <= 0.0f && data[i] > 0.0f)
        {
            if (firstCrossing < 0)
                firstCrossing = i;

            lastCrossing = i;
            ++crossings;
        }
    }

    if (crossings < 2 || lastCrossing <= firstCrossing)
        return 0.0;

    return (double) (crossings - 1) * sampleRate / (double) (lastCrossing - firstCrossing);
}

/** Spectral peak with parabolic interpolation: robust for phase-randomised material. */
inline double estimateDominantFrequency (const juce::AudioBuffer<float>& buffer, int channel, double sampleRate)
{
    const auto numSamples = buffer.getNumSamples();

    if (numSamples < 1024 || channel < 0 || channel >= buffer.getNumChannels())
        return 0.0;

    int order = 10;

    while ((1 << (order + 1)) <= numSamples && order < 15)
        ++order;

    const int fftSize = 1 << order;
    const auto start = (numSamples - fftSize) / 2;

    juce::dsp::FFT fft (order);
    std::vector<float> data ((size_t) fftSize * 2, 0.0f);

    const auto* source = buffer.getReadPointer (channel) + start;

    for (int i = 0; i < fftSize; ++i)
    {
        const auto window = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                    * (float) i / (float) fftSize);
        data[(size_t) i] = source[i] * window;
    }

    fft.performRealOnlyForwardTransform (data.data(), true);

    const int minBin = juce::jmax (1, (int) (50.0 * fftSize / sampleRate));
    const int maxBin = juce::jmin (fftSize / 2 - 2, (int) (0.45 * (double) fftSize));

    int peakBin = minBin;
    float peakMagnitude = 0.0f;

    for (int bin = minBin; bin <= maxBin; ++bin)
    {
        const auto real = data[(size_t) bin * 2];
        const auto imaginary = data[(size_t) bin * 2 + 1];
        const auto magnitude = real * real + imaginary * imaginary;

        if (magnitude > peakMagnitude)
        {
            peakMagnitude = magnitude;
            peakBin = bin;
        }
    }

    auto magnitudeAt = [&data] (int bin)
    {
        const auto real = data[(size_t) bin * 2];
        const auto imaginary = data[(size_t) bin * 2 + 1];
        return std::sqrt (real * real + imaginary * imaginary);
    };

    // Parabolic interpolation on log magnitudes for sub-bin accuracy.
    const auto left = 20.0 * std::log10 (juce::jmax (1.0e-9, (double) magnitudeAt (peakBin - 1)));
    const auto centre = 20.0 * std::log10 (juce::jmax (1.0e-9, (double) magnitudeAt (peakBin)));
    const auto right = 20.0 * std::log10 (juce::jmax (1.0e-9, (double) magnitudeAt (peakBin + 1)));

    const auto denominator = left - 2.0 * centre + right;
    const auto offset = std::abs (denominator) > 1.0e-9 ? 0.5 * (left - right) / denominator : 0.0;

    return ((double) peakBin + juce::jlimit (-0.5, 0.5, offset)) * sampleRate / (double) fftSize;
}

inline bool allFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (buffer.getSample (channel, i)))
                return false;

    return true;
}

} // namespace acna::test
