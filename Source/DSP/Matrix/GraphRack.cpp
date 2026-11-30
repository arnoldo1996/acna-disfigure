#include "GraphRack.h"

#include <cmath>

namespace acna
{

GraphRack::GraphRack() = default;

void GraphRack::prepare (double newSampleRate, int maximumBlockSize, int channels)
{
    sampleRate = juce::jmax (1000.0, newSampleRate);
    maxBlockSize = juce::jmax (1, maximumBlockSize);
    numChannels = juce::jlimit (1, 2, channels);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) maxBlockSize;
    spec.numChannels = (juce::uint32) numChannels;

    delaySize = (int) std::ceil (sampleRate * 2.0) + 4;

    for (auto& node : nodes)
    {
        node.filter.prepare (spec);
        node.reverb.prepare (spec);
        node.compressor.prepare (spec);
        node.delayLeft.assign ((size_t) delaySize, 0.0f);
        node.delayRight.assign ((size_t) delaySize, 0.0f);
        node.delayWriteIndex = 0;
        node.delayDampingLeft = 0.0f;
        node.delayDampingRight = 0.0f;
    }

    for (auto& output : nodeOutputs)
        output.setSize (numChannels, maxBlockSize);

    for (auto& output : previousOutputs)
    {
        output.setSize (numChannels, maxBlockSize);
        output.clear();
    }

    dryBuffer.setSize (numChannels, maxBlockSize);
    inputScratch.setSize (numChannels, maxBlockSize);
    mixBuffer.assign ((size_t) maxBlockSize, 0.0f);

    limiter.prepare (spec);
    reset();
}

void GraphRack::reset()
{
    for (auto& node : nodes)
    {
        node.filter.reset();
        node.reverb.reset();
        node.compressor.reset();

        std::fill (node.delayLeft.begin(), node.delayLeft.end(), 0.0f);
        std::fill (node.delayRight.begin(), node.delayRight.end(), 0.0f);
        node.delayWriteIndex = 0;
        node.delayDampingLeft = 0.0f;
        node.delayDampingRight = 0.0f;
    }

    for (auto& output : nodeOutputs)
        output.clear();

    for (auto& output : previousOutputs)
        output.clear();

    limiter.reset();
}

//==============================================================================
void GraphRack::processNode (int index, int numSamples, const MatrixParameters& matrix,
                             const GraphParameters& graph, const juce::AudioBuffer<float>& dry)
{
    auto& node = nodes[(size_t) index];
    auto& output = nodeOutputs[(size_t) index];

    const auto& parameters = graph.nodes[index];
    const auto sourceIndex = juce::jlimit (0, numNodes, parameters.source);

    const auto* sourceBuffer = &dry;
    const bool usesPreviousBlock = sourceIndex > 0 && (sourceIndex - 1) >= index;

    if (sourceIndex > 0)
        sourceBuffer = usesPreviousBlock ? &previousOutputs[(size_t) (sourceIndex - 1)]
                                         : &nodeOutputs[(size_t) (sourceIndex - 1)];

    const auto inputGain = juce::jlimit (0.0f, 2.0f, parameters.inputGain);
    const auto feedback = juce::jlimit (0.0f, 0.85f, parameters.feedback);

    // Sum the sources into the node input, using the previous block for cycles.
    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* destination = output.getWritePointer (channel);
        const auto* input = dry.getReadPointer (channel);
        const auto* source = sourceBuffer->getReadPointer (juce::jmin (channel, sourceBuffer->getNumChannels() - 1));
        const auto* feedbackBuffer = previousOutputs[(size_t) index].getReadPointer (channel);

        for (int i = 0; i < numSamples; ++i)
        {
            const auto value = input[i] * inputGain
                             + source[i]
                             + feedbackBuffer[i] * feedback;

            destination[i] = juce::jlimit (-4.0f, 4.0f, value);
        }
    }

    juce::dsp::AudioBlock<float> block (output);
    auto subBlock = block.getSubBlock (0, (size_t) numSamples);
    juce::dsp::ProcessContextReplacing<float> context (subBlock);

    switch ((GraphEffect) juce::jlimit (0, 6, parameters.effect))
    {
        case GraphEffect::filter:
            node.filter.setType (matrix.filterMode == 1 ? juce::dsp::StateVariableTPTFilterType::highpass
                                   : matrix.filterMode == 2 ? juce::dsp::StateVariableTPTFilterType::bandpass
                                                            : juce::dsp::StateVariableTPTFilterType::lowpass);
            node.filter.setCutoffFrequency (juce::jlimit (20.0f, (float) (sampleRate * 0.45),
                                                          matrix.filterCutoff));
            node.filter.setResonance (0.7f + juce::jlimit (0.0f, 1.0f, matrix.filterResonance) * 6.0f);
            node.filter.process (context);
            break;

        case GraphEffect::drive:
        {
            const auto gain = decibelsToGain (juce::jlimit (0.0f, 24.0f, matrix.driveDecibels));
            const auto compensation = 1.0f / std::tanh (juce::jmax (1.0f, gain));

            for (int channel = 0; channel < numChannels; ++channel)
            {
                auto* data = output.getWritePointer (channel);

                for (int i = 0; i < numSamples; ++i)
                    data[i] = std::tanh (data[i] * gain) * compensation;
            }

            break;
        }

        case GraphEffect::delay:
        {
            const auto feedbackAmount = juce::jlimit (0.0f, 0.9f, matrix.delayFeedback);
            const auto mix = juce::jlimit (0.0f, 1.0f, matrix.delayMix);
            const auto delaySamples = juce::jlimit (1.0, (double) delaySize - 4.0,
                                                    juce::jmax (0.005, (double) matrix.delaySeconds) * sampleRate);

            auto* left = output.getWritePointer (0);
            auto* right = output.getWritePointer (juce::jmin (1, numChannels - 1));

            for (int i = 0; i < numSamples; ++i)
            {
                auto readPosition = (double) node.delayWriteIndex - delaySamples;

                while (readPosition < 0.0)
                    readPosition += (double) delaySize;

                const auto index0 = (int) readPosition;
                const auto index1 = (index0 + 1) % delaySize;
                const auto fraction = (float) (readPosition - (double) index0);

                const auto delayedLeft = node.delayLeft[(size_t) index0]
                                       + (node.delayLeft[(size_t) index1] - node.delayLeft[(size_t) index0]) * fraction;
                const auto delayedRight = node.delayRight[(size_t) index0]
                                        + (node.delayRight[(size_t) index1] - node.delayRight[(size_t) index0]) * fraction;

                node.delayDampingLeft += 0.32f * (delayedLeft - node.delayDampingLeft);
                node.delayDampingRight += 0.32f * (delayedRight - node.delayDampingRight);

                const auto inputLeft = left[i];
                const auto inputRight = right[i];

                node.delayLeft[(size_t) node.delayWriteIndex] = inputLeft + node.delayDampingLeft * feedbackAmount;
                node.delayRight[(size_t) node.delayWriteIndex] = inputRight + node.delayDampingRight * feedbackAmount;

                left[i] = inputLeft + delayedLeft * mix;
                right[i] = inputRight + delayedRight * mix;

                node.delayWriteIndex = (node.delayWriteIndex + 1) % delaySize;
            }

            break;
        }

        case GraphEffect::reverb:
        {
            juce::Reverb::Parameters reverbParameters;
            reverbParameters.roomSize = juce::jlimit (0.0f, 1.0f, matrix.reverbSize);
            reverbParameters.damping = 0.55f;
            reverbParameters.wetLevel = juce::jlimit (0.0f, 1.0f, matrix.reverbMix);
            reverbParameters.dryLevel = 1.0f;
            reverbParameters.width = 1.0f;
            reverbParameters.freezeMode = 0.0f;
            node.reverb.setParameters (reverbParameters);
            node.reverb.process (context);
            break;
        }

        case GraphEffect::width:
        {
            if (numChannels > 1)
            {
                auto* left = output.getWritePointer (0);
                auto* right = output.getWritePointer (1);
                const auto width = juce::jlimit (0.0f, 2.0f, matrix.width);

                for (int i = 0; i < numSamples; ++i)
                {
                    const auto mid = 0.5f * (left[i] + right[i]);
                    const auto side = 0.5f * (left[i] - right[i]) * width;
                    left[i] = mid + side;
                    right[i] = mid - side;
                }
            }

            break;
        }

        case GraphEffect::compressor:
        {
            const auto amount = juce::jlimit (0.0f, 1.0f, matrix.compression);

            if (amount > 0.01f)
            {
                node.compressor.setThreshold (-6.0f - 24.0f * amount);
                node.compressor.setRatio (1.5f + 7.0f * amount);
                node.compressor.setAttack (8.0f);
                node.compressor.setRelease (180.0f);
                node.compressor.process (context);
            }

            break;
        }

        case GraphEffect::bypass:
        default:
            break;
    }
}

//==============================================================================
void GraphRack::process (juce::AudioBuffer<float>& buffer,
                         int startSample,
                         int numSamples,
                         const MatrixParameters& matrix,
                         const GraphParameters& graph)
{
    if (numSamples <= 0 || numSamples > maxBlockSize)
        return;

    const auto channels = juce::jmin (numChannels, buffer.getNumChannels());

    for (int channel = 0; channel < channels; ++channel)
    {
        dryBuffer.copyFrom (channel, 0, buffer, channel, startSample, numSamples);
        buffer.clear (channel, startSample, numSamples);
    }

    for (int nodeIndex = 0; nodeIndex < numNodes; ++nodeIndex)
        processNode (nodeIndex, numSamples, matrix, graph, dryBuffer);

    // Master mix: dry plus every node at its level, then the limiter.
    for (int channel = 0; channel < channels; ++channel)
    {
        auto* output = buffer.getWritePointer (channel, startSample);
        const auto* dry = dryBuffer.getReadPointer (channel);

        for (int i = 0; i < numSamples; ++i)
        {
            const auto dryAmount = 1.0f - juce::jlimit (0.0f, 1.0f, matrix.fxMix);
            auto value = dry[i] * dryAmount;

            for (int nodeIndex = 0; nodeIndex < numNodes; ++nodeIndex)
            {
                const auto level = juce::jlimit (0.0f, 1.5f, graph.nodes[nodeIndex].level);
                value += nodeOutputs[(size_t) nodeIndex].getSample (channel, i) * level;
            }

            value += dry[i] * juce::jlimit (0.0f, 1.0f, matrix.parallelMix) * 0.3f;
            output[i] = value;
        }
    }

    if (matrix.limiter)
    {
        juce::dsp::AudioBlock<float> outputBlock (buffer);
        auto outputSubBlock = outputBlock.getSubBlock ((size_t) startSample, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> outputContext (outputSubBlock);
        limiter.setThreshold (-0.5f);
        limiter.setRelease (60.0f);
        limiter.process (outputContext);
    }

    for (int nodeIndex = 0; nodeIndex < numNodes; ++nodeIndex)
        for (int channel = 0; channel < channels; ++channel)
            previousOutputs[(size_t) nodeIndex].copyFrom (channel, 0,
                                                          nodeOutputs[(size_t) nodeIndex],
                                                          channel, 0, numSamples);
}

} // namespace acna
