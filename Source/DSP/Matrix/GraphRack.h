#pragma once

#include "Core/AcnaTypes.h"
#include "Core/EngineParameters.h"

#include <juce_dsp/juce_dsp.h>

#include <vector>

namespace acna
{

//==============================================================================
/** Four-node routing graph with per-node source selection and feedback.

    Each node reads the dry input, an earlier node's output in the same block,
    or a later node's output from the previous block (which is how cycles are
    resolved safely). A node can also feed itself from the previous block.
    Levels choose what reaches the master mix.

    The graph replaces the fixed matrix chain when enabled; the same filter,
    drive, delay, reverb, width and compressor parameters drive the nodes that
    select those effects.
*/
class GraphRack
{
public:
    static constexpr int numNodes = 4;

    GraphRack();

    void prepare (double sampleRate, int maximumBlockSize, int numChannels);
    void reset();

    void process (juce::AudioBuffer<float>& buffer,
                  int startSample,
                  int numSamples,
                  const MatrixParameters& matrix,
                  const GraphParameters& graph);

private:
    struct Node
    {
        juce::dsp::StateVariableTPTFilter<float> filter;
        juce::dsp::Reverb reverb;
        juce::dsp::Compressor<float> compressor;
        std::vector<float> delayLeft;
        std::vector<float> delayRight;
        int delayWriteIndex = 0;
        float delayDampingLeft = 0.0f;
        float delayDampingRight = 0.0f;
    };

    void processNode (int index, int numSamples, const MatrixParameters& matrix,
                      const GraphParameters& graph, const juce::AudioBuffer<float>& dry);

    double sampleRate = 48000.0;
    int maxBlockSize = 512;
    int numChannels = 2;
    int delaySize = 0;

    std::array<Node, numNodes> nodes;
    std::array<juce::AudioBuffer<float>, numNodes> nodeOutputs;
    std::array<juce::AudioBuffer<float>, numNodes> previousOutputs;
    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> inputScratch;
    juce::dsp::Limiter<float> limiter;
    std::vector<float> mixBuffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GraphRack)
};

} // namespace acna
