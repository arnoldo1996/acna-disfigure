#pragma once

#include "Core/EngineParameters.h"

#include <array>
#include <atomic>

namespace acna
{

//==============================================================================
/** Modulation matrix.

    LFOs run continuously; envelope, velocity and mod wheel come from the voice
    engine and MIDI. Destinations are applied to a copy of the block parameters,
    so the base parameter values (and host automation) are never overwritten.
*/
class ModMatrix
{
public:
    ModMatrix();

    void prepare (double sampleRate);
    void reset();

    EngineParameters apply (const EngineParameters& base,
                            float blockSeconds,
                            float envelope,
                            float velocity,
                            float modWheel);

    float getLfoValue (int index) const;
    float getRandomValue() const noexcept { return randomValue.load (std::memory_order_relaxed); }

private:
    struct LfoState
    {
        double phase = 0.0;
        float sampleHold = 0.0f;
        juce::uint32 seed = 0x9e3779b9u;
    };

    float advanceLfo (int index, float rate, int shape, float blockSeconds);
    float nextRandom();

    std::array<LfoState, numLfos> lfos;
    std::array<std::atomic<float>, numLfos> lfoValues {};
    std::atomic<float> randomValue { 0.0f };

    juce::uint32 rngState = 0x51ed270bu;
    double randomTimer = 0.0;
    float heldRandom = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModMatrix)
};

} // namespace acna
