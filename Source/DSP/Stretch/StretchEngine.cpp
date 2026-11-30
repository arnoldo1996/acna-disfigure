#include "StretchEngine.h"

#include "Core/DestructiveOps.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <limits>
#include <vector>

namespace acna
{

namespace
{
    struct XorShift32
    {
        explicit XorShift32 (juce::uint32 seed) : state (seed == 0 ? 0x9e3779b9u : seed) {}

        juce::uint32 next() noexcept
        {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return state;
        }

        float nextPhase() noexcept
        {
            return (float) ((double) next() / 4294967296.0) * juce::MathConstants<float>::twoPi;
        }

        juce::uint32 state;
    };

    int nextPowerOfTwo (int value) noexcept
    {
        int result = 1024;

        while (result < value && result < 65536)
            result <<= 1;

        return result;
    }

    float lerp (float a, float b, float amount) noexcept
    {
        return a + (b - a) * amount;
    }

    float principalArgument (float phase) noexcept
    {
        phase = std::fmod (phase + juce::MathConstants<float>::pi,
                           juce::MathConstants<float>::twoPi);

        if (phase < 0.0f)
            phase += juce::MathConstants<float>::twoPi;

        return phase - juce::MathConstants<float>::pi;
    }
}

//==============================================================================
void StretchSettings::sanitise()
{
    stretchRatio = juce::jlimit (1.0f, 1000.0f, stretchRatio);
    fftSize = nextPowerOfTwo (juce::jlimit (1024, 32768, fftSize));
    tonality = juce::jlimit (0.0f, 1.0f, tonality);
    pitchSemitones = juce::jlimit (-24.0f, 24.0f, pitchSemitones);
    stereoSpread = juce::jlimit (0.0f, 1.0f, stereoSpread);
    maximumOutputSeconds = juce::jlimit (1.0, 3600.0, maximumOutputSeconds);
}

int StretchSettings::getFftOrder() const noexcept
{
    int order = 10;
    int size = 1 << order;

    while (size < fftSize && order < 16)
    {
        size <<= 1;
        ++order;
    }

    return order;
}

double StretchSettings::getPitchRatio() const noexcept
{
    return std::pow (2.0, (double) pitchSemitones / 12.0);
}

int64_t StretchEngine::expectedOutputLength (int64_t inputLength, const StretchSettings& settings) noexcept
{
    if (inputLength <= 0)
        return 0;

    auto copy = settings;
    copy.sanitise();

    return (int64_t) std::llround ((double) inputLength * (double) copy.stretchRatio);
}

//==============================================================================
bool StretchEngine::render (const juce::AudioBuffer<float>& input,
                            double sampleRate,
                            const StretchSettings& settingsIn,
                            juce::AudioBuffer<float>& output,
                            std::atomic<float>* progress,
                            const std::atomic<bool>* cancelFlag,
                            juce::String* errorMessage)
{
    auto fail = [errorMessage] (const juce::String& reason)
    {
        if (errorMessage != nullptr)
            *errorMessage = reason;

        return false;
    };

    if (progress != nullptr)
        progress->store (0.0f);

    auto settings = settingsIn;
    settings.sanitise();

    const int numChannels = juce::jmax (1, input.getNumChannels());
    const auto inputLength = (int64_t) input.getNumSamples();

    if (inputLength <= 0 || sampleRate <= 0.0)
        return fail ("There is no audio to stretch.");

    const auto outputLength = expectedOutputLength (inputLength, settings);

    if (outputLength <= 0)
        return fail ("The stretch result is too short to render.");

    if ((double) outputLength / sampleRate > settings.maximumOutputSeconds)
    {
        return fail ("This stretch would produce "
                     + formatTimecode ((double) outputLength / sampleRate, false)
                     + " of audio at " + juce::String (settings.stretchRatio, 1)
                     + "x. The offline renderer is limited to "
                     + juce::String (settings.maximumOutputSeconds, 0)
                     + " seconds per pass; shorten the selection or the ratio.");
    }

    const double pitchRatio = settings.getPitchRatio();
    const auto renderLength = (int64_t) std::llround ((double) outputLength * pitchRatio);

    if (renderLength > (int64_t) std::numeric_limits<int>::max() / 4)
        return fail ("The stretch is too large to hold in memory.");

    // The renderer keeps a float buffer per channel plus a window-energy
    // accumulator; refuse combinations that would need more than ~1.5 GB.
    const double estimatedBytes = (double) renderLength
                                * ((double) numChannels * 4.0 + 4.0 + 4.0);
    if (estimatedBytes > 1.5e9)
        return fail ("This ratio and pitch combination needs too much memory. "
                     "Shorten the selection, lower the pitch shift or reduce the ratio.");

    const int fftSize = settings.fftSize;
    const int overlap = 4;
    const int hop = fftSize / overlap;
    const int numBins = fftSize / 2 + 1;

    if (renderLength < fftSize)
        return fail ("The selection is shorter than one FFT window.");

    juce::dsp::FFT fft (settings.getFftOrder());
    juce::ScopedNoDenormals noDenormals;

    std::vector<float> window ((size_t) fftSize);

    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                    * (float) i / (float) fftSize);

    juce::AudioBuffer<float> rendered (numChannels, (int) renderLength);
    rendered.clear();

    std::vector<float> windowSum ((size_t) renderLength, 0.0f);
    std::vector<float> fftData ((size_t) fftSize * 2, 0.0f);
    std::vector<float> sharedPhase ((size_t) numBins, 0.0f);
    std::vector<float> randomPhase ((size_t) numBins, 0.0f);
    std::vector<float> magnitude ((size_t) numBins, 0.0f);
    std::vector<float> originalPhase ((size_t) numBins, 0.0f);

    // Per-channel phase-vocoder state. Keeping a continuous output phase is what
    // makes high tonality settings coherent instead of comb-filtered.
    std::vector<std::vector<float>> previousPhase ((size_t) numChannels, std::vector<float> ((size_t) numBins, 0.0f));
    std::vector<std::vector<float>> vocoderPhase ((size_t) numChannels, std::vector<float> ((size_t) numBins, 0.0f));
    std::vector<char> phaseInitialised ((size_t) numChannels, 0);

    std::vector<float> binPhaseAdvance ((size_t) numBins, 0.0f);

    for (int bin = 0; bin < numBins; ++bin)
        binPhaseAdvance[(size_t) bin] = (float) (juce::MathConstants<double>::twoPi
                                                * (double) bin * (double) hop / (double) fftSize);

    std::vector<XorShift32> channelRng;
    channelRng.reserve ((size_t) numChannels);

    for (int channel = 0; channel < numChannels; ++channel)
        channelRng.emplace_back ((juce::uint32) settings.randomSeed + (juce::uint32) channel * 7919u);

    XorShift32 sharedRng ((juce::uint32) settings.randomSeed ^ 0xa5a5a5a5u);

    const double analysisStep = (double) hop / ((double) settings.stretchRatio * pitchRatio);
    const auto totalFrames = (renderLength + hop - 1) / hop;
    const double phaseScale = (double) settings.stretchRatio * pitchRatio;

    std::vector<float> analysisAdvance ((size_t) numBins, 0.0f);

    for (int bin = 0; bin < numBins; ++bin)
        analysisAdvance[(size_t) bin] = (float) (juce::MathConstants<double>::twoPi
                                                * (double) bin * analysisStep / (double) fftSize);

    double analysisPosition = 0.0;
    int64_t frameIndex = 0;

    for (int64_t destination = 0; destination < renderLength; destination += hop, ++frameIndex)
    {
        if (cancelFlag != nullptr && (frameIndex % 8) == 0 && cancelFlag->load())
            return fail ("Stretch cancelled.");

        for (int bin = 1; bin < numBins - 1; ++bin)
            sharedPhase[(size_t) bin] = sharedRng.nextPhase();

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto* source = input.getReadPointer (juce::jmin (channel, input.getNumChannels() - 1));
            const auto channelRnd = (float) (channel == 0 ? 0.0f : settings.stereoSpread);

            for (int bin = 1; bin < numBins - 1; ++bin)
                randomPhase[(size_t) bin] = lerp (sharedPhase[(size_t) bin],
                                                  channelRng[(size_t) channel].nextPhase(),
                                                  channelRnd);

            // Windowed analysis frame with linear interpolation between samples.
            for (int i = 0; i < fftSize; ++i)
            {
                const auto position = analysisPosition + (double) i;
                const auto index = (int64_t) std::floor (position);

                float value = 0.0f;

                if (index >= 0 && index < inputLength)
                {
                    const auto fraction = (float) (position - (double) index);
                    const auto a = source[index];
                    const auto b = index + 1 < inputLength ? source[index + 1] : 0.0f;
                    value = lerp (a, b, fraction);
                }

                fftData[(size_t) i] = value * window[(size_t) i];
            }

            for (int i = fftSize; i < fftSize * 2; ++i)
                fftData[(size_t) i] = 0.0f;

            fft.performRealOnlyForwardTransform (fftData.data(), true);

            const auto dcValue = fftData[0];
            const auto nyquistValue = fftData[(size_t) (numBins - 1) * 2];

            for (int bin = 0; bin < numBins; ++bin)
            {
                const auto real = fftData[(size_t) bin * 2];
                const auto imaginary = fftData[(size_t) bin * 2 + 1];

                magnitude[(size_t) bin] = std::sqrt (real * real + imaginary * imaginary);
                originalPhase[(size_t) bin] = std::atan2 (imaginary, real);
            }

            for (int bin = 1; bin < numBins - 1; ++bin)
            {
                const auto measured = originalPhase[(size_t) bin];
                auto& previous = previousPhase[(size_t) channel][(size_t) bin];
                auto& vocoder = vocoderPhase[(size_t) channel][(size_t) bin];

                if (phaseInitialised[(size_t) channel] == 0)
                {
                    vocoder = measured;
                }
                else
                {
                    // True phase advance = expected advance over the analysis hop
                    // plus the measured deviation, scaled to the synthesis hop.
                    const auto deviation = principalArgument (measured - previous
                                                              - analysisAdvance[(size_t) bin]);
                    vocoder = principalArgument (vocoder + binPhaseAdvance[(size_t) bin]
                                                 + deviation * (float) phaseScale);
                }

                previous = measured;

                float phase = vocoder;

                if (settings.tonality < 0.999f)
                    phase = lerp (randomPhase[(size_t) bin], vocoder, settings.tonality);

                const auto mag = magnitude[(size_t) bin];
                fftData[(size_t) bin * 2] = mag * std::cos (phase);
                fftData[(size_t) bin * 2 + 1] = mag * std::sin (phase);
            }

            phaseInitialised[(size_t) channel] = 1;

            // DC and Nyquist stay real so the inverse transform cannot drift.
            fftData[0] = dcValue;
            fftData[1] = 0.0f;
            fftData[(size_t) (numBins - 1) * 2] = nyquistValue;
            fftData[(size_t) (numBins - 1) * 2 + 1] = 0.0f;

            fft.performRealOnlyInverseTransform (fftData.data());

            auto* destinationChannel = rendered.getWritePointer (channel);

            for (int i = 0; i < fftSize; ++i)
            {
                const auto sample = destination + i;

                if (sample >= renderLength)
                    break;

                destinationChannel[sample] += fftData[(size_t) i] * window[(size_t) i];

                if (channel == 0)
                    windowSum[(size_t) sample] += window[(size_t) i] * window[(size_t) i];
            }
        }

        analysisPosition += analysisStep;

        if (progress != nullptr && (frameIndex % 8) == 0)
            progress->store (juce::jlimit (0.0f, 1.0f, (float) frameIndex / (float) totalFrames));
    }

    // Normalise the overlap-add by the actual window energy at each sample.
    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* data = rendered.getWritePointer (channel);

        for (int64_t sample = 0; sample < renderLength; ++sample)
        {
            const auto energy = windowSum[(size_t) sample];

            if (energy > 0.000001f)
                data[sample] /= energy;
        }
    }

    if (std::abs (pitchRatio - 1.0) > 0.0001)
    {
        auto shifted = ops::resample (rendered, sampleRate * pitchRatio, sampleRate);

        output.setSize (numChannels, (int) outputLength);
        output.clear();

        const auto copyLength = juce::jmin ((int) outputLength, shifted.getNumSamples());

        for (int channel = 0; channel < numChannels; ++channel)
            output.copyFrom (channel, 0, shifted, channel, 0, copyLength);
    }
    else
    {
        output.setSize (numChannels, (int) outputLength);
        output.clear();

        const auto copyLength = juce::jmin ((int) outputLength, rendered.getNumSamples());

        for (int channel = 0; channel < numChannels; ++channel)
            output.copyFrom (channel, 0, rendered, channel, 0, copyLength);
    }

    if (progress != nullptr)
        progress->store (1.0f);

    return true;
}

} // namespace acna
