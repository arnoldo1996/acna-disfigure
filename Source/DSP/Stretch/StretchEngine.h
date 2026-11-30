#pragma once

#include "Core/AcnaTypes.h"

#include <atomic>

namespace acna
{

//==============================================================================
/** Product-level stretch parameters.

    These are the controls the instrument exposes. They do not all map onto a
    single classic PaulStretch call: pitch is a second stage (resampling after
    the spectral render) and stereo spread controls how the phase randomiser is
    shared between channels.
*/
struct StretchSettings
{
    float stretchRatio = 8.0f;       // 1x .. 1000x
    int fftSize = 4096;              // 1024 .. 32768, power of two
    float tonality = 0.6f;           // 0 = pure phase randomisation, 1 = original phase
    float pitchSemitones = 0.0f;     // -24 .. +24, applied by resampling the render
    float stereoSpread = 0.5f;       // 0 = coherent L/R, 1 = independent phase
    int randomSeed = 0x5eed1e;
    double maximumOutputSeconds = 300.0;

    void sanitise();
    int getFftOrder() const noexcept;
    double getPitchRatio() const noexcept;
};

//==============================================================================
/** Extreme time-stretching engine (offline render path).

    This is an independent implementation of the phase-randomising overlap-add
    method popularised by PaulStretch. It deliberately does not link or copy the
    GPL-2.0 libpaulstretch: the algorithm is described in the published work and
    the implementation here is written for ACNA so the product can ship under a
    commercial licence.

    The renderer is deterministic for a given seed, reports progress, and can be
    cancelled. It runs on the rendering worker, never on the audio thread.
*/
class StretchEngine
{
public:
    static int64_t expectedOutputLength (int64_t inputLength, const StretchSettings& settings) noexcept;

    /** Renders `input` into `output`. Returns false on failure or cancellation,
        with a human-readable reason in `errorMessage` when supplied.
    */
    static bool render (const juce::AudioBuffer<float>& input,
                        double sampleRate,
                        const StretchSettings& settings,
                        juce::AudioBuffer<float>& output,
                        std::atomic<float>* progress = nullptr,
                        const std::atomic<bool>* cancelFlag = nullptr,
                        juce::String* errorMessage = nullptr);
};

} // namespace acna
