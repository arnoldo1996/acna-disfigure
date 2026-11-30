#pragma once

#include "Core/AcnaTypes.h"

#include <vector>

namespace acna
{

//==============================================================================
/** A coarse, log-frequency magnitude picture of a buffer.

    This is not a full spectrogram editor (that arrives with the Spectral
    engine); it is the data behind the spectral ribbon drawn under the waveform,
    and the same structure can later be reused for the interactive view.

    values are normalised 0..1, indexed [band * columns + column], band 0 =
    lowest frequency.
*/
struct SpectralImage
{
    int columns = 0;
    int bands = 0;
    double lowFrequency = 40.0;
    double highFrequency = 18000.0;
    std::vector<float> values;

    bool isEmpty() const noexcept { return columns <= 0 || bands <= 0 || values.empty(); }

    float get (int column, int band) const noexcept
    {
        if (column < 0 || column >= columns || band < 0 || band >= bands)
            return 0.0f;

        return values[(size_t) band * (size_t) columns + (size_t) column];
    }

    size_t getMemoryUsage() const noexcept { return values.size() * sizeof (float); }
};

//==============================================================================
class SpectralAnalysis
{
public:
    static SpectralImage analyse (const juce::AudioBuffer<float>& buffer,
                                  double sampleRate,
                                  int columns,
                                  double lowFrequency = 40.0,
                                  double highFrequency = 18000.0);
};

} // namespace acna
