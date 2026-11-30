# ACNA DISFIGURE

**ACNA AUDIO / Polyphonic Drone Instrument / V0.8**

A playable instrument. Load one recording, play it from a keyboard, and shape it into a living drone:
granular cloud, spectral freeze, filter, drive, delay, reverb, modulation. The sample editor is a
**SOURCE** page — it feeds the instrument rather than defining the product.

---

## Play it

1. **IMPORT** a recording (or drop a WAV / AIFF / FLAC / OGG on the waveform).
2. Press a key on the on-screen keyboard or play a MIDI controller.
3. Use **HOLD** to latch, **DRONE** for a hands-free root note, and **PANIC** to release everything.
4. The **PLAY** page is the performance surface: four macros, voice mode, chord memory, arpeggiator.
5. **GRAIN** shapes the cloud, **SPECTRAL** freezes it, **MATRIX** filters and spaces it.
6. **SOURCE** opens the editor when you want to reverse, trim, fade or stretch the material itself.

The instrument plays the current working buffer, so anything you edit in SOURCE is immediately the new
oscillator content.

---

## Instrument architecture

```
MIDI / keyboard ──► chord memory ──► arpeggiator ──► 8 granular voices ──┐
                                                                         ├──► spectral stage ──► matrix rack ──► limiter ──► out
transport audition ─────────────────────────────────────────────────────┘
```

- **8 voices**, each with its own ADSR, scan position, 32 grains and stereo placement.
- **Voice modes:** poly, mono, legato. **Unison** up to 4 detuned grain copies. **Glide** and
  **pitch bend** with a configurable range.
- **Chord memory:** single, fifth, octave, minor 7, sus 2, minor 9.
- **Arpeggiator:** up / down / up-down / random, 1-3 octaves, 0.5-20 Hz, gate, latch.
- **Velocity** maps to amplitude and filter cutoff.
- **Four macros:** Morph (grain position), Freeze (spectral mix + enable), Tone (filter), Space (reverb).
- **Spectral stage:** freeze, gate, shift, smear, harmonics, tilt.
- **Matrix:** filter, drive, chorus, delay, reverb, width, compressor, limiter, serial/parallel blend.
- **Modulation:** 2 LFOs, envelope follower, random, velocity, mod wheel -> 9 destinations.
- **Recombination:** harmonic / noise / transient decomposition of the source, played as instrument
  layers with an H/N crossfade.

Latency is constant at 2048 samples (42.7 ms at 48 kHz) from the spectral stage; the dry path is aligned
and the host compensates.

---

## What works today

| Area | Status |
| --- | --- |
| VST3 + Standalone (Windows x64, JUCE 8.0.6) | Built, host-validated |
| MIDI input, 8-voice polyphony, stealing | Working |
| Poly / mono / legato, glide, pitch bend, velocity | Working |
| Unison 1-4 with detune and width | Working |
| Chord memory (6 modes) | Working |
| Arpeggiator with latch, octaves, gate | Working |
| Four performance macros | Working |
| On-screen keyboard, HOLD, DRONE, PANIC | Working |
| Granular engine (size, density, scan, reverse, random, shapes) | Working |
| Harmonic / noise / transient decomposition + layer playback | Working |
| Interactive spectral band painting (isolate / remove / attenuate) | Working |
| Live granular time-stretch (0.25-4x) | Working |
| User presets (save / load / menu) | Working |
| MIDI learn for macros, output and time | Working |
| MPE per-note pitch bend and pressure | Working |
| Independent grain engine per layer (level/density/size/pitch) | Working |
| 4-node routing graph with per-node sources and feedback | Working |
| Layer crossfade (H/N) and per-layer choice | Working |
| Spectral freeze / gate / shift / smear / harmonics / tilt | Working |
| Effects rack + modulation matrix | Working |
| External input blend (`EXT IN`) | Working (secondary) |
| Import WAV/AIFF/FLAC/OGG, drag and drop | Working |
| Source editor: reverse, fades, trim, delete, duplicate, resample, undo | Working |
| Extreme stretch renderer (phase vocoder + randomised OLA) | Working |
| Waveform / spectrogram / split views | Working |
| Portable session state (embedded audio) | Working |
| Six factory patches | Working |
| Headless UI preview | Working |

### Not in this build

- Streaming stretch (extreme stretch is an offline render).
- Persisted undo history; macOS/Linux; CLAP.

---

## Recombination

`SOURCE` -> `GRAIN` -> `DECOMPOSE` runs a harmonic/noise/transient separator on the working buffer:

- **Harmonic** — per-bin median magnitude across time, with the original phase (sustained partials).
- **Noise** — residual energy after the harmonic estimate, minus transients.
- **Transient** — spectral-flux envelope applied to the residual.

The three layers sum back to the source (verified in the DSP tests). `LAYER` chooses FULL / HARMONIC /
NOISE / TRANSIENT / H–N, and `LAYER BLEND` crossfades harmonic against noise inside one grain cloud.
That turns one recording into a morphable instrument: pull the attack out of a piano, drone its
harmonics, and blend in its noise floor without touching the original file.

Any destructive edit invalidates the layers (the working audio changed); press `DECOMPOSE` again. Layers
are not stored in the session to keep project files small.

---

## Routing graph

`MATRIX -> ROUTING` replaces the fixed chain with a four-node graph (A-D):

| Control | Meaning |
| --- | --- |
| GRAPH ON | Use the graph instead of the serial rack |
| EFFECT | Bypass, filter, drive, delay, reverb, width or compressor per node |
| SOURCE | Input, or any node (A-D) |
| IN | Dry input into that node |
| FB | Self-feedback from the previous block |
| LEVEL | That node's share of the master mix |

A node that reads an earlier node is serial; reading the input is parallel; reading a later node (or
itself) uses the previous block, which is how cycles are resolved safely. Feedback is clamped, every
node is bounded, and the limiter is still last. The node effects use the same filter, drive, delay,
reverb, width and compressor parameters as the fixed rack.

---

## Spectral band editing
Switch the waveform to `SPEC` (or `SPLIT`), press `PAINT` in the toolbar, and drag a box across time and
frequency. The selected band appears as a cyan rectangle spanning both channels, with its Hz range and
duration. The SPECTRAL page then offers:

| Action | Result |
| --- | --- |
| ISOLATE | Keeps only the painted band inside the painted time range |
| REMOVE | Removes the band, leaving everything else |
| -12 dB | Attenuates the band by 12 dB |

The operation is an offline STFT mask applied only to the frames that overlap the selection, with a
15 ms time feather and soft band edges. Audio outside the painted range is untouched sample-for-sample,
and the result is a normal undoable edit. This is the bridge between the spectrogram and the
recombination layers: isolate a harmonic band, then decompose it, then play it as an instrument layer.

---

## Build

Requirements: Windows 10/11, Visual Studio 2022 C++ workload, CMake 3.22+.
JUCE 8.0.6 in `JUCE/` (fetched if absent).

```powershell
.\build.ps1
```

Builds VST3 + standalone, runs every suite, renders `build/ui/`.
Packaging: `.\package.ps1` (add `-Installer` for Inno Setup). Manual: `docs/MANUAL.md`.

Targets: `ACNA_DISFIGURE_VST3`, `ACNA_DISFIGURE_Standalone`, `ACNA_CORE_TESTS`, `ACNA_DSP_TESTS`,
`ACNA_PROCESSOR_TEST`, `ACNA_UI_PREVIEW`, `ACNA_VST3_HOST_TEST`.

---

## Repository layout

```
Source/
  Core/       immutable audio, import, regions, history, ops, parameter structs
  Audio/      transport and audition playback
  DSP/
    Granular/ polyphonic grain engine (the instrument voice)
    Spectral/ STFT freeze / gate / shift / smear
    Matrix/   effects rack + modulation
    Stretch/  offline phase-vocoder OLA
    Analysis/ spectral ribbon
  Plugin/     processor, parameters, MIDI, arpeggiator, chord memory, state
  Interface/  theme, waveform, PLAY/GRAIN/SPECTRAL/MATRIX/SOURCE panels, voice bar
Tests/        core, DSP, processor, UI preview, VST3 host
```

`ACNA_CORE` never includes GUI headers; the DSP is reusable for future ACNA instruments.

---

## Test results

| Suite | Result |
| --- | --- |
| `ACNA_CORE_TESTS` | 73/73 |
| `ACNA_DSP_TESTS` | 78/78 |
| `ACNA_PROCESSOR_TEST` | 130/130 |
| `ACNA_VST3_HOST_TEST` | 11/11 |

Processor coverage now includes: note on/off and voice retirement, hold latch, repeated-note release,
drone latch/release, panic, chord memory (four intervals), mono and legato voice behaviour, pitch bend
(+12 semitones doubles the pitch), macro mapping (tone opens the filter, freeze raises/enables the
spectral mix), arpeggiator cycling and stop, external input latency alignment, the full stretch render,
the decomposition worker and layer playback, exact undo, and state round trip with embedded audio.

DSP coverage: stretch (length/pitch/determinism/spread/guards), granular pitch and voice lifecycle,
spectral freeze/gate/latency alignment, rack bypass/filter/limiter, modulation slots, spectral ribbon,
and decomposition (layers sum back to the source, the harmonic layer keeps the tone, noise/transient
layers follow a burst).

---

## Roadmap

1. Streaming stretch beyond 50x (0.25-50x is available now).
2. macOS.

---

## Licensing

| Component | Licence | Note |
| --- | --- | --- |
| JUCE 8.0.6 | AGPLv3 or commercial | Proprietary release needs a JUCE licence |
| VST3 SDK via JUCE | MIT | Fine commercially |
| FFT | `juce::dsp::FFT` | No PFFFT/KissFFT dependency |
| libpaulstretch | GPL-2.0 | **Not used**; the stretch DSP is an independent implementation |

---

## Visual identity

Near-black indigo, electric violet, spectral cyan. Prism mark drawn procedurally, monospaced readouts,
restrained motion (voice meters, playhead, grain cloud).

Screenshots (`ACNA_UI_PREVIEW` regenerates them):

- `docs/acna_play.png`
- `docs/acna_layers.png`
- `docs/acna_grain.png`
- `docs/acna_spectral_engine.png`
- `docs/acna_matrix.png`
- `docs/acna_matrix_mod.png`
- `docs/acna_source_wave.png`
- `docs/acna_source_stretch.png`
- `docs/acna_spectral.png`
- `docs/acna_split.png`
- `docs/acna_rendered.png`

---

*ACNA AUDIO / DISFIGURE / V0.8*
