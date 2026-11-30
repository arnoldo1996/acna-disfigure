#pragma once

#include "StretchEngine.h"

#include <juce_core/juce_core.h>

namespace acna
{

//==============================================================================
/** Background render worker for the offline stretch path.

    The audio thread never touches this: the job owns a private copy of the
    selection, renders into its own buffer and publishes the result when the
    message thread polls it. Cancellation is cooperative.
*/
class StretchRenderJob final : public juce::Thread
{
public:
    StretchRenderJob (juce::AudioBuffer<float> inputSamples,
                      double sourceSampleRate,
                      StretchSettings stretchSettings);

    ~StretchRenderJob() override;

    void run() override;

    float getProgress() const noexcept { return progress.load (std::memory_order_relaxed); }
    void requestCancel();

    bool isFinished() const noexcept { return finished.load (std::memory_order_acquire); }

    bool wasSuccessful() const;
    juce::String getErrorMessage() const;
    juce::AudioBuffer<float> takeResult();
    double getSampleRate() const noexcept { return sampleRate; }

private:
    juce::AudioBuffer<float> input;
    double sampleRate = 48000.0;
    StretchSettings settings;

    mutable juce::CriticalSection resultLock;
    juce::AudioBuffer<float> result;
    juce::String errorMessage;
    bool succeeded = false;

    std::atomic<float> progress { 0.0f };
    std::atomic<bool> cancelRequested { false };
    std::atomic<bool> finished { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StretchRenderJob)
};

} // namespace acna
