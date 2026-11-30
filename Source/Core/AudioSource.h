#pragma once

#include "AcnaTypes.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <limits>

namespace acna
{

//==============================================================================
/** The immutable master copy of a recording.

    The source never changes for the lifetime of a session. Edits happen on a
    WorkingCopy derived from it, so the original can always be restored and any
    engine can still read it while a render is in flight.
*/
class AudioSource
{
public:
    AudioSource (juce::String sourceName,
                 SampleBufferPtr originalSamples,
                 juce::File sourceFile = {})
        : name (std::move (sourceName)),
          original (std::move (originalSamples)),
          file (std::move (sourceFile))
    {
    }

    const juce::String& getName() const noexcept { return name; }
    const juce::File& getFile() const noexcept { return file; }
    const SampleBufferPtr& getOriginal() const noexcept { return original; }

    double getSampleRate() const noexcept { return original != nullptr ? original->sampleRate : 48000.0; }
    int getNumChannels() const noexcept { return original != nullptr ? original->getNumChannels() : 0; }
    int64_t getNumSamples() const noexcept { return original != nullptr ? original->getNumSamples() : 0; }
    double getLengthSeconds() const noexcept { return original != nullptr ? original->getLengthSeconds() : 0.0; }
    bool isEmpty() const noexcept { return original == nullptr || original->isEmpty(); }

    static std::shared_ptr<AudioSource> fromBuffer (const juce::String& sourceName,
                                                    juce::AudioBuffer<float> samples,
                                                    double sampleRate,
                                                    juce::File sourceFile = {});

private:
    juce::String name;
    SampleBufferPtr original;
    juce::File file;
};

using AudioSourcePtr = std::shared_ptr<const AudioSource>;

//==============================================================================
/** Import and decode entry point.

    Kept separate from AudioSource so the format layer stays on the message /
    background thread and never leaks into the audio callback.
*/
class SourceManager
{
public:
    SourceManager();

    AudioSourcePtr loadFromFile (const juce::File& file, juce::String& errorMessage);

    /** Decodes an in-memory audio blob (used to restore embedded session audio). */
    AudioSourcePtr decodeFromMemory (const juce::String& sourceName,
                                     const void* data,
                                     size_t numBytes,
                                     double fallbackSampleRate,
                                     juce::String& errorMessage);

    /** Encodes a buffer to a compressed, portable FLAC blob for session state. */
    static bool encodeToFlac (const juce::AudioBuffer<float>& buffer,
                              double sampleRate,
                              juce::MemoryBlock& destination,
                              juce::String& errorMessage);

    static juce::StringArray getSupportedExtensions();

    juce::AudioFormatManager& getFormatManager() noexcept { return formats; }

private:
    juce::AudioFormatManager formats;
};

} // namespace acna
