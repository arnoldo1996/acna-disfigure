#include "SpectralAnalysis.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>

namespace acna
{

SpectralImage SpectralAnalysis::analyse (const juce::AudioBuffer<float>& buffer,
                                         double sampleRate,
                                         int columns,
                                         double lowFrequency,
                                         double highFrequency)
{
    SpectralImage image;

    const auto numSamples = (int64_t) buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0 || sampleRate <= 0.0 || columns <= 0)
        return image;

    columns = juce::jlimit (1, 4096, columns);
    image.columns = columns;
    image.bands = 48;
    image.lowFrequency = lowFrequency;
    image.highFrequency = juce::jmin (highFrequency, sampleRate * 0.5);

    const int fftOrder = 10; // 1024-point analysis window
    const int fftSize = 1 << fftOrder;
    const int numBins = fftSize / 2 + 1;

    juce::dsp::FFT fft (fftOrder);
    juce::ScopedNoDenormals noDenormals;

    std::vector<float> window ((size_t) fftSize);

    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                    * (float) i / (float) fftSize);

    std::vector<float> fftData ((size_t) fftSize * 2, 0.0f);
    std::vector<float> bandEnergy ((size_t) image.bands, 0.0f);

    // Precompute the bin span for each log-spaced band.
    std::vector<int> binStart ((size_t) image.bands, 0);
    std::vector<int> binEnd ((size_t) image.bands, 0);

    const double ratio = image.highFrequency / image.lowFrequency;

    for (int band = 0; band < image.bands; ++band)
    {
        const auto fromHz = image.lowFrequency * std::pow (ratio, (double) band / image.bands);
        const auto toHz = image.lowFrequency * std::pow (ratio, (double) (band + 1) / image.bands);

        auto fromBin = (int) std::floor (fromHz * fftSize / sampleRate);
        auto toBin = (int) std::ceil (toHz * fftSize / sampleRate);

        fromBin = juce::jlimit (1, numBins - 1, fromBin);
        toBin = juce::jlimit (fromBin + 1, numBins, toBin);

        binStart[(size_t) band] = fromBin;
        binEnd[(size_t) band] = toBin;
    }

    image.values.assign ((size_t) (image.bands * columns), 0.0f);

    const auto hop = juce::jmax ((int64_t) 1, numSamples / columns);
    float largest = 0.0f;

    for (int column = 0; column < columns; ++column)
    {
        const auto centre = column * hop + hop / 2;
        const auto start = juce::jlimit ((int64_t) 0, juce::jmax ((int64_t) 0, numSamples - 1),
                                         centre - fftSize / 2);

        for (int i = 0; i < fftSize; ++i)
        {
            const auto index = start + i;
            float value = 0.0f;

            if (index < numSamples)
            {
                for (int channel = 0; channel < numChannels; ++channel)
                    value += buffer.getSample (channel, (int) index);

                value /= (float) numChannels;
            }

            fftData[(size_t) i] = value * window[(size_t) i];
        }

        for (int i = fftSize; i < fftSize * 2; ++i)
            fftData[(size_t) i] = 0.0f;

        fft.performRealOnlyForwardTransform (fftData.data(), true);

        for (int band = 0; band < image.bands; ++band)
        {
            double sum = 0.0;

            for (int bin = binStart[(size_t) band]; bin < binEnd[(size_t) band]; ++bin)
            {
                const auto real = fftData[(size_t) bin * 2];
                const auto imaginary = fftData[(size_t) bin * 2 + 1];
                sum += (double) real * (double) real + (double) imaginary * (double) imaginary;
            }

            const auto count = juce::jmax (1, binEnd[(size_t) band] - binStart[(size_t) band]);
            const auto amplitude = (float) std::sqrt (sum / (double) count);

            bandEnergy[(size_t) band] = amplitude;
            largest = juce::jmax (largest, amplitude);
        }

        for (int band = 0; band < image.bands; ++band)
            image.values[(size_t) band * (size_t) columns + (size_t) column] = bandEnergy[(size_t) band];
    }

    // Normalise against the loudest cell so quiet material still reads clearly,
    // then map -60..0 dB to 0..1.
    if (largest > 0.0000001f)
    {
        const auto floorDb = -60.0f;

        for (auto& value : image.values)
        {
            const auto db = 20.0f * std::log10 (juce::jmax (value, 0.0000001f) / largest);
            const auto normalised = juce::jlimit (0.0f, 1.0f, (db - floorDb) / -floorDb);
            value = std::pow (normalised, 1.35f);
        }
    }

    return image;
}

} // namespace acna
