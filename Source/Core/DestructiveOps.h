#pragma once

#include "AcnaTypes.h"

namespace acna::ops
{

/** Waveform edits used by the destructive editing path.

    All of these are pure functions over AudioBuffer / SampleBuffer. They never
    touch the immutable source, never communicate with the audio thread and can
    be run from a background render worker.
*/

void reverse (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample);

void applyGain (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample,
                float gainDecibels);

void applyFade (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample,
                bool fadeIn, float curve);

void normalize (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample,
                float targetPeakDecibels);

void silence (juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t endSample);

/** Returns a copy of [startSample, endSample). */
juce::AudioBuffer<float> extract (const juce::AudioBuffer<float>& buffer,
                                  int64_t startSample, int64_t endSample);

/** Returns a copy with [startSample, endSample) removed. */
juce::AudioBuffer<float> removeRange (const juce::AudioBuffer<float>& buffer,
                                      int64_t startSample, int64_t endSample);

/** Returns a copy with `inserted` placed at `atSample`. */
juce::AudioBuffer<float> insertBuffer (const juce::AudioBuffer<float>& buffer,
                                       int64_t atSample,
                                       const juce::AudioBuffer<float>& inserted);

/** Offline sample-rate conversion (Lagrange interpolation). */
juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& buffer,
                                   double fromSampleRate,
                                   double toSampleRate);

/** Finds the nearest zero crossing to `nearSample`, within +/- searchWindow. */
int64_t findZeroCrossing (const juce::AudioBuffer<float>& buffer,
                          int64_t nearSample,
                          int64_t searchWindow = 512);

/** Peak magnitude from `totalSamples` in a channel. */
float getPeak (const juce::AudioBuffer<float>& buffer, int channel,
               int64_t startSample, int64_t numSamples);

/** RMS of `numSamples` across all channels. */
float getRms (const juce::AudioBuffer<float>& buffer, int64_t startSample, int64_t numSamples);

} // namespace acna::ops
