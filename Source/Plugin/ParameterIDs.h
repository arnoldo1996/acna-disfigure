#pragma once

#include <juce_core/juce_core.h>

namespace acna::params
{

//==============================================================================
// Output / global
inline constexpr const char* masterGain       = "masterGain";
inline constexpr const char* loop             = "loop";

// Voice / instrument
inline constexpr const char* attack           = "attack";
inline constexpr const char* decay            = "decay";
inline constexpr const char* sustain          = "sustain";
inline constexpr const char* release          = "release";
inline constexpr const char* glide            = "glide";
inline constexpr const char* detune           = "detune";
inline constexpr const char* octave           = "octave";
inline constexpr const char* rootNote         = "rootNote";
inline constexpr const char* hold             = "hold";
inline constexpr const char* drone            = "drone";
inline constexpr const char* inputLevel       = "inputLevel";
inline constexpr const char* voiceMode        = "voiceMode";
inline constexpr const char* unison           = "unison";
inline constexpr const char* unisonDetune     = "unisonDetune";
inline constexpr const char* bendRange        = "bendRange";
inline constexpr const char* velocityAmp      = "velocityAmp";
inline constexpr const char* velocityFilter   = "velocityFilter";
inline constexpr const char* chordMode        = "chordMode";

// Arpeggiator
inline constexpr const char* arpOn            = "arpOn";
inline constexpr const char* arpPattern       = "arpPattern";
inline constexpr const char* arpRate          = "arpRate";
inline constexpr const char* arpOctaves       = "arpOctaves";
inline constexpr const char* arpGate          = "arpGate";
inline constexpr const char* arpLatch         = "arpLatch";

// Live time stretch
inline constexpr const char* timeStretch      = "timeStretch";

// Recombination layers
inline constexpr const char* layerMode        = "layerMode";
inline constexpr const char* layerBlend       = "layerBlend";
inline constexpr const char* layerLevel[3]    { "harmonicLevel", "noiseLevel", "transientLevel" };
inline constexpr const char* layerDensity[3]  { "harmonicDensity", "noiseDensity", "transientDensity" };
inline constexpr const char* layerSize[3]     { "harmonicSize", "noiseSize", "transientSize" };
inline constexpr const char* layerPitch[3]    { "harmonicPitch", "noisePitch", "transientPitch" };

// Macros
inline constexpr const char* macro1           = "macro1";
inline constexpr const char* macro2           = "macro2";
inline constexpr const char* macro3           = "macro3";
inline constexpr const char* macro4           = "macro4";

// Stretch (offline editor)
inline constexpr const char* stretchRatio     = "stretchRatio";
inline constexpr const char* stretchFft       = "stretchFft";
inline constexpr const char* stretchTonality  = "stretchTonality";
inline constexpr const char* stretchPitch     = "stretchPitch";
inline constexpr const char* stretchSpread    = "stretchSpread";

// Granular
inline constexpr const char* grainSize        = "grainSize";
inline constexpr const char* grainDensity     = "grainDensity";
inline constexpr const char* grainPosition    = "grainPosition";
inline constexpr const char* grainSpread      = "grainSpread";
inline constexpr const char* grainScan        = "grainScan";
inline constexpr const char* grainPitch       = "grainPitch";
inline constexpr const char* grainPitchRandom = "grainPitchRandom";
inline constexpr const char* grainReverse     = "grainReverse";
inline constexpr const char* grainWidth       = "grainWidth";
inline constexpr const char* grainShape       = "grainShape";

// Spectral
inline constexpr const char* spectralOn       = "spectralOn";
inline constexpr const char* spectralFreeze   = "spectralFreeze";
inline constexpr const char* spectralGate     = "spectralGate";
inline constexpr const char* spectralShift    = "spectralShift";
inline constexpr const char* spectralSmear    = "spectralSmear";
inline constexpr const char* spectralHarmonic = "spectralHarmonic";
inline constexpr const char* spectralTilt     = "spectralTilt";
inline constexpr const char* spectralMix      = "spectralMix";

// Matrix / effects
inline constexpr const char* filterMode       = "filterMode";
inline constexpr const char* filterCutoff     = "filterCutoff";
inline constexpr const char* filterResonance  = "filterResonance";
inline constexpr const char* drive            = "drive";
inline constexpr const char* chorus           = "chorus";
inline constexpr const char* delayTime        = "delayTime";
inline constexpr const char* delayFeedback    = "delayFeedback";
inline constexpr const char* delayMix         = "delayMix";
inline constexpr const char* reverbSize       = "reverbSize";
inline constexpr const char* reverbMix        = "reverbMix";
inline constexpr const char* stereoWidth      = "stereoWidth";
inline constexpr const char* compression      = "compression";
inline constexpr const char* limiter          = "limiter";
inline constexpr const char* fxMix            = "fxMix";
inline constexpr const char* parallelMix      = "parallelMix";

// Routing graph
inline constexpr const char* graphOn = "graphOn";
inline constexpr const char* graphEffect[4] { "graphEffectA", "graphEffectB", "graphEffectC", "graphEffectD" };
inline constexpr const char* graphSource[4] { "graphSourceA", "graphSourceB", "graphSourceC", "graphSourceD" };
inline constexpr const char* graphInput[4] { "graphInputA", "graphInputB", "graphInputC", "graphInputD" };
inline constexpr const char* graphFeedback[4] { "graphFeedbackA", "graphFeedbackB", "graphFeedbackC", "graphFeedbackD" };
inline constexpr const char* graphLevel[4] { "graphLevelA", "graphLevelB", "graphLevelC", "graphLevelD" };

// Modulation
inline constexpr const char* lfo1Rate         = "lfo1Rate";
inline constexpr const char* lfo1Shape        = "lfo1Shape";
inline constexpr const char* lfo2Rate         = "lfo2Rate";
inline constexpr const char* lfo2Shape        = "lfo2Shape";

inline constexpr const char* modSource[4] { "mod1Source", "mod2Source", "mod3Source", "mod4Source" };
inline constexpr const char* modDestination[4] { "mod1Dest", "mod2Dest", "mod3Dest", "mod4Dest" };
inline constexpr const char* modDepth[4] { "mod1Depth", "mod2Depth", "mod3Depth", "mod4Depth" };

//==============================================================================
inline constexpr const char* stretchFftChoices[]
{
    "1024", "2048", "4096", "8192", "16384", "32768"
};

inline constexpr int stretchFftValues[]
{
    1024, 2048, 4096, 8192, 16384, 32768
};

inline constexpr int numStretchFftChoices = 6;

inline int fftSizeValuesSafe (int index) noexcept
{
    return stretchFftValues[juce::jlimit (0, numStretchFftChoices - 1, index)];
}

inline int choiceIndexFromFftSize (int size) noexcept
{
    for (int i = 0; i < numStretchFftChoices; ++i)
        if (stretchFftValues[i] == size)
            return i;

    return 2;
}

} // namespace acna::params
