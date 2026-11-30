#pragma once

#include "Core/AcnaTypes.h"
#include "Core/EngineParameters.h"

#include <juce_dsp/juce_dsp.h>

#include <vector>

namespace acna
{

//==============================================================================
/** The matrix: a curated processing rack with serial and parallel routing.

    filter -> drive -> chorus -> delay -> reverb -> width -> compressor -> limiter

    The rack is deliberately a fixed, compiled chain rather than a dynamically
    mutated graph: the audio thread never allocates, and routing edits can be
    added later as immutable snapshots on top of the same nodes.
*/
class EffectsRack
{
public:
    EffectsRack();

    void prepare (double sampleRate, int maximumBlockSize, int numChannels);
    void reset();

    void process (juce::AudioBuffer<float>& buffer,
                  int startSample,
                  int numSamples,
                  const MatrixParameters& parameters);

private:
    void processDelay (juce::AudioBuffer<float>& buffer, int startSample, int numSamples,
                       const MatrixParameters& parameters);
    void processWidth (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, float width);

    double sampleRate = 48000.0;
    int maxBlockSize = 512;
    int numChannels = 2;

    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Reverb reverb;
    juce::dsp::Compressor<float> compressor;
    juce::dsp::Limiter<float> limiter;

    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> wetBuffer;
    juce::AudioBuffer<float> reverbBuffer;

    std::vector<float> delayLeft;
    std::vector<float> delayRight;
    int delayWriteIndex = 0;
    int delaySize = 0;
    float delayDampingLeft = 0.0f;
    float delayDampingRight = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsRack)
};

} // namespace acna
