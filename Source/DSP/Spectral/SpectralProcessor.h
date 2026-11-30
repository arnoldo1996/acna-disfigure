#pragma once

#include "Core/AcnaTypes.h"
#include "Core/EngineParameters.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <vector>

namespace acna
{

//==============================================================================
/** Streaming spectral transformation stage.

    Phase-vocoder style STFT with four-times overlap, giving freeze, gating,
    frequency shifting, harmonic emphasis, time smearing and tilt. The stage is
    always running so latency stays constant regardless of the mix setting; the
    dry path is delayed by the same amount and the stage reports its latency to
    the host.
*/
class SpectralProcessor
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int hopSize = fftSize / 4;
    static constexpr int numBins = fftSize / 2 + 1;

    SpectralProcessor();

    void prepare (double sampleRate, int maximumBlockSize, int numChannels);
    void reset();

    void process (juce::AudioBuffer<float>& buffer,
                  int startSample,
                  int numSamples,
                  const SpectralParameters& parameters);

    int getLatencySamples() const noexcept { return fftSize; }
    float getFrozenEnergy() const noexcept { return frozenEnergy.load (std::memory_order_relaxed); }

private:
    struct ChannelState
    {
        std::vector<float> history;      // circular analysis history
        std::vector<float> overlap;      // circular output accumulator
        std::vector<float> dryDelay;     // dry signal delay for latency alignment
        std::vector<float> frozenMagnitude;
        std::vector<float> frozenPhase;
        std::vector<float> previousMagnitude;
        std::vector<juce::uint8> peakMask;
        std::vector<float> spectrum;     // 2 * fftSize working buffer
        int historyIndex = 0;
        int overlapIndex = 0;
        int dryIndex = 0;
        int samplesToHop = hopSize;
    };

    void processFrame (ChannelState& state, const SpectralParameters& parameters);

    double sampleRate = 48000.0;
    int numChannels = 2;

    std::vector<ChannelState> channels;
    std::vector<float> window;
    std::vector<float> binFrequency;
    std::vector<float> shiftScratch;
    std::unique_ptr<juce::dsp::FFT> fft;

    std::atomic<float> frozenEnergy { 0.0f };
    bool wasFrozen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralProcessor)
};

} // namespace acna
