#include "SpectralRegionEditor.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <vector>

namespace acna
{

namespace
{
    float smoothStep (float edge0, float edge1, float x) noexcept
    {
        if (edge1 <= edge0)
            return x >= edge1 ? 1.0f : 0.0f;

        const auto t = juce::jlimit (0.0f, 1.0f, (x - edge0) / (edge1 - edge0));
        return t * t * (3.0f - 2.0f * t);
    }

    float bandGain (float frequency, float lowHz, float highHz,
                    SpectralOperation operation, float attenuation) noexcept
    {
        const auto edge = juce::jmax (25.0f, lowHz * 0.06f);
        const auto inside = smoothStep (lowHz - edge, lowHz, frequency)
                          * (1.0f - smoothStep (highHz, highHz + edge, frequency));

        switch (operation)
        {
            case SpectralOperation::isolate:
                return inside;

            case SpectralOperation::remove:
                return 1.0f - inside;

            case SpectralOperation::attenuate:
            default:
                return 1.0f - inside * (1.0f - attenuation);
        }
    }
}

//==============================================================================
bool SpectralRegionEditor::apply (juce::AudioBuffer<float>& buffer,
                                  double sampleRate,
                                  const SpectralSelection& selection,
                                  SpectralOperation operation,
                                  float gainDecibels)
{
    if (! selection.isValid() || sampleRate <= 0.0 || buffer.getNumSamples() <= 0)
        return false;

    const auto length = (int64_t) buffer.getNumSamples();
    const int numChannels = juce::jlimit (1, 2, buffer.getNumChannels());

    const auto lowHz = juce::jlimit (20.0f, (float) sampleRate * 0.45f, selection.lowHz);
    const auto highHz = juce::jlimit (lowHz + 10.0f, (float) sampleRate * 0.48f, selection.highHz);

    const auto start = juce::jlimit ((int64_t) 0, length, selection.start);
    const auto end = juce::jlimit (start, length, selection.end);

    if (end - start < (int64_t) hopSize)
        return false;

    juce::dsp::FFT fft (fftOrder);
    juce::ScopedNoDenormals noDenormals;

    std::vector<float> window ((size_t) fftSize);

    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                    * (float) i / (float) fftSize);

    // Delta buffer: the difference between the masked and original frames.
    juce::AudioBuffer<float> delta (numChannels, (int) length);
    delta.clear();

    std::vector<float> windowSum ((size_t) length, 0.0f);

    std::vector<float> spectrum ((size_t) fftSize * 2, 0.0f);
    std::vector<float> masked ((size_t) fftSize * 2, 0.0f);

    const auto attenuation = decibelsToGain (juce::jlimit (-60.0f, 0.0f, gainDecibels));

    const auto firstFrame = juce::jmax ((int64_t) 0, (start - fftSize) / hopSize);
    const auto lastFrame = (end + fftSize) / hopSize;

    for (auto frame = firstFrame; frame <= lastFrame; ++frame)
    {
        const auto frameStart = frame * hopSize;

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto* source = buffer.getReadPointer (channel);

            for (int i = 0; i < fftSize; ++i)
            {
                const auto index = frameStart + i;
                const auto value = (index >= 0 && index < length) ? source[index] : 0.0f;
                spectrum[(size_t) i] = value * window[(size_t) i];
            }

            for (int i = fftSize; i < fftSize * 2; ++i)
                spectrum[(size_t) i] = 0.0f;

            fft.performRealOnlyForwardTransform (spectrum.data(), true);

            for (int bin = 0; bin < numBins; ++bin)
            {
                const auto frequency = (float) ((double) bin * sampleRate / (double) fftSize);
                const auto gain = bandGain (frequency, lowHz, highHz, operation, attenuation);
                const auto difference = gain - 1.0f;

                masked[(size_t) bin * 2] = spectrum[(size_t) bin * 2] * difference;
                masked[(size_t) bin * 2 + 1] = spectrum[(size_t) bin * 2 + 1] * difference;
            }

            // Keep DC and Nyquist real.
            masked[1] = 0.0f;
            masked[(size_t) (numBins - 1) * 2 + 1] = 0.0f;

            fft.performRealOnlyInverseTransform (masked.data());

            auto* deltaData = delta.getWritePointer (channel);

            for (int i = 0; i < fftSize; ++i)
            {
                const auto index = frameStart + i;

                if (index < 0 || index >= length)
                    continue;

                deltaData[index] += masked[(size_t) i] * window[(size_t) i];

                if (channel == 0)
                    windowSum[(size_t) index] += window[(size_t) i] * window[(size_t) i];
            }
        }
    }

    // Time-domain feather so the edit fades in and out instead of clicking.
    const auto fadeSamples = (int64_t) (0.015 * sampleRate);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* data = buffer.getWritePointer (channel);
        const auto* deltaData = delta.getReadPointer (channel);

        for (int64_t i = 0; i < length; ++i)
        {
            auto timeGain = 0.0f;

            if (i >= start && i < end)
                timeGain = 1.0f;
            else if (i >= start - fadeSamples && i < start)
                timeGain = smoothStep ((float) (start - fadeSamples), (float) start, (float) i);
            else if (i >= end && i < end + fadeSamples)
                timeGain = 1.0f - smoothStep ((float) end, (float) (end + fadeSamples), (float) i);

            if (timeGain <= 0.0f)
                continue;

            const auto sum = windowSum[(size_t) i];

            if (sum > 1.0e-6f)
                data[i] += (deltaData[i] / sum) * timeGain;
        }
    }

    return true;
}

} // namespace acna
