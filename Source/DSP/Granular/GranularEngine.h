#pragma once

#include "Core/AcnaTypes.h"
#include "Core/EngineParameters.h"

#include <array>
#include <atomic>
#include <deque>

namespace acna
{

//==============================================================================
/** The instrument body: a polyphonic granular cloud that turns the working
    buffer into a playable drone.

    Each MIDI note owns one voice. A voice scans the source, spawns grains at
    its own density, applies an ADSR and pans itself in the stereo field. Grains
    reference an immutable buffer snapshot, so an edit on the message thread can
    never pull audio out from under the renderer.

    The engine also supports a latched drone note, so the instrument can sustain
    without a MIDI keyboard.
*/
class GranularEngine
{
public:
    static constexpr int maxVoices = 8;
    static constexpr int maxGrainsPerVoice = 32;

    GranularEngine();

    void prepare (double sampleRate, int maximumBlockSize, int numChannels);
    void reset();

    /** Message thread: publishes the source the instrument plays. */
    void setSource (SampleBufferPtr newSource);
    SampleBufferPtr getSource() const { return heldPrimary; }

    /** Crossfades between two source layers (recombination). Both buffers must
        share a sample rate and, ideally, a length. */
    void setSources (SampleBufferPtr primary, SampleBufferPtr secondary, float mix);
    void setLayerMix (float mix) noexcept { layerMix.store (juce::jlimit (0.0f, 1.0f, mix)); }

    void noteOn (int midiNote, float velocity) { noteOn (1, midiNote, velocity); }
    void noteOn (int midiChannel, int midiNote, float velocity);
    void noteOff (int midiNote);

    void setChannelPitchBend (int midiChannel, float semitones) noexcept;
    void setChannelPressure (int midiChannel, float pressure) noexcept;
    void allNotesOff (bool immediate);

    void setDroneEnabled (bool enabled);
    bool isDroneEnabled() const noexcept { return droneEnabled.load(); }
    void setDroneNote (int midiNote);

    void setVoiceMode (int mode) noexcept { voiceMode.store (mode); }
    void setPitchBendSemitones (float semitones) noexcept { pitchBend.store (semitones); }

    int getActiveVoiceCount() const;
    int getVoiceNote (int index) const;
    float getVoiceLevel (int index) const;
    int getLastNote() const noexcept { return lastNote.load (std::memory_order_relaxed); }

    void render (juce::AudioBuffer<float>& output,
                 int startSample,
                 int numSamples,
                 const GrainParameters& grain,
                 const VoiceParameters& voice);

private:
    struct Grain
    {
        bool active = false;
        bool reverse = false;
        int shape = 0;
        int64_t start = 0;
        int64_t age = 0;
        int64_t length = 0;
        double pitch = 1.0;
        float panLeft = 0.7071f;
        float panRight = 0.7071f;
        float amplitude = 1.0f;
    };

    struct Voice
    {
        bool active = false;
        bool drone = false;
        int note = -1;
        int channel = 0;
        float pressure = 0.0f;
        float velocity = 0.0f;
        float level = 0.0f;
        float pan = 0.0f;
        double pitch = 1.0;
        double targetPitch = 1.0;
        double scanPosition = 0.0;
        double grainAccumulator = 0.0;
        juce::ADSR envelope;
        std::array<Grain, maxGrainsPerVoice> grains;
        juce::uint32 rngState = 0x1234567u;
    };

    void startVoice (int voiceIndex, int midiChannel, int midiNote, float velocity, bool isDrone);
    void releaseVoice (Voice& voice);
    void renderVoice (Voice& voice, juce::AudioBuffer<float>& output, int startSample,
                      int numSamples, const GrainParameters& grain,
                      const VoiceParameters& voiceParameters);
    void spawnGrain (Voice& voice, const GrainParameters& grain, const SampleBuffer& source);
    float nextRandom (Voice& voice) noexcept;
    int findVoiceForNote (int midiNote) const;
    int findFreeVoice (float& lowestLevel) const;
    void updateMeters();

    double sampleRate = 48000.0;
    int numChannels = 2;

    SampleBufferPtr heldPrimary;
    SampleBufferPtr heldSecondary;
    std::deque<SampleBufferPtr> retiredSources;
    std::atomic<const SampleBuffer*> primaryRaw { nullptr };
    std::atomic<const SampleBuffer*> secondaryRaw { nullptr };
    std::atomic<float> layerMix { 0.0f };
    std::atomic<bool> flushGrains { false };

    std::array<Voice, maxVoices> voices;
    std::array<std::atomic<float>, maxVoices> voiceLevels {};
    std::array<std::atomic<int>, maxVoices> voiceNotes {};

    std::atomic<bool> droneEnabled { false };
    std::atomic<int> droneNote { 60 };
    std::atomic<int> lastNote { -1 };
    std::atomic<int> activeVoiceCount { 0 };
    std::atomic<int> voiceMode { 0 };
    std::atomic<float> pitchBend { 0.0f };
    std::array<std::atomic<float>, 16> channelPitchBend {};
    std::array<std::atomic<float>, 16> channelPressure {};
    int lastMonoVoice = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularEngine)
};

} // namespace acna
