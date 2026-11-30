#include "GranularEngine.h"

#include <cmath>

namespace acna
{

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    inline double wrapPosition (double position, int64_t length) noexcept
    {
        if (length <= 0)
            return 0.0;

        const auto wrapped = std::fmod (position, (double) length);
        return wrapped < 0.0 ? wrapped + (double) length : wrapped;
    }

    inline float readInterpolated (const juce::AudioBuffer<float>& buffer, int channel, double position)
    {
        const auto length = (int64_t) buffer.getNumSamples();

        if (length <= 0)
            return 0.0f;

        const auto wrapped = wrapPosition (position, length);
        const auto index = (int) wrapped;
        const auto fraction = (float) (wrapped - (double) index);
        const auto next = (index + 1) % (int) length;

        const auto* data = buffer.getReadPointer (juce::jlimit (0, buffer.getNumChannels() - 1, channel));
        const auto a = data[index];
        const auto b = data[next];

        return a + (b - a) * fraction;
    }

    inline float grainWindow (int shape, float phase) noexcept
    {
        phase = juce::jlimit (0.0f, 1.0f, phase);

        switch (shape)
        {
            case 1: // Tukey
            {
                constexpr float edge = 0.2f;

                if (phase < edge)
                    return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * phase / edge);

                if (phase > 1.0f - edge)
                    return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi
                                                   * (1.0f - phase) / edge);

                return 1.0f;
            }

            case 2: // Exponential decay
                return std::exp (-4.5f * phase) * (phase < 0.02f ? phase / 0.02f : 1.0f);

            case 0:
            default:
                return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * phase);
        }
    }

    inline float semitoneRatio (double semitones) noexcept
    {
        return (float) std::pow (2.0, semitones / 12.0);
    }
}

//==============================================================================
GranularEngine::GranularEngine()
{
    for (int i = 0; i < maxVoices; ++i)
    {
        voiceNotes[(size_t) i].store (-1);
        voiceLevels[(size_t) i].store (0.0f);
        voices[(size_t) i].rngState = 0x9e3779b9u + (juce::uint32) i * 2654435761u;
    }
}

void GranularEngine::prepare (double newSampleRate, int, int channels)
{
    sampleRate = juce::jmax (1000.0, newSampleRate);
    numChannels = juce::jlimit (1, 2, channels);

    for (auto& voice : voices)
    {
        voice.envelope.setSampleRate (sampleRate);
        voice.envelope.reset();
        voice.active = false;
        voice.note = -1;
        voice.drone = false;
        voice.level = 0.0f;

        for (auto& grain : voice.grains)
            grain.active = false;
    }

    activeVoiceCount.store (0);
}

void GranularEngine::reset()
{
    for (int i = 0; i < maxVoices; ++i)
    {
        auto& voice = voices[(size_t) i];
        voice.envelope.reset();
        voice.active = false;
        voice.note = -1;
        voice.drone = false;
        voice.level = 0.0f;

        for (auto& grain : voice.grains)
            grain.active = false;

        voiceNotes[(size_t) i].store (-1);
        voiceLevels[(size_t) i].store (0.0f);
    }

    activeVoiceCount.store (0);
    lastMonoVoice = -1;
}

void GranularEngine::setSource (SampleBufferPtr newSource)
{
    setSources (std::move (newSource), nullptr, 0.0f);
}

void GranularEngine::setSources (SampleBufferPtr primary, SampleBufferPtr secondary, float mix)
{
    const bool changed = primary != heldPrimary || secondary != heldSecondary;

    layerMix.store (juce::jlimit (0.0f, 1.0f, mix));

    if (! changed)
        return;

    if (heldPrimary != nullptr)
        retiredSources.push_back (heldPrimary);

    if (heldSecondary != nullptr)
        retiredSources.push_back (heldSecondary);

    while (retiredSources.size() > 6)
        retiredSources.pop_front();

    heldPrimary = std::move (primary);
    heldSecondary = std::move (secondary);

    primaryRaw.store (heldPrimary.get());
    secondaryRaw.store (heldSecondary.get());
    flushGrains.store (true);
}

//==============================================================================
void GranularEngine::noteOn (int midiChannel, int midiNote, float velocity)
{
    midiNote = juce::jlimit (0, 127, midiNote);
    midiChannel = juce::jlimit (0, 15, midiChannel);

    const auto mode = voiceMode.load();

    if (mode != 0)
    {
        // Mono / legato: one voice owns the keyboard.
        int target = lastMonoVoice;

        if (target < 0 || ! voices[(size_t) target].active)
        {
            float lowest = 1.0e9f;
            target = findFreeVoice (lowest);

            if (target < 0)
                target = 0;
        }

        const bool legato = mode == 2 && voices[(size_t) target].active;

        for (int i = 0; i < maxVoices; ++i)
        {
            auto& other = voices[(size_t) i];

            if (i == target || ! other.active || other.drone)
                continue;

            other.envelope.reset();
            other.active = false;
            other.note = -1;
            other.level = 0.0f;

            for (auto& grain : other.grains)
                grain.active = false;
        }

        if (legato)
        {
            voices[(size_t) target].note = midiNote;
            voices[(size_t) target].velocity = juce::jlimit (0.0f, 1.0f, velocity);
        }
        else
        {
            startVoice (target, midiChannel, midiNote, velocity, false);
        }

        lastMonoVoice = target;
        lastNote.store (midiNote);
        return;
    }

    // Retriggering a held note restarts its voice.
    const auto existing = findVoiceForNote (midiNote);

    if (existing >= 0)
    {
        startVoice (existing, midiChannel, midiNote, velocity, false);
        lastNote.store (midiNote);
        return;
    }

    float lowestLevel = 1.0e9f;
    int target = findFreeVoice (lowestLevel);

    if (target < 0)
    {
        // Steal the quietest voice.
        target = 0;
        lowestLevel = 1.0e9f;

        for (int i = 0; i < maxVoices; ++i)
        {
            if (voices[(size_t) i].level < lowestLevel)
            {
                lowestLevel = voices[(size_t) i].level;
                target = i;
            }
        }
    }

    startVoice (target, midiChannel, midiNote, velocity, false);
    lastNote.store (midiNote);
}

void GranularEngine::setChannelPitchBend (int midiChannel, float semitones) noexcept
{
    if (juce::isPositiveAndBelow (midiChannel, 16))
        channelPitchBend[(size_t) midiChannel].store (semitones);
}

void GranularEngine::setChannelPressure (int midiChannel, float pressure) noexcept
{
    if (juce::isPositiveAndBelow (midiChannel, 16))
        channelPressure[(size_t) midiChannel].store (juce::jlimit (0.0f, 1.0f, pressure));
}

void GranularEngine::noteOff (int midiNote){
    if (voiceMode.load() != 0)
    {
        if (lastMonoVoice >= 0 && voices[(size_t) lastMonoVoice].active
            && voices[(size_t) lastMonoVoice].note == midiNote)
        {
            releaseVoice (voices[(size_t) lastMonoVoice]);
        }

        return;
    }

    const auto voice = findVoiceForNote (midiNote);

    if (voice >= 0 && ! voices[(size_t) voice].drone)
        releaseVoice (voices[(size_t) voice]);
}

void GranularEngine::allNotesOff (bool immediate)
{
    for (auto& voice : voices)
    {
        if (immediate)
        {
            voice.envelope.reset();
            voice.active = false;
            voice.note = -1;
            voice.drone = false;
            voice.level = 0.0f;

            for (auto& grain : voice.grains)
                grain.active = false;
        }
        else
        {
            voice.envelope.noteOff();
        }
    }

    if (immediate)
    {
        for (int i = 0; i < maxVoices; ++i)
        {
            voiceNotes[(size_t) i].store (-1);
            voiceLevels[(size_t) i].store (0.0f);
        }

        activeVoiceCount.store (0);
    }
}

void GranularEngine::setDroneEnabled (bool enabled)
{
    droneEnabled.store (enabled);
}

void GranularEngine::setDroneNote (int midiNote)
{
    droneNote.store (juce::jlimit (0, 127, midiNote));
}

int GranularEngine::getActiveVoiceCount() const
{
    return activeVoiceCount.load (std::memory_order_relaxed);
}

int GranularEngine::getVoiceNote (int index) const
{
    if (! juce::isPositiveAndBelow (index, maxVoices))
        return -1;

    return voiceNotes[(size_t) index].load (std::memory_order_relaxed);
}

float GranularEngine::getVoiceLevel (int index) const
{
    if (! juce::isPositiveAndBelow (index, maxVoices))
        return 0.0f;

    return voiceLevels[(size_t) index].load (std::memory_order_relaxed);
}

//==============================================================================
void GranularEngine::startVoice (int voiceIndex, int midiChannel, int midiNote, float velocity, bool isDrone)
{
    auto& voice = voices[(size_t) voiceIndex];

    voice.active = true;
    voice.drone = isDrone;
    voice.note = midiNote;
    voice.channel = juce::jlimit (0, 15, midiChannel);
    voice.velocity = juce::jlimit (0.0f, 1.0f, velocity);
    voice.scanPosition = -1.0; // initialise to the position control on the next block
    voice.grainAccumulator = 0.0;
    voice.level = 0.0f;

    // Pan follows the note so a chord spreads naturally.
    voice.pan = juce::jlimit (-1.0f, 1.0f, (float) (midiNote - 60) / 24.0f);

    for (auto& grain : voice.grains)
        grain.active = false;

    voice.envelope.reset();
    voice.envelope.noteOn();
}

void GranularEngine::releaseVoice (Voice& voice)
{
    if (! voice.active)
        return;

    voice.drone = false;
    voice.envelope.noteOff();
}

int GranularEngine::findVoiceForNote (int midiNote) const
{
    for (int i = 0; i < maxVoices; ++i)
        if (voices[(size_t) i].active && voices[(size_t) i].note == midiNote)
            return i;

    return -1;
}

int GranularEngine::findFreeVoice (float& lowestLevel) const
{
    for (int i = 0; i < maxVoices; ++i)
    {
        if (! voices[(size_t) i].active)
            return i;

        lowestLevel = juce::jmin (lowestLevel, voices[(size_t) i].level);
    }

    return -1;
}

float GranularEngine::nextRandom (Voice& voice) noexcept
{
    voice.rngState ^= voice.rngState << 13;
    voice.rngState ^= voice.rngState >> 17;
    voice.rngState ^= voice.rngState << 5;

    return (float) ((double) voice.rngState / 4294967296.0);
}

//==============================================================================
void GranularEngine::spawnGrain (Voice& voice, const GrainParameters& parameters,
                                 const SampleBuffer& source)
{
    if (source.isEmpty())
        return;

    const auto sourceLength = source.getNumSamples();

    const auto sizeSeconds = juce::jlimit (0.004f, 8.0f, parameters.sizeMilliseconds * 0.001f);
    const auto lengthSamples = (int64_t) (sizeSeconds * sampleRate);
    const auto spreadSamples = (double) juce::jlimit (0.0f, 1.0f, parameters.positionSpread)
                             * 0.5 * (double) sourceLength;

    const auto jitter = ((double) nextRandom (voice) * 2.0 - 1.0) * spreadSamples;
    const auto start = (int64_t) wrapPosition (voice.scanPosition + jitter, sourceLength);

    const auto copies = juce::jlimit (1, 4, parameters.unison);
    const auto detuneCents = juce::jlimit (0.0f, 30.0f, parameters.unisonDetuneCents);
    const auto overlap = juce::jmax (1.0f, parameters.density * sizeSeconds * (float) copies);
    const auto copyGain = (0.85f / std::sqrt (overlap)) / std::sqrt ((float) copies);

    for (int copy = 0; copy < copies; ++copy)
    {
        auto slot = std::find_if (voice.grains.begin(), voice.grains.end(),
                                  [] (const Grain& grain) { return ! grain.active; });

        if (slot == voice.grains.end())
            break;

        Grain grain;
        grain.active = true;
        grain.start = start;
        grain.age = 0;
        grain.length = juce::jmax ((int64_t) 32, juce::jmin (lengthSamples, (int64_t) (8.0 * sampleRate)));
        grain.shape = parameters.shape;
        grain.reverse = nextRandom (voice) < juce::jlimit (0.0f, 1.0f, parameters.reverseProbability);

        const auto randomSemitones = (nextRandom (voice) * 2.0f - 1.0f)
                                   * juce::jlimit (0.0f, 24.0f, parameters.pitchRandomSemitones);

        const auto unisonOffset = copies > 1
                                      ? ((float) copy / (float) (copies - 1) * 2.0f - 1.0f) * detuneCents
                                      : 0.0f;

        grain.pitch = (double) (semitoneRatio ((double) parameters.pitchSemitones
                                               + (double) randomSemitones
                                               + (double) unisonOffset / 100.0)
                                * voice.pitch);

        const auto unisonPan = copies > 1
                                   ? ((float) copy / (float) (copies - 1) * 2.0f - 1.0f) * 0.5f
                                   : 0.0f;

        const auto pan = juce::jlimit (-1.0f, 1.0f,
                                       voice.pan * 0.6f * juce::jlimit (0.0f, 1.0f, parameters.stereoWidth)
                                       + (nextRandom (voice) * 2.0f - 1.0f)
                                             * juce::jlimit (0.0f, 1.0f, parameters.stereoWidth)
                                       + unisonPan * juce::jlimit (0.0f, 1.0f, parameters.stereoWidth));

        const auto angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        grain.panLeft = std::cos (angle);
        grain.panRight = std::sin (angle);
        grain.amplitude = copyGain;

        *slot = grain;
    }
}

//==============================================================================
void GranularEngine::renderVoice (Voice& voice, juce::AudioBuffer<float>& output,
                                  int startSample, int numSamples,
                                  const GrainParameters& parameters,
                                  const VoiceParameters& voiceParameters)
{
    const auto* source = primaryRaw.load();

    if (source == nullptr || source->isEmpty())
        return;

    const auto& audio = source->audio;
    const auto sourceLength = source->getNumSamples();

    if (sourceLength <= 0)
        return;

    const auto* secondary = secondaryRaw.load();
    const auto blend = layerMix.load();

    const auto blockSeconds = (double) numSamples / sampleRate;

    // Envelope.
    juce::ADSR::Parameters adsr;
    adsr.attack = juce::jlimit (0.001f, 20.0f, voiceParameters.attackSeconds);
    adsr.decay = juce::jlimit (0.001f, 20.0f, voiceParameters.decaySeconds);
    adsr.sustain = juce::jlimit (0.0f, 1.0f, voiceParameters.sustain);
    adsr.release = juce::jlimit (0.005f, 30.0f, voiceParameters.releaseSeconds);
    voice.envelope.setParameters (adsr);

    // Pitch: note + octave + detune + bend, with optional glide.
    const auto semitones = (double) (voice.note - voiceParameters.rootNote)
                         + (double) voiceParameters.octave * 12.0;
    const auto detune = (double) voiceParameters.detuneCents / 1200.0;
    const auto channel = juce::jlimit (0, 15, voice.channel);
    const auto bend = pitchBend.load() + channelPitchBend[(size_t) channel].load();

    voice.pressure = channelPressure[(size_t) channel].load();
    voice.targetPitch = (double) semitoneRatio (semitones + detune + (double) bend);

    if (voice.pitch <= 0.0)
        voice.pitch = voice.targetPitch;

    if (voiceParameters.glideSeconds > 0.001f)
    {
        const auto coefficient = 1.0 - std::exp (-blockSeconds / (double) voiceParameters.glideSeconds);
        voice.pitch += (voice.targetPitch - voice.pitch) * coefficient;
    }
    else
    {
        voice.pitch = voice.targetPitch;
    }

    // Scan position.
    const auto centre = (double) juce::jlimit (0.0f, 1.0f, parameters.position) * (double) sourceLength;

    if (voice.scanPosition < 0.0)
        voice.scanPosition = centre;

    voice.scanPosition += (double) parameters.scanSpeed * (double) numSamples;

    if (std::abs (parameters.scanSpeed) < 0.0001f)
        voice.scanPosition += (centre - voice.scanPosition) * 0.02;

    voice.scanPosition = wrapPosition (voice.scanPosition, sourceLength);

    // Grain scheduling.
    const auto density = juce::jlimit (0.0f, 240.0f, parameters.density);
    voice.grainAccumulator += (double) density * blockSeconds;

    int spawned = 0;

    while (voice.grainAccumulator >= 1.0 && spawned < 8)
    {
        spawnGrain (voice, parameters, *source);
        voice.grainAccumulator -= 1.0;
        ++spawned;
    }

    voice.grainAccumulator = juce::jmin (voice.grainAccumulator, 8.0);

    const auto velocityGain = 1.0f + (voice.velocity - 1.0f)
                                   * juce::jlimit (0.0f, 1.0f, voiceParameters.velocityToAmplitude);

    // Render.
    float peak = 0.0f;
    const int channels = juce::jmin (2, output.getNumChannels());

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto envelope = voice.envelope.getNextSample();

        float left = 0.0f, right = 0.0f;

        for (auto& grain : voice.grains)
        {
            if (! grain.active)
                continue;

            if (grain.age >= grain.length)
            {
                grain.active = false;
                continue;
            }

            const auto phase = (float) grain.age / (float) juce::jmax ((int64_t) 1, grain.length);
            const auto window = grainWindow (grain.shape, phase);
            const auto position = grain.reverse
                                      ? (double) grain.start - (double) grain.age * grain.pitch
                                      : (double) grain.start + (double) grain.age * grain.pitch;

            auto sourceLeft = readInterpolated (audio, 0, position);
            auto sourceRight = audio.getNumChannels() > 1
                                   ? readInterpolated (audio, 1, position)
                                   : sourceLeft;

            if (secondary != nullptr && secondary != source && ! secondary->isEmpty())
            {
                const auto& layerAudio = secondary->audio;
                const auto layerLeft = readInterpolated (layerAudio, 0, position);
                const auto layerRight = layerAudio.getNumChannels() > 1
                                            ? readInterpolated (layerAudio, 1, position)
                                            : layerLeft;

                sourceLeft += (layerLeft - sourceLeft) * blend;
                sourceRight += (layerRight - sourceRight) * blend;
            }

            const auto gain = grain.amplitude * window;
            left += sourceLeft * gain * grain.panLeft;
            right += sourceRight * gain * grain.panRight;

            ++grain.age;
        }

        const auto expression = 1.0f + juce::jlimit (0.0f, 1.0f, voice.pressure) * 0.5f;
        const auto layerLevel = juce::jlimit (0.0f, 1.0f, parameters.level);

        left *= envelope * velocityGain * expression * layerLevel;
        right *= envelope * velocityGain * expression * layerLevel;

        if (channels > 0)
        {
            output.addSample (0, startSample + sample, left);
            peak = juce::jmax (peak, std::abs (left));
        }

        if (channels > 1)
        {
            output.addSample (1, startSample + sample, right);
            peak = juce::jmax (peak, std::abs (right));
        }
    }

    voice.level = peak;

    // Retire the voice when the envelope has finished and no grains remain.
    if (! voice.envelope.isActive())
    {
        const bool grainsActive = std::any_of (voice.grains.begin(), voice.grains.end(),
                                               [] (const Grain& grain) { return grain.active; });

        if (! grainsActive)
        {
            voice.active = false;
            voice.note = -1;
            voice.level = 0.0f;
        }
    }
}

//==============================================================================
void GranularEngine::render (juce::AudioBuffer<float>& output,
                             int startSample,
                             int numSamples,
                             const GrainParameters& grain,
                             const VoiceParameters& voice)
{
    if (numSamples <= 0)
        return;

    if (flushGrains.exchange (false))
    {
        for (auto& v : voices)
        {
            for (auto& g : v.grains)
                g.active = false;

            v.scanPosition = -1.0;
        }
    }

    const auto* source = primaryRaw.load();

    // Drone latch: keep one voice alive at the drone note.
    if (droneEnabled.load() && source != nullptr && ! source->isEmpty())
    {
        const auto note = droneNote.load();
        const auto existing = findVoiceForNote (note);

        if (existing < 0 || ! voices[(size_t) existing].drone)
        {
            float lowest = 1.0e9f;
            auto target = findFreeVoice (lowest);

            if (target < 0)
                target = 0;

            startVoice (target, 0, note, 0.8f, true);
        }
    }
    else if (! droneEnabled.load())
    {
        for (auto& v : voices)
            if (v.drone)
                releaseVoice (v);
    }

    int activeCount = 0;

    for (int i = 0; i < maxVoices; ++i)
    {
        auto& v = voices[(size_t) i];

        if (v.active)
        {
            renderVoice (v, output, startSample, numSamples, grain, voice);

            if (v.active && v.level < 0.000001f && ! v.envelope.isActive())
            {
                v.active = false;
                v.note = -1;
            }
        }

        if (v.active)
            ++activeCount;

        voiceNotes[(size_t) i].store (v.active ? v.note : -1, std::memory_order_relaxed);
        voiceLevels[(size_t) i].store (v.active ? v.level : 0.0f, std::memory_order_relaxed);
    }

    activeVoiceCount.store (activeCount, std::memory_order_relaxed);
}

} // namespace acna
