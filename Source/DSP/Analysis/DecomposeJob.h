#pragma once

#include "SpectralDecomposer.h"

#include <juce_core/juce_core.h>

namespace acna
{

//==============================================================================
/** Background worker for harmonic / noise / transient decomposition. */
class DecomposeJob final : public juce::Thread
{
public:
    DecomposeJob (juce::AudioBuffer<float> inputSamples, double sourceSampleRate);

    ~DecomposeJob() override;

    void run() override;

    float getProgress() const noexcept { return progress.load (std::memory_order_relaxed); }
    void requestCancel() { cancelRequested.store (true); }
    bool isFinished() const noexcept { return finished.load (std::memory_order_acquire); }

    bool wasSuccessful() const;
    juce::String getErrorMessage() const;

    /** Copies the three layers out under the result lock. */
    void takeLayers (juce::AudioBuffer<float>& harmonic,
                     juce::AudioBuffer<float>& noise,
                     juce::AudioBuffer<float>& transients);

private:
    juce::AudioBuffer<float> input;
    double sampleRate = 48000.0;

    mutable juce::CriticalSection resultLock;
    juce::AudioBuffer<float> harmonicBuffer;
    juce::AudioBuffer<float> noiseBuffer;
    juce::AudioBuffer<float> transientBuffer;
    juce::String errorMessage;
    bool succeeded = false;

    std::atomic<float> progress { 0.0f };
    std::atomic<bool> cancelRequested { false };
    std::atomic<bool> finished { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DecomposeJob)
};

} // namespace acna
