#include "StretchRenderJob.h"

namespace acna
{

StretchRenderJob::StretchRenderJob (juce::AudioBuffer<float> inputSamples,
                                    double sourceSampleRate,
                                    StretchSettings stretchSettings)
    : juce::Thread ("ACNA stretch render"),
      input (std::move (inputSamples)),
      sampleRate (sourceSampleRate),
      settings (stretchSettings)
{
}

StretchRenderJob::~StretchRenderJob()
{
    requestCancel();
    stopThread (8000);
}

void StretchRenderJob::run()
{
    juce::AudioBuffer<float> rendered;
    juce::String error;

    const auto ok = StretchEngine::render (input, sampleRate, settings, rendered,
                                           &progress, &cancelRequested, &error);

    if (threadShouldExit())
        return;

    {
        const juce::ScopedLock lock (resultLock);
        succeeded = ok;
        errorMessage = error;

        if (ok)
            result = std::move (rendered);
    }

    finished.store (true, std::memory_order_release);
}

void StretchRenderJob::requestCancel()
{
    cancelRequested.store (true);
}

bool StretchRenderJob::wasSuccessful() const
{
    const juce::ScopedLock lock (resultLock);
    return succeeded;
}

juce::String StretchRenderJob::getErrorMessage() const
{
    const juce::ScopedLock lock (resultLock);
    return errorMessage;
}

juce::AudioBuffer<float> StretchRenderJob::takeResult()
{
    const juce::ScopedLock lock (resultLock);
    return result;
}

} // namespace acna
