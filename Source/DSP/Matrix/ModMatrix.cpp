#include "ModMatrix.h"

#include <cmath>

namespace acna
{

ModMatrix::ModMatrix()
{
    lfos[0].seed = 0x1234567u;
    lfos[1].seed = 0x7654321u;

    for (auto& value : lfoValues)
        value.store (0.0f);
}

void ModMatrix::prepare (double)
{
    reset();
}

void ModMatrix::reset()
{
    for (auto& lfo : lfos)
    {
        lfo.phase = 0.0;
        lfo.sampleHold = 0.0f;
    }

    for (auto& value : lfoValues)
        value.store (0.0f);

    randomValue.store (0.0f);
    rngState = 0x51ed270bu;
    randomTimer = 0.0;
    heldRandom = 0.0f;
}

float ModMatrix::nextRandom()
{
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;

    return (float) ((double) rngState / 4294967296.0) * 2.0f - 1.0f;
}

float ModMatrix::advanceLfo (int index, float rate, int shape, float blockSeconds)
{
    auto& lfo = lfos[(size_t) juce::jlimit (0, numLfos - 1, index)];

    lfo.phase += (double) juce::jlimit (0.01f, 30.0f, rate) * (double) blockSeconds;

    if (lfo.phase >= 1.0)
    {
        lfo.phase -= std::floor (lfo.phase);
        lfo.sampleHold = nextRandom();
    }

    const auto phase = (float) lfo.phase;

    float value = 0.0f;

    switch (juce::jlimit (0, 3, shape))
    {
        case 0: value = std::sin (juce::MathConstants<float>::twoPi * phase); break;
        case 1: value = 4.0f * std::abs (phase - 0.5f) - 1.0f; break;
        case 2: value = phase < 0.5f ? 1.0f : -1.0f; break;
        case 3:
        default: value = lfo.sampleHold; break;
    }

    return value;
}

float ModMatrix::getLfoValue (int index) const
{
    if (! juce::isPositiveAndBelow (index, numLfos))
        return 0.0f;

    return lfoValues[(size_t) index].load (std::memory_order_relaxed);
}

//==============================================================================
EngineParameters ModMatrix::apply (const EngineParameters& base,
                                   float blockSeconds,
                                   float envelope,
                                   float velocity,
                                   float modWheel)
{
    auto result = base;

    for (int i = 0; i < numLfos; ++i)
    {
        const auto value = advanceLfo (i, base.mod.lfoRate[i], base.mod.lfoShape[i], blockSeconds);
        lfoValues[(size_t) i].store (value, std::memory_order_relaxed);
    }

    randomTimer += (double) blockSeconds;

    if (randomTimer >= 0.12)
    {
        randomTimer = std::fmod (randomTimer, 0.12);
        heldRandom = nextRandom();
    }

    randomValue.store (heldRandom, std::memory_order_relaxed);

    for (int slotIndex = 0; slotIndex < numModSlots; ++slotIndex)
    {
        const auto& slot = base.mod.slots[(size_t) slotIndex];

        if (std::abs (slot.depth) < 0.0005f)
            continue;

        float sourceValue = 0.0f;

        switch ((ModSource) juce::jlimit (0, numModSources - 1, slot.source))
        {
            case ModSource::lfo1:     sourceValue = getLfoValue (0); break;
            case ModSource::lfo2:     sourceValue = getLfoValue (1); break;
            case ModSource::envelope: sourceValue = juce::jlimit (0.0f, 1.0f, envelope); break;
            case ModSource::random:   sourceValue = heldRandom; break;
            case ModSource::velocity: sourceValue = juce::jlimit (0.0f, 1.0f, velocity); break;
            case ModSource::modWheel: sourceValue = juce::jlimit (0.0f, 1.0f, modWheel); break;
        }

        const auto amount = sourceValue * juce::jlimit (-1.0f, 1.0f, slot.depth);

        switch ((ModDestination) juce::jlimit (0, numModDestinations - 1, slot.destination))
        {
            case ModDestination::grainPosition:
                result.grain.position = juce::jlimit (0.0f, 1.0f, result.grain.position + amount * 0.5f);
                break;

            case ModDestination::grainDensity:
                result.grain.density = juce::jlimit (0.0f, 240.0f,
                                                    result.grain.density * std::pow (2.0f, amount * 3.0f));
                break;

            case ModDestination::grainPitch:
                result.grain.pitchSemitones = juce::jlimit (-24.0f, 24.0f,
                                                           result.grain.pitchSemitones + amount * 12.0f);
                break;

            case ModDestination::filterCutoff:
                result.matrix.filterCutoff = juce::jlimit (30.0f, 18000.0f,
                                                          result.matrix.filterCutoff * std::pow (2.0f, amount * 4.0f));
                break;

            case ModDestination::spectralGate:
                result.spectral.gateDecibels = juce::jlimit (-90.0f, 0.0f,
                                                            result.spectral.gateDecibels + amount * 45.0f);
                break;

            case ModDestination::spectralShift:
                result.spectral.shiftHertz = juce::jlimit (-6000.0f, 6000.0f,
                                                          result.spectral.shiftHertz + amount * 1500.0f);
                break;

            case ModDestination::delayMix:
                result.matrix.delayMix = juce::jlimit (0.0f, 1.0f, result.matrix.delayMix + amount * 0.6f);
                break;

            case ModDestination::reverbMix:
                result.matrix.reverbMix = juce::jlimit (0.0f, 1.0f, result.matrix.reverbMix + amount * 0.6f);
                break;

            case ModDestination::stereoWidth:
                result.matrix.width = juce::jlimit (0.0f, 2.0f, result.matrix.width + amount * 0.9f);
                break;
        }
    }

    return result;
}

} // namespace acna
