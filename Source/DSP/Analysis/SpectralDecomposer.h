#pragma once

#include "Core/AcnaTypes.h"

#include <atomic>

namespace acna
{

//==============================================================================
/** The three components the recombination engine works with. */
struct LayerSet
{
    SampleBufferPtr harmonic;
    SampleBufferPtr noise;
    SampleBufferPtr transient;

    bool isValid() const noexcept
    {
        return harmonic != nullptr && noise != nullptr && transient != nullptr;
    }

    int64_t getLength() const noexcept
    {
        return isValid() ? harmonic->getNumSamples() : 0;
    }
};

//==============================================================================
/** Harmonic / noise / transient decomposition.

    Harmonic content is estimated per bin with a median filter across time (the
    classic sustained-partial estimator). What remains is residual energy; a
    spectral-flux envelope splits that residual into transients and noise. The
    three layers sum back to the input.

    This runs offline, on a worker thread.
*/
class SpectralDecomposer
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int hopSize = fftSize / 4;
    static constexpr int numBins = fftSize / 2 + 1;
    static constexpr int medianFrames = 15;

    static bool decompose (const juce::AudioBuffer<float>& input,
                           double sampleRate,
                           juce::AudioBuffer<float>& harmonic,
                           juce::AudioBuffer<float>& noise,
                           juce::AudioBuffer<float>& transients,
                           std::atomic<float>* progress = nullptr,
                           const std::atomic<bool>* cancelFlag = nullptr);
};

} // namespace acna
