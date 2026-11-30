#pragma once

#include "Core/AcnaTypes.h"

namespace acna
{

//==============================================================================
enum class SpectralOperation
{
    isolate = 0,   // keep only the painted band
    remove,        // remove the painted band
    attenuate      // attenuate the painted band by gainDecibels
};

//==============================================================================
/** Offline time-frequency editing.

    Applies a frequency mask to the frames that overlap a spectral selection and
    adds the resulting difference back to the buffer. Audio outside the
    selection is untouched sample-for-sample, and the edit is linear, so it can
    be undone like any other destructive operation.
*/
class SpectralRegionEditor
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int hopSize = fftSize / 4;
    static constexpr int numBins = fftSize / 2 + 1;

    static bool apply (juce::AudioBuffer<float>& buffer,
                       double sampleRate,
                       const SpectralSelection& selection,
                       SpectralOperation operation,
                       float gainDecibels = -12.0f);

private:
    JUCE_DECLARE_NON_COPYABLE (SpectralRegionEditor)
};

} // namespace acna
