#include "AudioEngine.h"

namespace acna
{

AudioEngine::AudioEngine()
{
    declick.reset (48000.0, 0.004);
    gain.reset (48000.0, 0.01);
    gain.setCurrentAndTargetValue (1.0f);
    declick.setCurrentAndTargetValue (0.0f);
}

void AudioEngine::prepare (double newSampleRate, int newMaximumBlockSize, int newNumChannels)
{
    sampleRate = juce::jmax (1000.0, newSampleRate);
    maximumBlockSize = juce::jmax (1, newMaximumBlockSize);
    numChannels = juce::jlimit (1, 2, newNumChannels);

    declick.reset (sampleRate, 0.004);
    gain.reset (sampleRate, 0.01);
    gain.setCurrentAndTargetValue (decibelsToGain (gainDecibels.load()));

    resetPeaks();
}

void AudioEngine::releaseResources()
{
    resetPeaks();
}

void AudioEngine::reset()
{
    playing.store (false);
    position.store (0);
    declick.setCurrentAndTargetValue (0.0f);
    resetPeaks();
}

//==============================================================================
void AudioEngine::setBuffer (SampleBufferPtr newBuffer)
{
    const auto previousLength = getLengthSamples();

    buffer.store (std::move (newBuffer));

    const auto length = getLengthSamples();

    if (length <= 0)
    {
        playing.store (false);
        position.store (0);
        loopStart.store (0);
        loopEnd.store (0);
        return;
    }

    const auto current = position.load();

    if (previousLength != length || current > length)
        position.store (juce::jlimit ((int64_t) 0, length, current));

    if (loopEnd.load() <= loopStart.load() || loopEnd.load() > length)
    {
        loopStart.store (0);
        loopEnd.store (length);
    }
}

SampleBufferPtr AudioEngine::getBuffer() const
{
    return buffer.load();
}

int64_t AudioEngine::getLengthSamples() const
{
    const auto snapshot = buffer.load();
    return snapshot != nullptr ? snapshot->getNumSamples() : 0;
}

void AudioEngine::setPlaying (bool shouldPlay)
{
    if (shouldPlay && getLengthSamples() <= 0)
        return;

    playing.store (shouldPlay);

    if (shouldPlay)
    {
        const auto length = getLengthSamples();

        if (getPositionSamples() >= length)
            position.store (loopEnabled.load() ? loopStart.load() : 0);
    }
}

void AudioEngine::togglePlayback()
{
    setPlaying (! isPlaying());
}

void AudioEngine::setLoopEnabled (bool shouldLoop)
{
    loopEnabled.store (shouldLoop);
}

void AudioEngine::setLoopRange (TimeSelection range)
{
    const auto length = getLengthSamples();
    const auto clamped = range.clampedTo (length);

    if (clamped.length() <= 0)
    {
        loopStart.store (0);
        loopEnd.store (length);
        return;
    }

    loopStart.store (clamped.start);
    loopEnd.store (clamped.end);
}

TimeSelection AudioEngine::getLoopRange() const
{
    return { loopStart.load(), loopEnd.load() };
}

void AudioEngine::setPositionSamples (int64_t newPosition)
{
    position.store (juce::jlimit ((int64_t) 0, getLengthSamples(), newPosition));
}

void AudioEngine::setPositionSeconds (double seconds)
{
    setPositionSamples ((int64_t) std::llround (seconds * sampleRate));
}

double AudioEngine::getPositionSeconds() const
{
    return (double) getPositionSamples() / sampleRate;
}

void AudioEngine::setGainDecibels (float decibels)
{
    gainDecibels.store (juce::jlimit (-60.0f, 24.0f, decibels));
    gain.setTargetValue (decibelsToGain (gainDecibels.load()));
}

//==============================================================================
void AudioEngine::render (juce::AudioBuffer<float>& output,
                          int startSample,
                          int numSamples,
                          const juce::AudioBuffer<float>* throughInput)
{
    if (numSamples <= 0)
        return;

    output.clear (startSample, numSamples);

    const auto snapshot = buffer.load();

    if (snapshot == nullptr || snapshot->isEmpty())
    {
        playing.store (false);

        if (throughInput != nullptr)
        {
            const auto channels = juce::jmin (output.getNumChannels(), throughInput->getNumChannels());

            for (int channel = 0; channel < channels; ++channel)
                output.copyFrom (channel, startSample, *throughInput, channel, 0, numSamples);
        }

        return;
    }

    const auto& audio = snapshot->audio;
    const auto length = snapshot->getNumSamples();
    const auto sourceChannels = audio.getNumChannels();

    // Meter ballistics: decay between blocks so held peaks release.
    peakLeft.store (peakLeft.load() * 0.9f);
    peakRight.store (peakRight.load() * 0.9f);

    auto localPosition = juce::jlimit ((int64_t) 0, length, position.load());
    auto localLoopStart = juce::jlimit ((int64_t) 0, length, loopStart.load());
    auto localLoopEnd = juce::jlimit (localLoopStart, length, loopEnd.load());
    const bool useLoop = loopEnabled.load() && localLoopEnd > localLoopStart;
    const bool isPlaying = playing.load();

    declick.setTargetValue (isPlaying ? 1.0f : 0.0f);
    gain.setTargetValue (decibelsToGain (gainDecibels.load()));

    float peak[2] { 0.0f, 0.0f };

    for (int i = 0; i < numSamples; ++i)
    {
        const auto envelope = declick.getNextValue();
        const auto blockGain = gain.getNextValue();

        if (! isPlaying && envelope <= 0.00005f)
            break;

        if (localPosition >= length)
        {
            if (useLoop)
            {
                localPosition = localLoopStart;
            }
            else
            {
                playing.store (false);
                break;
            }
        }

        const auto sample = (int) localPosition;

        for (int channel = 0; channel < output.getNumChannels(); ++channel)
        {
            const int sourceChannel = sourceChannels > 1 ? juce::jmin (channel, sourceChannels - 1) : 0;
            const auto value = audio.getSample (sourceChannel, sample) * envelope * blockGain;

            output.setSample (channel, startSample + i, value);
            peak[juce::jmin (channel, 1)] = juce::jmax (peak[juce::jmin (channel, 1)], std::abs (value));
        }

        ++localPosition;

        if (useLoop && localPosition >= localLoopEnd)
            localPosition = localLoopStart;
    }

    position.store (juce::jlimit ((int64_t) 0, length, localPosition));

    peakLeft.store (juce::jmax (peakLeft.load(), peak[0]));
    peakRight.store (juce::jmax (peakRight.load(), peak[1]));
}

float AudioEngine::getPeakLevel (int channel) const
{
    return channel == 0 ? peakLeft.load() : peakRight.load();
}

void AudioEngine::resetPeaks()
{
    peakLeft.store (0.0f);
    peakRight.store (0.0f);
}

} // namespace acna
