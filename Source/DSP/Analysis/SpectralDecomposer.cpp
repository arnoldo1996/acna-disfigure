#include "SpectralDecomposer.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace acna
{

bool SpectralDecomposer::decompose (const juce::AudioBuffer<float>& input,
                                    double sampleRate,
                                    juce::AudioBuffer<float>& harmonic,
                                    juce::AudioBuffer<float>& noise,
                                    juce::AudioBuffer<float>& transients,
                                    std::atomic<float>* progress,
                                    const std::atomic<bool>* cancelFlag)
{
    const auto length = (int64_t) input.getNumSamples();
    const int numChannels = juce::jlimit (1, 2, input.getNumChannels());

    if (length < fftSize || sampleRate <= 0.0)
        return false;

    if (progress != nullptr)
        progress->store (0.0f);

    harmonic.setSize (numChannels, (int) length);
    noise.setSize (numChannels, (int) length);
    transients.setSize (numChannels, (int) length);
    harmonic.clear();
    noise.clear();
    transients.clear();

    juce::dsp::FFT fft (fftOrder);
    juce::ScopedNoDenormals noDenormals;

    std::vector<float> window ((size_t) fftSize);

    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                    * (float) i / (float) fftSize);

    std::vector<float> windowSum ((size_t) length, 0.0f);

    std::vector<float> spectrum ((size_t) fftSize * 2, 0.0f);
    std::vector<float> harmonicSpectrum ((size_t) fftSize * 2, 0.0f);
    std::vector<float> noiseSpectrum ((size_t) fftSize * 2, 0.0f);
    std::vector<float> transientSpectrum ((size_t) fftSize * 2, 0.0f);

    std::vector<float> magnitude ((size_t) numBins, 0.0f);
    std::vector<float> harmonicMagnitude ((size_t) numBins, 0.0f);
    std::vector<float> previousMagnitude ((size_t) numBins, 0.0f);
    std::vector<float> history ((size_t) (medianFrames * numBins), 0.0f);
    std::vector<float> medianScratch ((size_t) medianFrames, 0.0f);

    const auto totalFrames = (length + hopSize - 1) / hopSize;
    int64_t frameIndex = 0;

    for (int channel = 0; channel < numChannels; ++channel)
    {
        std::fill (history.begin(), history.end(), 0.0f);
        std::fill (previousMagnitude.begin(), previousMagnitude.end(), 0.0f);

        int historyIndex = 0;
        float fluxEnvelope = 0.0f;
        float fluxPeak = 1.0e-9f;

        const auto* source = input.getReadPointer (channel);
        auto* harmonicOut = harmonic.getWritePointer (channel);
        auto* noiseOut = noise.getWritePointer (channel);
        auto* transientOut = transients.getWritePointer (channel);

        frameIndex = 0;

        for (int64_t start = 0; start < length; start += hopSize, ++frameIndex)
        {
            if (cancelFlag != nullptr && (frameIndex % 8) == 0 && cancelFlag->load())
                return false;

            for (int i = 0; i < fftSize; ++i)
            {
                const auto index = start + i;
                const auto value = index < length ? source[index] : 0.0f;
                spectrum[(size_t) i] = value * window[(size_t) i];
            }

            for (int i = fftSize; i < fftSize * 2; ++i)
                spectrum[(size_t) i] = 0.0f;

            fft.performRealOnlyForwardTransform (spectrum.data(), true);

            for (int bin = 0; bin < numBins; ++bin)
            {
                const auto real = spectrum[(size_t) bin * 2];
                const auto imaginary = spectrum[(size_t) bin * 2 + 1];
                const auto mag = std::sqrt (real * real + imaginary * imaginary);
                magnitude[(size_t) bin] = mag;

                // Median across recent frames per bin.
                for (int k = 0; k < medianFrames; ++k)
                    medianScratch[(size_t) k] = history[(size_t) k * numBins + (size_t) bin];

                std::nth_element (medianScratch.begin(),
                                  medianScratch.begin() + medianFrames / 2,
                                  medianScratch.end());
                harmonicMagnitude[(size_t) bin] = medianScratch[(size_t) (medianFrames / 2)];

                history[(size_t) historyIndex * numBins + (size_t) bin] = mag;
            }

            historyIndex = (historyIndex + 1) % medianFrames;

            // Spectral flux drives the transient mask.
            float flux = 0.0f;

            for (int bin = 0; bin < numBins; ++bin)
            {
                flux += juce::jmax (0.0f, magnitude[(size_t) bin] - previousMagnitude[(size_t) bin]);
                previousMagnitude[(size_t) bin] = magnitude[(size_t) bin];
            }

            fluxEnvelope = juce::jmax (flux, fluxEnvelope * 0.82f);
            fluxPeak = juce::jmax (fluxPeak, fluxEnvelope);
            const auto transientAmount = juce::jlimit (0.0f, 1.0f,
                                                      (fluxEnvelope / fluxPeak - 0.3f) / 0.55f);

            for (int bin = 0; bin < numBins; ++bin)
            {
                const auto real = spectrum[(size_t) bin * 2];
                const auto imaginary = spectrum[(size_t) bin * 2 + 1];
                const auto mag = magnitude[(size_t) bin];
                const auto harmonicMag = harmonicMagnitude[(size_t) bin];
                const auto residualMag = juce::jmax (0.0f, mag - harmonicMag);

                const auto h2 = harmonicMag * harmonicMag;
                const auto r2 = residualMag * residualMag;
                const auto mask = h2 / juce::jmax (1.0e-18f, h2 + r2);

                const auto harmonicReal = real * mask;
                const auto harmonicImaginary = imaginary * mask;
                const auto residualReal = real - harmonicReal;
                const auto residualImaginary = imaginary - harmonicImaginary;

                harmonicSpectrum[(size_t) bin * 2] = harmonicReal;
                harmonicSpectrum[(size_t) bin * 2 + 1] = harmonicImaginary;

                const auto transientReal = residualReal * transientAmount;
                const auto transientImaginary = residualImaginary * transientAmount;

                transientSpectrum[(size_t) bin * 2] = transientReal;
                transientSpectrum[(size_t) bin * 2 + 1] = transientImaginary;

                noiseSpectrum[(size_t) bin * 2] = residualReal - transientReal;
                noiseSpectrum[(size_t) bin * 2 + 1] = residualImaginary - transientImaginary;
            }

            for (auto* buffer : { harmonicSpectrum.data(), noiseSpectrum.data(), transientSpectrum.data() })
            {
                buffer[1] = 0.0f;
                buffer[(size_t) (numBins - 1) * 2 + 1] = 0.0f;
            }

            fft.performRealOnlyInverseTransform (harmonicSpectrum.data());
            fft.performRealOnlyInverseTransform (noiseSpectrum.data());
            fft.performRealOnlyInverseTransform (transientSpectrum.data());

            for (int i = 0; i < fftSize; ++i)
            {
                const auto index = start + i;

                if (index >= length)
                    break;

                const auto synthWindow = window[(size_t) i];
                harmonicOut[index] += harmonicSpectrum[(size_t) i] * synthWindow;
                noiseOut[index] += noiseSpectrum[(size_t) i] * synthWindow;
                transientOut[index] += transientSpectrum[(size_t) i] * synthWindow;

                if (channel == 0)
                    windowSum[(size_t) index] += synthWindow * synthWindow;
            }

            if (progress != nullptr && channel == 0 && (frameIndex % 8) == 0)
                progress->store (juce::jlimit (0.0f, 0.99f,
                                               (float) frameIndex / (float) juce::jmax ((int64_t) 1, totalFrames)));
        }
    }

    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* harmonicData = harmonic.getWritePointer (channel);
        auto* noiseData = noise.getWritePointer (channel);
        auto* transientData = transients.getWritePointer (channel);

        for (int64_t i = 0; i < length; ++i)
        {
            const auto sum = windowSum[(size_t) i];

            if (sum > 1.0e-6f)
            {
                harmonicData[i] /= sum;
                noiseData[i] /= sum;
                transientData[i] /= sum;
            }
        }
    }

    if (progress != nullptr)
        progress->store (1.0f);

    juce::ignoreUnused (sampleRate);
    return true;
}

} // namespace acna
