#pragma once

#include "Core/AcnaTypes.h"

#include <atomic>

namespace acna
{

//==============================================================================
/** The playback half of the audio engine.

    Owns transport state and reads the immutable working buffer. All state the
    audio callback touches is atomic or preallocated; the only shared object is a
    SampleBufferPtr published by the message thread and released automatically
    when the last reader is done with it.
*/
class AudioEngine
{
public:
    AudioEngine();

    void prepare (double sampleRate, int maximumBlockSize, int numChannels);
    void releaseResources();
    void reset();

    void setBuffer (SampleBufferPtr newBuffer);
    SampleBufferPtr getBuffer() const;
    int64_t getLengthSamples() const;

    void setPlaying (bool shouldPlay);
    bool isPlaying() const noexcept { return playing.load (std::memory_order_relaxed); }
    void togglePlayback();

    void setLoopEnabled (bool shouldLoop);
    bool isLoopEnabled() const noexcept { return loopEnabled.load (std::memory_order_relaxed); }

    void setLoopRange (TimeSelection range);
    TimeSelection getLoopRange() const;

    void setPositionSamples (int64_t position);
    void setPositionSeconds (double seconds);
    int64_t getPositionSamples() const noexcept { return position.load (std::memory_order_relaxed); }
    double getPositionSeconds() const;

    void setGainDecibels (float decibels);
    float getGainDecibels() const noexcept { return gainDecibels.load (std::memory_order_relaxed); }

    /** Renders into `output` (overwriting the block). If no source is loaded,
        the `throughInput` block is copied instead, so the plugin remains a clean
        passthrough until material arrives.
    */
    void render (juce::AudioBuffer<float>& output,
                 int startSample,
                 int numSamples,
                 const juce::AudioBuffer<float>* throughInput);

    float getPeakLevel (int channel) const;
    void resetPeaks();

private:
    std::atomic<SampleBufferPtr> buffer;
    std::atomic<bool> playing { false };
    std::atomic<bool> loopEnabled { false };
    std::atomic<int64_t> position { 0 };
    std::atomic<int64_t> loopStart { 0 };
    std::atomic<int64_t> loopEnd { 0 };
    std::atomic<float> gainDecibels { 0.0f };
    std::atomic<float> peakLeft { 0.0f };
    std::atomic<float> peakRight { 0.0f };

    juce::SmoothedValue<float> declick;
    juce::SmoothedValue<float> gain;

    double sampleRate = 48000.0;
    int numChannels = 2;
    int maximumBlockSize = 512;
};

} // namespace acna
