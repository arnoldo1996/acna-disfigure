#include "SpectralProcessor.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>

namespace acna
{

SpectralProcessor::SpectralProcessor()
    : fft (std::make_unique<juce::dsp::FFT> (fftOrder))
{
}

void SpectralProcessor::prepare (double newSampleRate, int, int outputChannels)
{
    sampleRate = juce::jmax (1000.0, newSampleRate);
    numChannels = juce::jlimit (1, 2, outputChannels);

    window.resize ((size_t) fftSize);
    binFrequency.resize ((size_t) numBins);
    shiftScratch.resize ((size_t) numBins);

    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                    * (float) i / (float) fftSize);

    for (int bin = 0; bin < numBins; ++bin)
        binFrequency[(size_t) bin] = (float) ((double) bin * sampleRate / (double) fftSize);

    channels.resize ((size_t) numChannels);

    for (auto& state : channels)
        state = ChannelState {};

    for (auto& state : channels)
    {
        state.history.assign ((size_t) fftSize, 0.0f);
        state.overlap.assign ((size_t) fftSize * 2, 0.0f);
        state.dryDelay.assign ((size_t) fftSize, 0.0f);
        state.frozenMagnitude.assign ((size_t) numBins, 0.0f);
        state.frozenPhase.assign ((size_t) numBins, 0.0f);
        state.previousMagnitude.assign ((size_t) numBins, 0.0f);
        state.peakMask.assign ((size_t) numBins, 0);
        state.spectrum.assign ((size_t) fftSize * 2, 0.0f);
    }

    wasFrozen = false;
}

void SpectralProcessor::reset()
{
    for (auto& state : channels)
    {
        std::fill (state.history.begin(), state.history.end(), 0.0f);
        std::fill (state.overlap.begin(), state.overlap.end(), 0.0f);
        std::fill (state.dryDelay.begin(), state.dryDelay.end(), 0.0f);
        std::fill (state.frozenMagnitude.begin(), state.frozenMagnitude.end(), 0.0f);
        std::fill (state.frozenPhase.begin(), state.frozenPhase.end(), 0.0f);
        std::fill (state.previousMagnitude.begin(), state.previousMagnitude.end(), 0.0f);
        state.historyIndex = 0;
        state.overlapIndex = 0;
        state.dryIndex = 0;
        state.samplesToHop = hopSize;
    }

    wasFrozen = false;
    frozenEnergy.store (0.0f);
}

//==============================================================================
void SpectralProcessor::processFrame (ChannelState& state, const SpectralParameters& parameters)
{
    const int size = fftSize;

    // Gather the analysis window from the circular history (oldest first).
    for (int i = 0; i < size; ++i)
    {
        const auto index = (state.historyIndex + i) % size;
        state.spectrum[(size_t) i] = state.history[(size_t) index] * window[(size_t) i];
    }

    for (int i = fftSize; i < fftSize * 2; ++i)
        state.spectrum[(size_t) i] = 0.0f;

    fft->performRealOnlyForwardTransform (state.spectrum.data(), true);

    const auto binWidth = (float) sampleRate / (float) fftSize;
    const auto gateLinear = decibelsToGain (juce::jlimit (-90.0f, 0.0f, parameters.gateDecibels));
    const auto tilt = juce::jlimit (-18.0f, 18.0f, parameters.tiltDecibels);
    const auto harmonics = juce::jlimit (0.0f, 1.0f, parameters.harmonics);
    const auto smear = juce::jlimit (0.0f, 0.98f, parameters.smear);
    const auto freeze = parameters.freeze;

    // One-pole smoothing on the freeze transition.
    float maxMagnitude = 0.0f;

    for (int bin = 0; bin < numBins; ++bin)
    {
        const auto real = state.spectrum[(size_t) bin * 2];
        const auto imaginary = state.spectrum[(size_t) bin * 2 + 1];
        const auto magnitude = std::sqrt (real * real + imaginary * imaginary);
        maxMagnitude = juce::jmax (maxMagnitude, magnitude);

        if (! freeze)
        {
            state.frozenMagnitude[(size_t) bin] = magnitude;
            state.frozenPhase[(size_t) bin] = std::atan2 (imaginary, real);
        }
    }

    frozenEnergy.store (maxMagnitude);

    // Advance the frozen phase so a freeze becomes a steady tone rather than a
    // repeated frame.
    if (freeze)
    {
        const auto advance = juce::MathConstants<float>::twoPi
                           * (float) hopSize / (float) fftSize;

        for (int bin = 0; bin < numBins; ++bin)
            state.frozenPhase[(size_t) bin] = std::fmod (
                state.frozenPhase[(size_t) bin] + advance * (float) bin,
                juce::MathConstants<float>::twoPi);
    }

    // Harmonic emphasis marker (local maxima).
    for (int bin = 1; bin < numBins - 1; ++bin)
    {
        const auto current = state.frozenMagnitude[(size_t) bin];
        const auto previous = state.frozenMagnitude[(size_t) bin - 1];
        const auto next = state.frozenMagnitude[(size_t) bin + 1];

        if (current > previous && current >= next && current > maxMagnitude * 0.0005f)
            state.peakMask[(size_t) bin] = 1;
        else
            state.peakMask[(size_t) bin] = 0;
    }

    // Frequency shift.
    const auto shiftBins = (int) std::lround (parameters.shiftHertz / juce::jmax (1.0f, binWidth));
    const bool shifting = shiftBins != 0;

    if (shifting)
    {
        for (int bin = 0; bin < numBins; ++bin)
            shiftScratch[(size_t) bin] = state.frozenMagnitude[(size_t) bin];
    }

    for (int bin = 0; bin < numBins; ++bin)
    {
        const auto sourceBin = juce::jlimit (0, numBins - 1, bin - shiftBins);
        auto magnitude = shifting ? shiftScratch[(size_t) sourceBin]
                                  : state.frozenMagnitude[(size_t) bin];
        auto phase = shifting ? state.frozenPhase[(size_t) (sourceBin)]
                              : state.frozenPhase[(size_t) bin];

        // Gate relative to the frame peak.
        if (maxMagnitude > 0.000001f && magnitude / maxMagnitude < gateLinear)
            magnitude = 0.0f;

        // Harmonic emphasis: attenuate everything that is not a peak.
        if (harmonics > 0.001f)
        {
            if (state.peakMask[(size_t) bin] == 0)
                magnitude *= 1.0f - 0.85f * harmonics;
        }

        // Temporal smear.
        magnitude += (state.previousMagnitude[(size_t) bin] - magnitude) * smear;
        state.previousMagnitude[(size_t) bin] = magnitude;

        // Spectral tilt across the band.
        if (std::abs (tilt) > 0.01f)
        {
            const auto normalised = (float) bin / (float) juce::jmax (1, numBins - 1);
            magnitude *= decibelsToGain (tilt * (normalised * 2.0f - 1.0f));
        }

        state.spectrum[(size_t) bin * 2] = magnitude * std::cos (phase);
        state.spectrum[(size_t) bin * 2 + 1] = magnitude * std::sin (phase);
    }

    // Keep DC and Nyquist real.
    state.spectrum[1] = 0.0f;
    state.spectrum[(size_t) (numBins - 1) * 2 + 1] = 0.0f;

    fft->performRealOnlyInverseTransform (state.spectrum.data());

    // Overlap-add with the synthesis window. The double window normalises to 1.5
    // at 75% overlap.
    const auto ringSize = (int) state.overlap.size();

    for (int i = 0; i < fftSize; ++i)
    {
        const auto index = (state.overlapIndex + i) % ringSize;
        state.overlap[(size_t) index] += state.spectrum[(size_t) i] * window[(size_t) i] / 1.5f;
    }
}

//==============================================================================
void SpectralProcessor::process (juce::AudioBuffer<float>& buffer,
                                 int startSample,
                                 int numSamples,
                                 const SpectralParameters& parameters)
{
    if (numSamples <= 0 || channels.empty())
        return;

    const auto mix = juce::jlimit (0.0f, 1.0f, parameters.mix);

    for (int channel = 0; channel < juce::jmin (2, buffer.getNumChannels()); ++channel)
    {
        auto& state = channels[(size_t) juce::jmin (channel, (int) channels.size() - 1)];
        auto* data = buffer.getWritePointer (channel, startSample);

        const auto ringSize = (int) state.overlap.size();

        for (int sample = 0; sample < numSamples; ++sample)
        {
            const auto input = data[sample];

            // Dry delay (matches the STFT latency).
            const auto delayed = state.dryDelay[(size_t) state.dryIndex];
            state.dryDelay[(size_t) state.dryIndex] = input;
            state.dryIndex = (state.dryIndex + 1) % fftSize;

            // Analysis history.
            state.history[(size_t) state.historyIndex] = input;
            state.historyIndex = (state.historyIndex + 1) % fftSize;

            if (--state.samplesToHop == 0)
            {
                state.samplesToHop = hopSize;
                processFrame (state, parameters);
            }

            const auto wet = state.overlap[(size_t) state.overlapIndex];
            state.overlap[(size_t) state.overlapIndex] = 0.0f;
            state.overlapIndex = (state.overlapIndex + 1) % ringSize;

            data[sample] = delayed + (wet - delayed) * mix;
        }
    }

    // Mono buffer: run the second channel's state only when needed. Any extra
    // state is flushed by processing silence, which keeps the delay aligned.
    if (buffer.getNumChannels() == 1 && channels.size() > 1)
    {
        auto& state = channels[1];
        const auto ringSize = (int) state.overlap.size();

        for (int sample = 0; sample < numSamples; ++sample)
        {
            state.dryDelay[(size_t) state.dryIndex] = 0.0f;
            state.dryIndex = (state.dryIndex + 1) % fftSize;
            state.history[(size_t) state.historyIndex] = 0.0f;
            state.historyIndex = (state.historyIndex + 1) % fftSize;

            if (--state.samplesToHop == 0)
            {
                state.samplesToHop = hopSize;
                processFrame (state, parameters);
            }

            state.overlap[(size_t) state.overlapIndex] = 0.0f;
            state.overlapIndex = (state.overlapIndex + 1) % ringSize;
        }
    }

    wasFrozen = parameters.freeze;
}

} // namespace acna
