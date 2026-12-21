# Magmaz design notes

Requested on the GreasyCratez Discord (2026-12-21): a polysynth whose voices take turns, the five voices having
independent channels to eight "character" controls, round robin and unison modes, volcanic screen.

No other instrument was measured, recorded or copied. The ranges, the algorithms and the names are ours.

## What it does

| Idea | Magmaz |
|---|---|
| 5 voices, each with wave, level, octave, on | same |
| Square, saw, shark tooth, triangle, sine; phase distortion | anti-aliased (BLEP + BLAMP on the bent phase) |
| Sub sine/square; noise with a tilt around 800 Hz | same |
| 24 dB low-pass, or band-pass 36 dB/oct mixed with some 12 dB low-pass | state-variable, level-dependent damping |
| Two envelopes per voice; loop down to 32.7 Hz at C1; key tracking; clock | same |
| Five LFOs, 0.064 to 4.8 Hz and 1.02 to 65.4 Hz, "Volcano" shape | same |
| Shared effects follow the highest or lowest of the five LFOs | same |
| Glide at constant rate, about 10 % longer going down | same |
| Rotation forward / backward / random; staccato / legato / mono unison; grace period | same |
| Stereo drive with a scooped tone, digital plate | soft clip with scoop, 8-line feedback network |
| Pressure: more pitch character, or a cluster around voice 3 | our own intervals |

The eight characters are Haze, Magma, Tremor, Ember, Ash, Scree, Dusk and Ruins.

## Our own readings

- There are no published figures for such "character" sliders. Ranges are ours; at maximum: Haze 1.36 semitones between
  voices, Magma 61 cents, Tremor 109 cents, Ember 400 cents, Ash 18.7 dB.
- The character sliders are **global**, with every voice moving at random on its own. The per-voice grid (5 x 8) is
  our addition: it is what the request asked for.

## Left out

External audio inputs, the preset rows, swing, one MIDI channel per voice (multi-mono), MIDI out.

## Lessons kept

- The first bank was far too dark (cutoff 50 is about 600 Hz). Cutoffs were reset against the measured energy above 2 kHz.
- A plate that is balanced on noise can still lean several dB on a steady note. Each side now hears all eight lines and
  the tail is centred below 260 Hz. Some lean per note remains, as in any stereo reverb.
