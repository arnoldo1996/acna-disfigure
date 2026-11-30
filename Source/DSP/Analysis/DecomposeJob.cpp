#include "DecomposeJob.h"

namespace acna
{

DecomposeJob::DecomposeJob (juce::AudioBuffer<float> inputSamples, double sourceSampleRate)
    : juce::Thread ("ACNA decompose"),
      input (std::move (inputSamples)),
      sampleRate (sourceSampleRate)
{
}

DecomposeJob::~DecomposeJob()
{
    requestCancel();
    stopThread (8000);
}

void DecomposeJob::run()
{
    juce::AudioBuffer<float> harmonic;
    juce::AudioBuffer<float> noise;
    juce::AudioBuffer<float> transients;

    const auto ok = SpectralDecomposer::decompose (input, sampleRate,
                                                    harmonic, noise, transients,
                                                    &progress, &cancelRequested);

    if (threadShouldExit())
        return;

    {
        const juce::ScopedLock lock (resultLock);
        succeeded = ok;

        if (ok)
        {
            harmonicBuffer = std::move (harmonic);
            noiseBuffer = std::move (noise);
            transientBuffer = std::move (transients);
        }
        else
        {
            errorMessage = cancelRequested.load() ? "Decomposition cancelled."
                                                  : "Decomposition failed (source too short).";
        }
    }

    finished.store (true, std::memory_order_release);
}

bool DecomposeJob::wasSuccessful() const
{
    const juce::ScopedLock lock (resultLock);
    return succeeded;
}

juce::String DecomposeJob::getErrorMessage() const
{
    const juce::ScopedLock lock (resultLock);
    return errorMessage;
}

void DecomposeJob::takeLayers (juce::AudioBuffer<float>& harmonic,
                               juce::AudioBuffer<float>& noise,
                               juce::AudioBuffer<float>& transients)
{
    const juce::ScopedLock lock (resultLock);
    harmonic = harmonicBuffer;
    noise = noiseBuffer;
    transients = transientBuffer;
}

} // namespace acna
