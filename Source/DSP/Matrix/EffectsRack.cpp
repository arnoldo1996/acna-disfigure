#include "EffectsRack.h"

#include <cmath>

namespace acna
{

EffectsRack::EffectsRack() = default;

void EffectsRack::prepare (double newSampleRate, int maximumBlockSize, int channels)
{
    sampleRate = juce::jmax (1000.0, newSampleRate);
    maxBlockSize = juce::jmax (1, maximumBlockSize);
    numChannels = juce::jlimit (1, 2, channels);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) maxBlockSize;
    spec.numChannels = (juce::uint32) numChannels;

    filter.prepare (spec);
    chorus.prepare (spec);
    reverb.prepare (spec);
    compressor.prepare (spec);
    limiter.prepare (spec);

    dryBuffer.setSize (numChannels, maxBlockSize);
    wetBuffer.setSize (numChannels, maxBlockSize);
    reverbBuffer.setSize (numChannels, maxBlockSize);

    delaySize = (int) std::ceil (sampleRate * 2.0) + 4;
    delayLeft.assign ((size_t) delaySize, 0.0f);
    delayRight.assign ((size_t) delaySize, 0.0f);
    delayWriteIndex = 0;
    delayDampingLeft = 0.0f;
    delayDampingRight = 0.0f;

    reset();
}

void EffectsRack::reset()
{
    filter.reset();
    chorus.reset();
    reverb.reset();
    compressor.reset();
    limiter.reset();

    std::fill (delayLeft.begin(), delayLeft.end(), 0.0f);
    std::fill (delayRight.begin(), delayRight.end(), 0.0f);
    delayWriteIndex = 0;
    delayDampingLeft = 0.0f;
    delayDampingRight = 0.0f;
}

//==============================================================================
void EffectsRack::processDelay (juce::AudioBuffer<float>& buffer, int startSample, int numSamples,
                                const MatrixParameters& parameters)
{
    if (delaySize <= 0 || delayLeft.empty())
        return;

    const auto mix = juce::jlimit (0.0f, 1.0f, parameters.delayMix);

    if (mix <= 0.0001f)
        return;

    const auto feedback = juce::jlimit (0.0f, 0.94f, parameters.delayFeedback);
    const auto delaySamples = juce::jlimit (1.0, (double) delaySize - 4.0,
                                            juce::jmax (0.005, (double) parameters.delaySeconds) * sampleRate);

    auto* left = buffer.getWritePointer (0, startSample);
    auto* right = buffer.getWritePointer (juce::jmin (1, buffer.getNumChannels() - 1), startSample);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        auto readPosition = (double) delayWriteIndex - delaySamples;

        while (readPosition < 0.0)
            readPosition += (double) delaySize;

        const auto index0 = (int) readPosition;
        const auto index1 = (index0 + 1) % delaySize;
        const auto fraction = (float) (readPosition - (double) index0);

        const auto delayedLeft = delayLeft[(size_t) index0]
                               + (delayLeft[(size_t) index1] - delayLeft[(size_t) index0]) * fraction;
        const auto delayedRight = delayRight[(size_t) index0]
                                + (delayRight[(size_t) index1] - delayRight[(size_t) index0]) * fraction;

        delayDampingLeft += 0.32f * (delayedLeft - delayDampingLeft);
        delayDampingRight += 0.32f * (delayedRight - delayDampingRight);

        const auto inputLeft = left[sample];
        const auto inputRight = right[sample];

        delayLeft[(size_t) delayWriteIndex] = inputLeft + delayDampingLeft * feedback;
        delayRight[(size_t) delayWriteIndex] = inputRight + delayDampingRight * feedback;

        left[sample] = inputLeft + delayedLeft * mix;
        right[sample] = inputRight + delayedRight * mix;

        delayWriteIndex = (delayWriteIndex + 1) % delaySize;
    }
}

void EffectsRack::processWidth (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, float width)
{
    if (buffer.getNumChannels() < 2)
        return;

    auto* left = buffer.getWritePointer (0, startSample);
    auto* right = buffer.getWritePointer (1, startSample);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto mid = 0.5f * (left[sample] + right[sample]);
        const auto side = 0.5f * (left[sample] - right[sample]) * width;

        left[sample] = mid + side;
        right[sample] = mid - side;
    }
}

//==============================================================================
void EffectsRack::process (juce::AudioBuffer<float>& buffer,
                           int startSample,
                           int numSamples,
                           const MatrixParameters& parameters)
{
    if (numSamples <= 0 || dryBuffer.getNumSamples() < numSamples)
        return;

    const auto channels = juce::jmin (numChannels, buffer.getNumChannels());

    for (int channel = 0; channel < channels; ++channel)
    {
        dryBuffer.copyFrom (channel, 0, buffer, channel, startSample, numSamples);
        wetBuffer.copyFrom (channel, 0, buffer, channel, startSample, numSamples);
    }

    juce::dsp::AudioBlock<float> wetBlock (wetBuffer);
    auto block = wetBlock.getSubBlock (0, (size_t) numSamples);
    juce::dsp::ProcessContextReplacing<float> context (block);

    // ---- Filter -----------------------------------------------------------
    const auto mode = juce::jlimit (0, 3, parameters.filterMode);

    if (mode != 3)
    {
        filter.setType (mode == 0 ? juce::dsp::StateVariableTPTFilterType::lowpass
                       : mode == 1 ? juce::dsp::StateVariableTPTFilterType::highpass
                                   : juce::dsp::StateVariableTPTFilterType::bandpass);
        filter.setCutoffFrequency (juce::jlimit (20.0f, (float) (sampleRate * 0.45),
                                                 parameters.filterCutoff));
        filter.setResonance (0.7f + juce::jlimit (0.0f, 1.0f, parameters.filterResonance) * 6.0f);
        filter.process (context);
    }

    // ---- Drive ------------------------------------------------------------
    const auto drive = juce::jlimit (0.0f, 24.0f, parameters.driveDecibels);

    if (drive > 0.05f)
    {
        const auto gain = decibelsToGain (drive);
        const auto compensation = 1.0f / std::tanh (gain);

        for (int channel = 0; channel < channels; ++channel)
        {
            auto* data = wetBuffer.getWritePointer (channel);

            for (int i = 0; i < numSamples; ++i)
                data[i] = std::tanh (data[i] * gain) * compensation;
        }
    }

    // ---- Chorus -----------------------------------------------------------
    const auto chorusAmount = juce::jlimit (0.0f, 1.0f, parameters.chorus);
    chorus.setRate (0.35f);
    chorus.setDepth (0.2f + 0.3f * chorusAmount);
    chorus.setCentreDelay (14.0f);
    chorus.setFeedback (0.05f + 0.15f * chorusAmount);
    chorus.setMix (0.65f * chorusAmount);
    chorus.process (context);

    // ---- Delay ------------------------------------------------------------
    processDelay (wetBuffer, 0, numSamples, parameters);

    // ---- Reverb -----------------------------------------------------------
    const auto reverbMix = juce::jlimit (0.0f, 1.0f, parameters.reverbMix);

    if (reverbMix > 0.001f)
    {
        for (int channel = 0; channel < channels; ++channel)
            reverbBuffer.copyFrom (channel, 0, wetBuffer, channel, 0, numSamples);

        juce::Reverb::Parameters reverbParameters;
        reverbParameters.roomSize = juce::jlimit (0.0f, 1.0f, parameters.reverbSize);
        reverbParameters.damping = 0.55f;
        reverbParameters.wetLevel = 1.0f;
        reverbParameters.dryLevel = 0.0f;
        reverbParameters.width = 1.0f;
        reverbParameters.freezeMode = 0.0f;
        reverb.setParameters (reverbParameters);

        juce::dsp::AudioBlock<float> reverbBlock (reverbBuffer);
        auto reverbSubBlock = reverbBlock.getSubBlock (0, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> reverbContext (reverbSubBlock);
        reverb.process (reverbContext);

        for (int channel = 0; channel < channels; ++channel)
        {
            auto* wet = wetBuffer.getWritePointer (channel);
            const auto* reverbed = reverbBuffer.getReadPointer (channel);

            for (int i = 0; i < numSamples; ++i)
                wet[i] += (reverbed[i] - wet[i]) * reverbMix;
        }
    }

    // ---- Stereo width -----------------------------------------------------
    processWidth (wetBuffer, 0, numSamples, juce::jlimit (0.0f, 2.0f, parameters.width));

    // ---- Compressor -------------------------------------------------------
    const auto compression = juce::jlimit (0.0f, 1.0f, parameters.compression);

    if (compression > 0.01f)
    {
        compressor.setThreshold (-6.0f - 24.0f * compression);
        compressor.setRatio (1.5f + 7.0f * compression);
        compressor.setAttack (8.0f);
        compressor.setRelease (180.0f);
        compressor.process (context);
    }

    // ---- Blend + parallel path -------------------------------------------
    const auto fxMix = juce::jlimit (0.0f, 1.0f, parameters.fxMix);
    const auto parallel = juce::jlimit (0.0f, 1.0f, parameters.parallelMix) * 0.6f;

    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* dry = dryBuffer.getReadPointer (channel);
        auto* output = buffer.getWritePointer (channel, startSample);
        const auto* wet = wetBuffer.getReadPointer (channel);

        for (int i = 0; i < numSamples; ++i)
            output[i] = dry[i] + (wet[i] - dry[i]) * fxMix + dry[i] * parallel;
    }

    // ---- Limiter ----------------------------------------------------------
    if (parameters.limiter)
    {
        limiter.setThreshold (-0.5f);
        limiter.setRelease (60.0f);

        juce::dsp::AudioBlock<float> outputBlock (buffer);
        auto outputSubBlock = outputBlock.getSubBlock ((size_t) startSample, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> outputContext (outputSubBlock);
        limiter.process (outputContext);
    }
}

} // namespace acna
