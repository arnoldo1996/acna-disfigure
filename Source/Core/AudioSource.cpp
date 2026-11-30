#include "AudioSource.h"

namespace acna
{

std::shared_ptr<AudioSource> AudioSource::fromBuffer (const juce::String& sourceName,
                                                      juce::AudioBuffer<float> samples,
                                                      double sampleRate,
                                                      juce::File sourceFile)
{
    auto buffer = std::make_shared<SampleBuffer> (std::move (samples), sampleRate);
    return std::make_shared<AudioSource> (sourceName, std::move (buffer), std::move (sourceFile));
}

//==============================================================================
SourceManager::SourceManager()
{
    formats.registerBasicFormats(); // WAV, AIFF, FLAC, Ogg
}

juce::StringArray SourceManager::getSupportedExtensions()
{
    juce::StringArray extensions;
    extensions.addArray ({ "wav", "aif", "aiff", "aifc", "flac", "ogg", "mp3" });
    return extensions;
}

AudioSourcePtr SourceManager::loadFromFile (const juce::File& file, juce::String& errorMessage)
{
    errorMessage.clear();

    if (! file.existsAsFile())
    {
        errorMessage = "File not found: " + file.getFullPathName();
        return nullptr;
    }

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
    {
        errorMessage = "Unsupported or unreadable audio file: " + file.getFileName();
        return nullptr;
    }

    if (reader->lengthInSamples <= 0 || reader->numChannels == 0)
    {
        errorMessage = "The audio file is empty: " + file.getFileName();
        return nullptr;
    }

    // 32-bit float reads keep the master copy unclipped and lossless.
    const int numChannels = juce::jlimit (1, 2, (int) reader->numChannels);
    const auto numSamples = (int) juce::jmin ((juce::int64) std::numeric_limits<int>::max(),
                                             reader->lengthInSamples);

    juce::AudioBuffer<float> samples (numChannels, numSamples);

    if (! reader->read (&samples, 0, numSamples, 0, true, numChannels > 1))
    {
        errorMessage = "Failed while reading audio data from " + file.getFileName();
        return nullptr;
    }

    auto source = AudioSource::fromBuffer (file.getFileNameWithoutExtension(),
                                           std::move (samples),
                                           reader->sampleRate,
                                           file);

    return source;
}

AudioSourcePtr SourceManager::decodeFromMemory (const juce::String& sourceName,
                                                const void* data,
                                                size_t numBytes,
                                                double fallbackSampleRate,
                                                juce::String& errorMessage)
{
    errorMessage.clear();

    if (data == nullptr || numBytes == 0)
    {
        errorMessage = "Embedded session audio is empty.";
        return nullptr;
    }

    auto stream = std::make_unique<juce::MemoryInputStream> (data, numBytes, false);

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::move (stream)));

    if (reader == nullptr)
    {
        errorMessage = "Embedded session audio could not be decoded.";
        return nullptr;
    }

    const int numChannels = juce::jlimit (1, 2, (int) reader->numChannels);
    const auto numSamples = (int) juce::jmin ((juce::int64) std::numeric_limits<int>::max(),
                                             reader->lengthInSamples);

    juce::AudioBuffer<float> samples (numChannels, juce::jmax (0, numSamples));

    if (numSamples > 0 && ! reader->read (&samples, 0, numSamples, 0, true, numChannels > 1))
    {
        errorMessage = "Embedded session audio could not be read.";
        return nullptr;
    }

    const double rate = reader->sampleRate > 0.0 ? reader->sampleRate : fallbackSampleRate;

    return AudioSource::fromBuffer (sourceName, std::move (samples), rate);
}

bool SourceManager::encodeToFlac (const juce::AudioBuffer<float>& buffer,
                                  double sampleRate,
                                  juce::MemoryBlock& destination,
                                  juce::String& errorMessage)
{
    errorMessage.clear();
    destination.reset();

    if (buffer.getNumChannels() <= 0 || buffer.getNumSamples() <= 0)
    {
        errorMessage = "There is no audio to store.";
        return false;
    }

    juce::FlacAudioFormat format;

    // FLAC stores integers, so choose 24-bit when the material is 24-bit or
    // quieter, otherwise fall back to 16-bit to keep session state compact.
    int peakBits = 16;
    const float peak = buffer.getMagnitude (0, buffer.getNumSamples());

    if (peak > 0.0f)
    {
        const auto peakDb = gainToDecibels (peak);

        if (peakDb < -1.0f)
            peakBits = 24;
    }

    auto memoryStream = std::make_unique<juce::MemoryOutputStream> (destination, false);

    std::unique_ptr<juce::AudioFormatWriter> writer (
        format.createWriterFor (memoryStream.get(),
                                sampleRate,
                                (unsigned int) buffer.getNumChannels(),
                                peakBits,
                                {},
                                0));

    if (writer == nullptr)
    {
        errorMessage = "FLAC encoder unavailable.";
        return false;
    }

    memoryStream.release(); // the writer owns the stream now

    const bool written = writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    writer.reset(); // flush

    if (! written)
    {
        errorMessage = "Failed to encode session audio.";
        destination.reset();
        return false;
    }

    return true;
}

} // namespace acna
