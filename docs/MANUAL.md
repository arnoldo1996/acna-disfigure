# ACNA DISFIGURE â€” Manual (V0.8)

A polyphonic drone instrument built from a granular cloud, with a spectral freeze stage, a filter and
effects matrix, and a sample editor behind the SOURCE page.

---

## 1. Install

**Installer:** run `ACNA_DISFIGURE_0.3.0_Setup.exe` (when built with `-Installer`). VST3 goes to
`C:\Program Files\Common Files\VST3\ACNA DISFIGURE.vst3`, standalone to
`C:\Program Files\ACNA AUDIO\ACNA DISFIGURE\`.

**Zip:** copy the `.vst3` into the VST3 folder and run the standalone for the same engine without a
host.

The plugin is a **synth**. Load it on an instrument track and play it with MIDI. The optional `EXT IN`
control blends host audio into the chain, but the instrument does not need it.

---

## 2. First sound

1. **IMPORT** a recording, or drag a WAV / AIFF / FLAC / OGG onto the waveform.
2. Play the on-screen keyboard (C2-B4) or a MIDI controller.
3. Press **HOLD** to latch notes, **DRONE** to sustain the root without a keyboard, **PANIC** to stop.
4. Shape the cloud in **GRAIN**; freeze it in **SPECTRAL**; filter and space it in **MATRIX**.
5. **SOURCE** opens the editor (WAVE / STRETCH) when you want to change the material itself.

The instrument plays the current working buffer, so edits in SOURCE are instantly the new oscillator
content.

---

## 3. Pages

```
PLAY       performance: macros, voice mode, chord memory, arpeggiator, freeze, EXT IN
GRAIN      the granular cloud: size, density, position, scan, pitch, reverse, shape
SPECTRAL   freeze, gate, shift, smear, harmonics, tilt, mix
MATRIX     filter, drive, chorus, delay, reverb, width, compressor, limiter, modulation
SOURCE     sample editor: WAVE (edit) and STRETCH (offline render)
```

The voice strip is always visible: HOLD, DRONE, PANIC, octave, keyboard and eight voice meters.

---

## 4. PLAY

### Macros

| Knob | Effect |
| --- | --- |
| MORPH | Moves the grain position |
| FREEZE | Raises spectral mix and enables the spectral stage |
| TONE | Opens or closes the matrix filter (two octaves either way) |
| SPACE | Adds or removes reverb |

Macros are performance offsets on top of the stored parameters; at 50% they are neutral.

### Voice

| Control | Meaning |
| --- | --- |
| MODE | POLY, MONO, LEGATO |
| CHORD | SINGLE, FIFTH, OCTAVE, MINOR 7, SUS 2, MINOR 9 |
| BEND | Pitch bend range in semitones |
| UNISON | 1-4 detuned grain copies per note |
| DETUNE | Unison detune in cents |
| GLIDE | Portamento time |

MONO takes over one voice; LEGATO does the same without restarting the envelope. Chord memory expands
every note (and every arpeggiator step) into the selected interval set.

### Arpeggiator

| Control | Meaning |
| --- | --- |
| ARP | On / off |
| PATTERN | UP, DOWN, UP-DOWN, RANDOM |
| LATCH | Keep the held notes after key release; press a latched note again to remove it |
| RATE | 0.5-20 steps per second |
| OCTAVES | 1-3 |
| GATE | Note length as a fraction of the step |

### Freeze and EXT IN

`FREEZE SPECTRUM` is the same switch as the SPECTRAL page's FREEZE. `EXT IN` blends the host input
under the instrument; it is there for effect use, not required for playing.

### Time and MIDI learn

`TIME` is a live granular time-stretch: 1.00x plays at source speed, 0.50x stretches to double length,
50.00x stretches to fifty times the length, 0.25x plays four times as fast, all without changing pitch. When TIME is not 1.00x it overrides the GRAIN
scan control.

The `LEARN` row maps six targets to MIDI controllers: macros 1-4, output gain and time. Click a target
(`M1`…`TIME`), move a controller, and the CC number appears on the button. Mappings are saved in the
session.

---

## 5. GRAIN

| Control | Range | Meaning |
| --- | --- | --- |
| GRAIN SIZE | 5-500 ms | Length of each grain |
| DENSITY | 0.1-200 /s | Grains per second per voice |
| POSITION | 0-100% | Scan centre in the buffer |
| SPREAD | 0-100% | Random offset around the centre |
| SCAN | -2x..+2x | Scan speed; 0 holds position |
| PITCH | -24..+24 st | Grain pitch offset |
| RANDOM | 0-12 st | Per-grain random pitch |
| REVERSE | 0-100% | Probability of backwards grains |
| WIDTH | 0-100% | Stereo spread |
| SHAPE | HANN / TUKEY / EXP | Grain window |
| LIVE INPUT | 0-100% | Host input blend (same as EXT IN) |

The voice scope shows each voice's note and level plus the output envelope.

### Recombination layers

| Control | Meaning |
| --- | --- |
| DECOMPOSE | Splits the working buffer into harmonic, noise and transient layers |
| LAYER | FULL, HARMONIC, NOISE, TRANSIENT or H / N |
| LAYER BLEND | Crossfade between harmonic and noise in H / N mode |

Decomposition uses a per-bin median across time for sustained partials, a spectral-flux envelope for
transients, and assigns the rest to noise. The three layers sum back to the source.

### LAYERS page

Press `LAYERS` at the top of the GRAIN page. Each layer runs its own granular engine, so the harmonic
layer can use long sparse grains while the noise layer uses short dense ones.

| Control | Meaning |
| --- | --- |
| LEVEL | Layer output in the mix (0 removes it) |
| DENSITY | Multiplier on the global grain density (0.1-4x) |
| SIZE | Multiplier on the global grain size (0.25-4x) |
| PITCH | Semitone offset for that layer only |

`LAYER` and `LAYER BLEND` on the CLOUD page choose which layers are heard; the LAYERS page shapes how
each one sounds.

Practical use:

- HARMONIC keeps pitch and sustains; good for pads and choirs.
- NOISE gives breath, air and texture; try it with slow scans.
- TRANSIENT isolates attacks; use it with short grains and high density.
- H / N with a slow LFO on LAYER BLEND morphs a tone into its own noise floor.

Any destructive edit invalidates the layers. Press DECOMPOSE again after editing the source. Layers are
not saved with the session.

---

## 6. SPECTRAL

| Control | Meaning |
| --- | --- |
| SPECTRAL ON | Enables the stage |
| MIX | Dry/wet |
| GATE | Removes bins below the level (relative to the frame peak) |
| SHIFT | Frequency shift in Hz |
| SMEAR | Time-smooths magnitudes |
| HARMONICS | Keeps peaks, attenuates the rest |
| TILT | Dark to bright spectral tilt |
| FREEZE | Captures the frame and sustains it with continuous phase |

### Band editing

Switch the waveform to `SPEC` or `SPLIT`, press `PAINT` (`P`), and drag a time-frequency box. The SPECTRAL
page shows the band and offers:

| Button | Result |
| --- | --- |
| ISOLATE | Keep only the painted band inside the painted time range |
| REMOVE | Remove the band |
| -12 dB | Attenuate the band |

The edit is applied offline with soft band edges and a 15 ms time feather. Audio outside the painted
range is untouched, and the operation is undoable. Use it to strip noise, keep a single harmonic, or
prepare material for DECOMPOSE.

Freeze turns a held chord into an endless drone. The stage is 2048-point FFT at 75% overlap, latency
2048 samples (42.7 ms at 48 kHz), aligned and reported to the host.

---

## 7. MATRIX

FX chain: filter -> drive -> chorus -> delay -> reverb -> width -> compressor -> limiter, with FX mix and
a parallel dry blend.

Modulation: LFO 1/2, envelope, random, velocity and mod wheel to grain position, density, pitch, filter
cutoff, spectral gate, spectral shift, delay mix, reverb mix and width.

### Routing page

`ROUTING` turns the matrix into a four-node graph:

| Control | Meaning |
| --- | --- |
| GRAPH ON | Bypass the fixed rack and use the graph |
| EFFECT | Bypass / filter / drive / delay / reverb / width / compress |
| SOURCE | Input or any node A-D |
| IN | Dry input into the node |
| FB | Self-feedback from the previous block |
| LEVEL | Node share of the master mix |

Serial: B reads A. Parallel: several nodes read the input. Feedback: a node reads a later node or
itself, taken from the previous block. Levels sum at the output and the limiter is always last.

---

## 8. SOURCE

`WAVE` is the sample editor: select, reverse, silence, fades, normalise, trim, delete, duplicate,
resample, mark regions, undo/redo. `STRETCH` renders the selection offline (1-1000x, FFT window,
tonality, pitch, spread) and inserts the result as an undoable edit. The instrument keeps playing the
new material.

Editing is exact and never destroys the original: every state is an immutable buffer.

---

## 9. MIDI

- Note on/off, velocity.
- Pitch bend (range from the PLAY page).
- Mod wheel (CC1) as a modulation source.
- Sustain pedal (CC64) releases latched notes when lifted.
- All notes off / all sound off.
- HOLD and ARP LATCH handle note-off internally.

MPE: notes on channels 2-16 receive per-channel pitch bend and channel pressure, so a controller can
bend each held note independently. Channel 1 behaves like a normal MIDI keyboard.

The on-screen keyboard posts the same messages through the same voice path.

---

## 10. Patches

| Patch | Character |
| --- | --- |
| 01 INIT / SLOW BLOOM | 18 grains/s, 140 ms, gentle filter and space |
| 02 CATHEDRAL 2500 | long grains, smear + harmonics, huge reverb |
| 03 MELT 120 | slow scan, wide smear, long delay |
| 04 OCTAVE CHOIR | pitched up, chorus and width |
| 05 SUBMERSION | half speed, dark, dense reverb |
| 06 TAPE HAZE | short grains, heavy reverse, drive and delay |

Patches also set the stretch parameters so the SOURCE page stays in the same world.

### User presets

The patch menu also contains **SAVE CURRENT PRESET...** and **LOAD PRESET...**, plus every `.acnap`
file found in `Documents\ACNA Audio` (including the `DISFIGURE\Presets` folder), i.e. `Documents\ACNA Audio\DISFIGURE\Presets`. Presets store the full parameter state (not the audio
source). They can be shared between projects.

---

## 11. Sessions

Saving stores the working audio as embedded FLAC, the selection, regions, play position, patch and all
parameters. Undo history is not persisted.

---

## 12. Performance

- Latency: 2048 samples (42.7 ms at 48 kHz), reported and compensated.
- The audio callback does not allocate, lock or run offline work.
- Eight voices with 32 grains each is deliberate headroom; lower density or unison if a project is
  dense.
- Offline stretch is the only long operation; it runs on a worker with progress and cancel.

---

## 13. Troubleshooting

**No sound.** Import a source, then play a key or press DRONE. With no source and no EXT IN the
instrument is silent by design.

**Notes cut each other off.** Voice mode is MONO or LEGATO. Set it to POLY.

**Too many notes.** Chord memory and the arpeggiator multiply notes; check CHORD and ARP.

**Static sound.** Raise SCAN or SPREAD, or use the arpeggiator.

**Freeze does nothing.** Enable SPECTRAL and raise MIX, or raise the FREEZE macro.

**Host reports latency.** That is the spectral stage; keep delay compensation on.

---

## 14. Known limits

- The matrix is a compiled chain with serial/parallel blend, not free patching.
- Freeze is on the summed output, not per voice.
- No MPE, MIDI learn, or user preset browser yet.
- Windows x64 only.

---

*ACNA AUDIO / DISFIGURE / V0.8*
