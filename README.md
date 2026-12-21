# Magmaz

![Magmaz](docs/screenshots/magmaz.png)

A five-voice rotating polysynth for Akai MPC standalone. Every key press goes to the next voice, and the five voices
are not the same: each can have its own waveform, octave, level and its own amount of the eight "character" controls.
A part never repeats in quite the same way, and a chord is five slightly different instruments.

It is an independent design with its own code and its own names. It is not a circuit model of any other synthesizer.

## Status

**0.1.0, first release.** Built and tested on a computer, and tested on an MPC Key 61 (MPC OS 3.11.0.12). It has the 3D
volcanic basalt skin, the live Caldera five-voice display, the Sounds mode tile and the Track Edit icon. Not tested on
other MPC models.

## The eight characters

| Control | What it does to each voice |
|---|---|
| **Haze** | a new random detune at every key press |
| **Magma** | slow pitch wander |
| **Tremor** | fast, nervous pitch wander |
| **Ember** | sudden drops in pitch, like damaged tape |
| **Ash** | the level and the filter crackle and dip, with puffs of noise |
| **Scree** | random envelope times at every key press |
| **Dusk** | spreads the voices: 2 and 4 to the left, 3 and 5 to the right, 1 in the middle |
| **Ruins** | wavefolder |

The knobs on the LAVA page act on all five voices. The **GRID** pages add to or subtract from them voice by voice, so
voice 5 can be a wreck while the other four behave. In the grid, the Dusk column is simply that voice's pan.

## Voice modes

| Mode | What it does |
|---|---|
| Forward / Backward / Random | polyphonic: forward, backward, or any voice but the last one |
| Staccato / Legato | unison: the five voices are shared out between the keys held |
| Mono | all five voices on one note |

*Reset* starts the rotation again at voice 1 when all keys are up. *Grace* gives a rolled chord a moment
to arrive before unison shares out the voices.

## Pages (six function keys, ten pages + MPE)

| Key | Page | Controls |
|---|---|---|
| 1 | LAVA | the Caldera five-voice live eruption display (voice meters, active lamps, wave glyphs, rotation mode), all eight characters, cutoff, resonance, voice mode, level, and MPE button |
| 2 | VOICES / SOURCE | Voices 1–5 (level, octave, wave, active), osc/sub mix, noise, phase bend, Ruins pre/post, filter type & key track, tune & drift |
| 3 | ENV | amp and mod envelopes, looping (up to audio rate), key tracking and tempo clock |
| 4 | MOD | five per-voice LFOs (including Volcano shape), clock/retrig, and aligned Env & LFO modulation depths |
| 5 | FX / PLAY | scooped stereo drive, eight-line plate reverb, LFO to FX; glide, bend, reset, grace, touch expression, velocity and vibrato |
| 6 | GRID 1-2 / GRID 3-4 / GRID 5 | per-voice character trims (5 × 8 grid) and on-panel character guide |
| — | MPE | standard MPE settings (sub-page of LAVA via the MPE button) |

Waves: square, saw, shark tooth, triangle, sine. *Phase* bends any of them. There are 32 programs; *Init Voice* is a
plain start. 131 sound parameters (every one on a page), 5 live voice meter display parameters, plus 12 MPE parameters
(148 total).

## Artwork and browser images

- **Skin:** matte volcanic basalt panel, charred redwood-cedar cheeks, forged rose-copper knob collars and Caldera
  bezel, warm obsidian glass read-outs lit in molten orange-amber phosphor, and the Greasy.wtf mark in the header
  (`tools/panel_geom.py`, `tools/panel_paint.py`, `tools/render_plates.py`, `tools/art.py`, `tools/make_skin.py`).
- **Browser images:** `browser_images/soundsmode.png` (270 × 110 volcanic caldera tile with five glowing magma plumes
  over basalt peaks, keeping clear of the MPE badge) and `browser_images/trackedit.png` (64 × 64 round volcanic icon
  with white Track Edit arrow).

**MPE:** turn it on for the track in the MPC's MPE settings. Press and Slide have selectable destinations.
**Touch Chars** turned up lets pressure pour in the four pitch characters; turned down, it pulls voices 1, 2, 4 and 5
apart into a chord around voice 3.

## Install

Needs MPC OS 3.10.1 or later. Copy `GreasyCratez - VST - Magmaz` into a `VST2 Plugins` folder on a drive, then turn on
Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support. It is an instrument, so it does
not run on the MPC Sample.

## Processor load

On the development PC, 1.7 to 2.5 % of one core with everything switched on, in the middle of the other GreasyCratez
synths on the same test. The MPC's processor is several times slower; a precise figure on the MPC has not been measured.

## Build

`python tools/build_all.py` (needs the MPC Plugin SDK; set `MPC_SDK` if this folder is outside it).
Design notes and sources: [docs/DESIGN.md](docs/DESIGN.md).

## Changes

- **0.1.0**: first public release.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez).

## Licence

MIT (see [LICENSE](LICENSE)). Copyright (c) 2026 GreasyCratez.
