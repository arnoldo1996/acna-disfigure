#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cstdint>
#include <memory>

namespace acna
{

//==============================================================================
/** The five engines that make up ACNA DISFIGURE. They are processing domains,
    not fixed stages in a chain, so the id is used for both the tab strip and
    the routing graph.
*/
enum class EngineId
{
    waveform = 0,
    stretch,
    granular,
    spectral,
    matrix,
    numEngines
};

inline const char* engineName (EngineId engine) noexcept
{
    switch (engine)
    {
        case EngineId::waveform: return "WAVEFORM";
        case EngineId::stretch:  return "STRETCH";
        case EngineId::granular: return "GRAIN";
        case EngineId::spectral: return "SPECTRAL";
        case EngineId::matrix:   return "MATRIX";
        case EngineId::numEngines:
        default:                 return "?";
    }
}

/** Two-digit engine index used by the interface (01 .. 05). */
inline juce::String engineIndex (EngineId engine)
{
    return juce::String ((int) engine + 1).paddedLeft ('0', 2);
}

//==============================================================================
/** An immutable block of audio plus the rate it was captured at.

    Everything downstream (editing, stretch, granular, spectral, playback) works
    on shared, immutable SampleBuffers. A destructive edit never mutates the
    source: it produces a new buffer and the old one stays alive for undo and
    for any engine still reading it.
*/
struct SampleBuffer
{
    SampleBuffer() = default;

    SampleBuffer (juce::AudioBuffer<float> samples, double rate)
        : audio (std::move (samples)), sampleRate (rate)
    {
    }

    juce::AudioBuffer<float> audio;
    double sampleRate = 48000.0;

    int getNumChannels() const noexcept { return audio.getNumChannels(); }
    int64_t getNumSamples() const noexcept { return (int64_t) audio.getNumSamples(); }
    double getLengthSeconds() const noexcept
    {
        return sampleRate > 0.0 ? (double) audio.getNumSamples() / sampleRate : 0.0;
    }

    bool isEmpty() const noexcept { return audio.getNumSamples() == 0; }
};

using SampleBufferPtr = std::shared_ptr<const SampleBuffer>;

//==============================================================================
/** A sample-accurate selection. [start, end) in frames. */
struct TimeSelection
{
    int64_t start = 0;
    int64_t end = 0;

    int64_t length() const noexcept { return end > start ? end - start : 0; }
    bool isEmpty() const noexcept { return end <= start; }
    bool contains (int64_t sample) const noexcept { return sample >= start && sample < end; }

    TimeSelection clampedTo (int64_t totalLength) const noexcept
    {
        TimeSelection result;
        result.start = juce::jlimit ((int64_t) 0, totalLength, start);
        result.end = juce::jlimit (result.start, totalLength, end);
        return result;
    }

    bool operator== (const TimeSelection& other) const noexcept
    {
        return start == other.start && end == other.end;
    }

    bool operator!= (const TimeSelection& other) const noexcept { return ! operator== (other); }
};

//==============================================================================
/** A time-frequency rectangle painted on the spectrogram. */
struct SpectralSelection
{
    int64_t start = 0;
    int64_t end = 0;
    float lowHz = 40.0f;
    float highHz = 18000.0f;
    bool active = false;

    int64_t length() const noexcept { return end > start ? end - start : 0; }

    bool isValid() const noexcept
    {
        return active && length() > 0 && highHz > lowHz && lowHz >= 0.0f;
    }
};

//==============================================================================
inline juce::String formatTimecode (double seconds, bool includeMilliseconds = true)
{
    const bool negative = seconds < 0.0;
    seconds = std::abs (seconds);

    const auto totalMillis = (juce::int64) std::llround (seconds * 1000.0);
    const auto hours = totalMillis / 3600000;
    const auto minutes = (totalMillis / 60000) % 60;
    const auto secs = (totalMillis / 1000) % 60;
    const auto millis = totalMillis % 1000;

    juce::String text;

    if (hours > 0)
        text << juce::String (hours).paddedLeft ('0', 2) << ':';

    text << juce::String (minutes).paddedLeft ('0', 2) << ':'
         << juce::String (secs).paddedLeft ('0', 2);

    if (includeMilliseconds)
        text << '.' << juce::String (millis).paddedLeft ('0', 3);

    return negative ? "-" + text : text;
}

inline juce::String formatSampleCount (int64_t samples)
{
    return juce::String (samples) + " smp";
}

//==============================================================================
/** Linear gain helper shared by the editor, the engines and the tests. */
inline float decibelsToGain (float decibels) noexcept
{
    return decibels <= -100.0f ? 0.0f : std::pow (10.0f, decibels * 0.05f);
}

inline float gainToDecibels (float gain) noexcept
{
    return gain <= 0.0000001f ? -100.0f : 20.0f * std::log10 (gain);
}

} // namespace acna
