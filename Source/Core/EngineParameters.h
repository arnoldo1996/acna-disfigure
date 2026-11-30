#pragma once

#include "AcnaTypes.h"

#include <string>
#include <vector>

namespace acna
{

//==============================================================================
/** Per-block parameter snapshots.

    The processor reads the atomic parameters once per block, applies modulation
    to a copy, and hands these plain structs to the DSP. Nothing in the audio
    path touches AudioProcessorValueTreeState, strings or the GUI.
*/

enum class VoiceMode { poly = 0, mono, legato };
enum class ChordMode { single = 0, fifth, octave, minor7, sus2, minor9 };

struct VoiceParameters
{
    float attackSeconds = 0.9f;
    float decaySeconds = 1.2f;
    float sustain = 0.85f;
    float releaseSeconds = 3.0f;
    float glideSeconds = 0.0f;
    float detuneCents = 0.0f;
    int octave = 0;
    int rootNote = 60;
    float inputLevel = 0.0f;     // live input blended into the instrument (secondary)
    float spread = 1.0f;         // voice stereo placement

    int voiceMode = 0;           // VoiceMode
    int unison = 1;              // 1..4 grain unison copies
    float unisonDetuneCents = 8.0f;
    float pitchBendSemitones = 0.0f;
    float pitchBendRange = 2.0f;
    float velocityToAmplitude = 0.45f;
    float velocityToFilter = 0.5f;
    bool holdFlag = false;
    int chordMode = 0;
};

struct ArpParameters
{
    bool enabled = false;
    int pattern = 0;             // 0 up, 1 down, 2 up-down, 3 random
    float rateHertz = 6.0f;
    int octaves = 1;             // 1..3
    float gate = 0.65f;          // 0.05..1
    bool latch = false;
};

struct MacroParameters
{
    float value[4] { 0.5f, 0.5f, 0.5f, 0.5f };
};

struct GrainParameters
{
    float sizeMilliseconds = 140.0f;
    float density = 18.0f;       // grains per second per voice
    float position = 0.5f;       // 0..1 scan centre
    float positionSpread = 0.25f;
    float scanSpeed = 0.0f;      // 0 = frozen position, 1 = realtime
    float pitchSemitones = 0.0f;
    float pitchRandomSemitones = 0.15f;
    float reverseProbability = 0.2f;
    float stereoWidth = 0.5f;
    int shape = 0;               // 0 Hann, 1 Tukey, 2 exponential
    int unison = 1;              // 1..4 detuned copies per grain
    float unisonDetuneCents = 8.0f;
    float level = 1.0f;          // layer output level
};

struct SpectralParameters
{
    bool enabled = false;
    bool freeze = false;
    float gateDecibels = -80.0f;
    float shiftHertz = 0.0f;
    float smear = 0.0f;
    float harmonics = 0.0f;
    float tiltDecibels = 0.0f;
    float mix = 0.0f;
};

enum class FilterMode { lowPass = 0, highPass, bandPass, bypass };

enum class GraphEffect { bypass = 0, filter, drive, delay, reverb, width, compressor };

struct GraphNodeParameters
{
    int effect = 0;
    int source = 0;
    float inputGain = 0.0f;
    float feedback = 0.0f;
    float level = 0.0f;
};

struct GraphParameters
{
    bool enabled = false;
    GraphNodeParameters nodes[4];
};

struct MatrixParameters
{
    int filterMode = 0;
    float filterCutoff = 8000.0f;
    float filterResonance = 0.15f;
    float driveDecibels = 3.0f;
    float chorus = 0.2f;
    float delaySeconds = 0.35f;
    float delayFeedback = 0.35f;
    float delayMix = 0.15f;
    float reverbSize = 0.55f;
    float reverbMix = 0.3f;
    float width = 1.0f;
    float compression = 0.2f;
    bool limiter = true;
    float fxMix = 1.0f;
    float parallelMix = 0.0f;    // 0 = serial chain, 1 = effects parallel with dry
};

enum class ModSource { lfo1 = 0, lfo2, envelope, random, velocity, modWheel };
enum class ModDestination
{
    grainPosition = 0,
    grainDensity,
    grainPitch,
    filterCutoff,
    spectralGate,
    spectralShift,
    delayMix,
    reverbMix,
    stereoWidth
};

inline constexpr int numModSources = 6;
inline constexpr int numModDestinations = 9;
inline constexpr int numModSlots = 4;
inline constexpr int numLfos = 2;

struct ModulationSlot
{
    int source = 0;
    int destination = 0;
    float depth = 0.0f;
};

struct ModulationParameters
{
    float lfoRate[numLfos] { 0.12f, 0.35f };
    int lfoShape[numLfos] { 0, 0 };
    ModulationSlot slots[numModSlots] {};
};

struct EngineParameters
{
    VoiceParameters voice;
    ArpParameters arp;
    MacroParameters macros;
    GrainParameters grain;
    SpectralParameters spectral;
    MatrixParameters matrix;
    GraphParameters graph;
    ModulationParameters mod;
};

//==============================================================================
inline juce::StringArray modSourceNames()
{
    return { "LFO 1", "LFO 2", "ENVELOPE", "RANDOM", "VELOCITY", "MOD WHEEL" };
}

inline juce::StringArray modDestinationNames()
{
    return { "GRAIN POSITION", "GRAIN DENSITY", "GRAIN PITCH", "FILTER CUTOFF",
             "SPECTRAL GATE", "SPECTRAL SHIFT", "DELAY MIX", "REVERB MIX", "STEREO WIDTH" };
}

inline juce::StringArray filterModeNames()
{
    return { "LOWPASS", "HIGHPASS", "BANDPASS", "BYPASS" };
}

inline juce::StringArray lfoShapeNames()
{
    return { "SINE", "TRIANGLE", "SQUARE", "S&H" };
}

inline juce::StringArray grainShapeNames()
{
    return { "HANN", "TUKEY", "EXP" };
}

inline juce::StringArray voiceModeNames()
{
    return { "POLY", "MONO", "LEGATO" };
}

inline juce::StringArray chordModeNames()
{
    return { "SINGLE", "FIFTH", "OCTAVE", "MINOR 7", "SUS 2", "MINOR 9" };
}

inline juce::StringArray layerModeNames()
{
    return { "FULL", "HARMONIC", "NOISE", "TRANSIENT", "H / N" };
}

inline juce::StringArray arpPatternNames()
{
    return { "UP", "DOWN", "UP-DOWN", "RANDOM" };
}

/** Semitone offsets for chord memory. Index matches ChordMode. */
inline const std::vector<std::vector<int>>& chordIntervals()
{
    static const std::vector<std::vector<int>> intervals
    {
        { 0 },
        { 0, 7 },
        { 0, 12 },
        { 0, 3, 7, 10 },
        { 0, 2, 7 },
        { 0, 3, 7, 10, 14 }
    };

    return intervals;
}

} // namespace acna
