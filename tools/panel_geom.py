"""panel_geom.py - where everything sits on Magmaz's thirteen pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py), the artwork (art.py) and the skin
(make_skin.py) all read this one file, so the art, the hardware and the touch areas cannot drift apart.

The camera is orthographic and tilted TILT degrees, so a rectangle on the panel stays a rectangle on the screen
and a point on the panel's top lands exactly where it is written here. Only standing parts shift upwards, by
height * sin(TILT) * PPU pixels.

The instrument: a matte volcanic basalt panel between two charred redwood-cedar cheeks, forged copper-bronze trim.
Every Q-Link column is a printed frame with a warm ash-ivory header tab; inside sit up to four cells, each a
3D knurled knob on the left, its name in silkscreen print and its live value in a recessed dark obsidian glass
read-out lit in molten orange-amber phosphor. LAVA opens with the Caldera viewport on the left: five live molten
voice chambers that erupt as each voice rotates, plus each voice's active lamp, live waveform glyph and the
current rotation mode.
"""
import json
import math
from pathlib import Path

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))   # a circle on the panel is this much flatter on the screen
PANEL_Z = 0.42                      # top of the panel over the chassis
CHEEK = 36                          # each charred cedar cheek, in screen pixels
KNOB = (0.33, 0.37)                 # skirt radius and height, in units (1 unit = PPU pixels)
CAP = 0.56                          # cap radius, in skirt radii
SWEEP = 270.0                       # knob travel in degrees, centred on 12 o'clock

HEADER_Y = 32                       # centre line of header print
COL_TOP, COL_BOT = 64, 620          # column printed frame
TAB_H = 26                          # column header tab height
ROW0, PITCH, CELL_H = 98, 129, 124
WIN_H = 42                          # read-out glass height

# Thirteen pages across six function keys (the MPC key bar never pages). The sequencer (0.2.0) sits behind MOD: every
# page of 0.1.0 kept its key and its place.
# The SDK adds the MPE settings page automatically as sub-tab 1 under LAVA (fnKey 0, sub 1).
TABS = [
    ("LAVA",     0, 0),
    ("VOICES",   1, 0),
    ("SOURCE",   1, 1),
    ("ENV",      2, 0),
    ("MOD",      3, 0),
    ("SEQ",       3, 1),
    ("STEPS 1-4", 3, 2),
    ("STEPS 5-8", 3, 3),
    ("FX",       4, 0),
    ("PLAY",     4, 1),
    ("GRID 1-2", 5, 0),
    ("GRID 3-4", 5, 1),
    ("GRID 5",   5, 2),
]
PAGES = [t[0] for t in TABS]

# Page layouts: page name -> list of (column caption, [exact parameter names from build/params.json]).
# Vertical Q-Link columns of four, knobs before switches. All 131 sound and 44 sequencer parameters are placed once.
LAYOUT = {
    "LAVA": [
        ("PITCH LIFE", ["Haze", "Magma", "Tremor", "Ember"]),
        ("TEXTURE",    ["Ash", "Scree", "Dusk", "Ruins"]),
        ("VOICE",      ["Cutoff", "Reso", "Voice Mode", "Level"]),
    ],
    "VOICES": [
        ("VOICE 1", ["V1 Level", "V1 Octave", "V1 Wave", "V1 On"]),
        ("VOICE 2", ["V2 Level", "V2 Octave", "V2 Wave", "V2 On"]),
        ("VOICE 3", ["V3 Level", "V3 Octave", "V3 Wave", "V3 On"]),
        ("VOICE 4", ["V4 Level", "V4 Octave", "V4 Wave", "V4 On"]),
    ],
    "SOURCE": [
        ("VOICE 5",       ["V5 Level", "V5 Octave", "V5 Wave", "V5 On"]),
        ("SUB & OSC",     ["Osc Level", "Sub Level", "Sub Wave", "Sub Octave"]),
        ("NOISE & SHAPE", ["Noise", "Noise Color", "Phase", "Ruins Pos"]),
        ("FILTER & TUNE", ["Filter", "Key Track", "Tune", "Key Drift"]),
    ],
    "ENV": [
        ("AMP ENV",     ["Attack", "Decay", "Sustain", "Release"]),
        ("MOD ENV",     ["Mod Attack", "Mod Decay", "Mod Sustain", "Mod Rel"]),
        ("AMP & CLOCK", ["Amp Track", "Amp Loop", "Env Clock"]),
        ("MOD OPTIONS", ["Mod Track", "Mod Loop"]),
    ],
    "MOD": [
        ("LFO",       ["LFO Rate", "LFO Shape", "LFO Track", "LFO Range"]),
        ("LFO SYNC",  ["Env LFO", "LFO Clock", "LFO Retrig"]),
        ("ENV DEPTH", ["Env Cutoff", "Env Phase", "Env Ruins", "Env Dusk"]),
        ("LFO DEPTH", ["LFO Cutoff", "LFO Phase", "LFO Ruins", "LFO Dusk"]),
    ],
    "SEQ": [
        ("RUN",       ["Seq Run", "Seq Rate", "Seq Steps", "Seq Order"]),
        ("INFLUENCE", ["Str Amount", "Str Cutoff", "Str Decay", "Time Amount"]),
        ("FEEL",      ["Seq Gate", "Seq Swing", "Time Fit", "Seq Voices"]),
    ],
    "STEPS 1-4": [
        ("STEP 1", ["S1 Pitch", "S1 Strength", "S1 Time", "S1 Gate"]),
        ("STEP 2", ["S2 Pitch", "S2 Strength", "S2 Time", "S2 Gate"]),
        ("STEP 3", ["S3 Pitch", "S3 Strength", "S3 Time", "S3 Gate"]),
        ("STEP 4", ["S4 Pitch", "S4 Strength", "S4 Time", "S4 Gate"]),
    ],
    "STEPS 5-8": [
        ("STEP 5", ["S5 Pitch", "S5 Strength", "S5 Time", "S5 Gate"]),
        ("STEP 6", ["S6 Pitch", "S6 Strength", "S6 Time", "S6 Gate"]),
        ("STEP 7", ["S7 Pitch", "S7 Strength", "S7 Time", "S7 Gate"]),
        ("STEP 8", ["S8 Pitch", "S8 Strength", "S8 Time", "S8 Gate"]),
    ],
    "FX": [
        ("DRIVE",     ["Drive", "Drive Mix", "FX Color"]),
        ("PLATE",     ["Rev Amount", "Rev Mix"]),
        ("LFO TO FX", ["LFO DrvMix", "LFO RevMix", "LFO FX Amt", "LFO Color"]),
    ],
    "PLAY": [
        ("ROTATION", ["Glide", "Bend Range", "Reset", "Grace"]),
        ("TOUCH",    ["Touch Chars", "Touch Cut", "Touch LFO"]),
        ("DYNAMICS", ["Vel Level", "Vel Cutoff", "Vibrato"]),
    ],
    "GRID 1-2": [
        ("V1 PITCH",   ["V1 Haze", "V1 Magma", "V1 Tremor", "V1 Ember"]),
        ("V1 TEXTURE", ["V1 Ash", "V1 Scree", "V1 Pan", "V1 Ruins"]),
        ("V2 PITCH",   ["V2 Haze", "V2 Magma", "V2 Tremor", "V2 Ember"]),
        ("V2 TEXTURE", ["V2 Ash", "V2 Scree", "V2 Pan", "V2 Ruins"]),
    ],
    "GRID 3-4": [
        ("V3 PITCH",   ["V3 Haze", "V3 Magma", "V3 Tremor", "V3 Ember"]),
        ("V3 TEXTURE", ["V3 Ash", "V3 Scree", "V3 Pan", "V3 Ruins"]),
        ("V4 PITCH",   ["V4 Haze", "V4 Magma", "V4 Tremor", "V4 Ember"]),
        ("V4 TEXTURE", ["V4 Ash", "V4 Scree", "V4 Pan", "V4 Ruins"]),
    ],
    "GRID 5": [
        ("V5 PITCH",   ["V5 Haze", "V5 Magma", "V5 Tremor", "V5 Ember"]),
        ("V5 TEXTURE", ["V5 Ash", "V5 Scree", "V5 Pan", "V5 Ruins"]),
    ],
}

SUBTITLE = {
    "LAVA":     "five rotating voices, each with its own volcanic life",
    "VOICES":   "voices 1 to 4: level, octave, waveform and gate",
    "SOURCE":   "voice 5, sub oscillator, noise, phase bend and filter",
    "ENV":      "amp and mod envelopes with looping and tempo clock",
    "MOD":      "five per-voice LFOs and modulation depths",
    "SEQ":       "hold a key: eight steps through the five voices",
    "STEPS 1-4": "pitch, strength, time and gate of steps 1 to 4",
    "STEPS 5-8": "pitch, strength, time and gate of steps 5 to 8",
    "FX":       "scooped stereo drive, eight-line plate and LFO routing",
    "PLAY":     "rotation, glide, touch expression and velocity",
    "GRID 1-2": "per-voice character trims for voices 1 and 2",
    "GRID 3-4": "per-voice character trims for voices 3 and 4",
    "GRID 5":   "voice 5 character trims and the eight characters",
}

# Helpful hardware panel notes on columns with fewer than four controls (or free columns).
NOTES = {
    "ENV": [
        (2, ["Loop runs either envelope", "up to audio rate (C1) for", "growling AM and FM tones."]),
        (3, ["Tempo Sync locks Attack,", "Decay and Release to the", "MPC clock.", "",
             "Release at 100 holds for", "an hour: instant drone."]),
    ],
    "MOD": [
        (1, ["Five independent LFOs,", "one per voice. Volcano", "rises in uneven eruptions."]),
    ],
    "FX": [
        (0, ["Color tilts both the drive", "scoop and the plate tone."]),
        (1, ["Eight-line stereo plate", "with low-end focus and", "lush volcanic tails."]),
        (3, ["LFO ROUTING",
             "Each voice runs its own", "LFO at its own phase.", "",
             "For shared FX, turning", "an LFO depth positive", "follows the HIGHEST of", "the five LFOs.", "",
             "Turning it negative", "follows the LOWEST LFO", "instead."]),
    ],
    "PLAY": [
        (1, ["Touch Chars up pours in", "pitch chaos; down pulls", "voices into a chord."]),
        (2, ["Mod wheel adds vibrato", "on top of each voice's", "own pitch wander."]),
        (3, ["MPE & ROTATION",
             "Reset returns rotation to", "Voice 1 when all keys", "are released.", "",
             "Grace gives rolled chords", "a moment before unison", "splits the five voices.", "",
             "MPE gives every note its", "own bend, press and slide.", "Open MPE on the LAVA page."]),
    ],
    "GRID 5": [
        (2, ["CHARACTERS",
             "Haze: per-note detune.",
             "Magma: slow pitch drift.",
             "Tremor: nervous flutter.",
             "Ember: sudden tape dips.", "",
             "Ash: crackle and puffs.",
             "Scree: scattered env times.",
             "Dusk: stereo spread.",
             "Ruins: wavefolder."]),
        (3, ["THE VOICE GRID",
             "Every knob here adds to", "or subtracts from the", "global knob on LAVA.", "",
             "Make Voice 5 a wreck", "while Voices 1 to 4 stay", "clean and steady.", "",
             "Pan sets each voice's", "own left/right position", "inside the Dusk field."]),
    ],
}

# Short panel labels (dropping column words so names never crowd their cell).
SHORT_NAMES = {
    "Seq Run": "RUN",
    "Seq Rate": "RATE",
    "Seq Steps": "STEPS",
    "Seq Order": "ORDER",
    "Seq Gate": "GATE",
    "Seq Swing": "SWING",
    "Seq Voices": "VOICES",
    "Str Amount": "STRENGTH",
    "Str Cutoff": "STR > CUTOFF",
    "Str Decay": "STR > DECAY",
    "Time Amount": "TIME",
    "Voice Mode": "MODE",
    "Reso": "RESONANCE",
    "Noise Color": "NOISE TONE",
    "Ruins Pos": "RUINS POS",
    "Filter": "TYPE",
    "Key Track": "KEY TRACK",
    "Key Drift": "KEY DRIFT",
    "Sub Level": "SUB LEVEL",
    "Sub Wave": "SUB WAVE",
    "Sub Octave": "SUB OCTAVE",
    "Osc Level": "OSC LEVEL",
    "Mod Attack": "ATTACK",
    "Mod Decay": "DECAY",
    "Mod Sustain": "SUSTAIN",
    "Mod Rel": "RELEASE",
    "Amp Track": "KEY TRACK",
    "Amp Loop": "LOOP",
    "Env Clock": "TEMPO SYNC",
    "Mod Track": "KEY TRACK",
    "Mod Loop": "LOOP",
    "LFO Rate": "RATE",
    "LFO Shape": "SHAPE",
    "LFO Track": "KEY TRACK",
    "LFO Range": "RANGE",
    "Env LFO": "ENV TO RATE",
    "LFO Clock": "TEMPO SYNC",
    "LFO Retrig": "RETRIGGER",
    "Env Cutoff": "CUTOFF",
    "Env Phase": "PHASE",
    "Env Ruins": "RUINS",
    "Env Dusk": "DUSK",
    "LFO Cutoff": "CUTOFF",
    "LFO Phase": "PHASE",
    "LFO Ruins": "RUINS",
    "LFO Dusk": "DUSK",
    "Drive": "AMOUNT",
    "Drive Mix": "MIX",
    "FX Color": "COLOR",
    "Rev Amount": "SIZE",
    "Rev Mix": "MIX",
    "LFO DrvMix": "DRIVE MIX",
    "LFO RevMix": "REV MIX",
    "LFO FX Amt": "FX AMOUNT",
    "LFO Color": "COLOR",
    "Touch Chars": "CHARACTERS",
    "Touch Cut": "CUTOFF",
    "Touch LFO": "LFO RATE",
    "Vel Level": "VEL LEVEL",
    "Vel Cutoff": "VEL CUTOFF",
    "Bend Range": "BEND RANGE",
}

# Choice parameters that get a glowing phosphor icon on the right end of their glass read-out.
ICONS = {
    "Voice Mode": "mode",
    "V1 Wave": "wave",
    "V2 Wave": "wave",
    "V3 Wave": "wave",
    "V4 Wave": "wave",
    "V5 Wave": "wave",
    "Sub Wave": "subwave",
    "Filter": "filter",
    "LFO Shape": "lfo",
    **{"S%d Gate" % n: "gate" for n in range(1, 9)},
}

# ---- SEQ's right side: the pattern behind glass, its three rows drawn step by step -------------------------
SEQ_FRAME = (944, COL_TOP, 1236, COL_BOT)
SEQ_GLASS = (962, 104, 1218, 602)           # 256 x 498: eight steps of 32 px
SEQ_STEP = 32
SEQ_CAPTIONS = (("PITCH", 18), ("STRENGTH", 166), ("TIME", 314))
SEQ_PITCH, SEQ_STR, SEQ_TIME = (32, 114), (180, 114), (328, 80)      # (y, height) of each row
SEQ_GATE_Y, SEQ_LAMP_Y, SEQ_NUM_Y = 416, 450, 478
SEQ_BAR_W = 26
STEP_LAMP = (44, 14)                        # the lamp beside a STEPS column's header tab


def step_lamp(col_x0, col_x1):
    return (col_x1 - 14 - STEP_LAMP[0], COL_TOP + 8)

# ---- LAVA's left side: the Caldera volcanic chamber viewport ------------------------------------------------
LAMP_FRAME = (44, COL_TOP, 462, COL_BOT)    # outer printed frame ("CALDERA")
LAMP_GLASS = (62, 104, 444, 500)            # copper-framed dark obsidian glass pane
GW, GH = LAMP_GLASS[2] - LAMP_GLASS[0], LAMP_GLASS[3] - LAMP_GLASS[1]  # 382 x 396

# Coordinates inside LAMP_GLASS (origin = top-left of glass):
TOP_Y = 8                                   # top telemetry bar inside glass
TOP_H = 38
MODE_LBL = (116, TOP_Y, 202, TOP_H)         # live Voice Mode text (right-aligned)
MODE_ICO = (328, TOP_Y + 1)                 # live 38x38 Voice Mode glyph
RULE_TOP = 50
VENT_X = (46, 118, 191, 264, 336)           # 5 volcanic vents evenly spaced across 382 px
PLUME_W, PLUME_H = 64, 224                  # live 16-frame volcanic magma column per voice
PLUME_Y = 62                                # y = 62..286
EMBER_BOX = (12, 54, 358, 226)              # subtle animated ambient sparks over the caldera
RULE_BOT = 294
LED_Y = 304                                 # active voice ember pill (26x10)
VLAB_Y = 327                                # "V1".."V5" caption centre y
MWAVE_Y = 344                               # live mini waveform icon (40x32)
MWAVE_W, MWAVE_H = 40, 32

# Below the glass inside LAMP_FRAME:
HINT_Y = (549, 580)                         # printed Press / Slide hints
MPE_BUTTON = (326, 549)                     # SDK MPE button (120 x 32)


def plate_slug(page):
    return page.lower().replace(" ", "_").replace("-", "_")


def load_params(params_path=None):
    if params_path is None:
        params_path = Path(__file__).resolve().parents[1] / "build" / "params.json"
    data = json.loads(Path(params_path).read_text(encoding="utf-8"))
    return data["params"]


def param_map(params):
    return {p["name"]: p for p in params}


def is_bipolar(p):
    if p.get("min") is not None and p["min"] < 0:
        return True
    name = p["name"]
    if name in ("Tune",) or name.endswith(" Pan"):
        return True
    return False


def short(name):
    if name in SHORT_NAMES:
        return SHORT_NAMES[name]
    if len(name) > 3 and name[0] == "V" and name[1] in "12345" and name[2] == " ":
        tail = name[3:]
        return "ACTIVE" if tail == "On" else tail.upper()
    if len(name) > 3 and name[0] == "S" and name[1] in "12345678" and name[2] == " ":
        return name[3:].upper()
    return name.upper()


def columns_x(page):
    """(x of the first column, column width, gap)."""
    return (470, 250, 8) if page == "LAVA" else (44, 292, 8)


def cell_rect(page, c, r):
    x0, w, gap = columns_x(page)
    x = x0 + (w + gap) * c
    return (x + 5, ROW0 + PITCH * r, x + w - 5, ROW0 + PITCH * r + CELL_H)


def parts(cell):
    """Where a cell's parts sit: knob centre on the panel, name left-middle, read-out glass box."""
    x0, y0, x1, y1 = cell
    return dict(
        knob=(x0 + 50, y0 + 66),
        name=(x0 + 104, y0 + 36),
        window=(x0 + 100, y0 + 56, x1 - 5, y0 + 56 + WIN_H),
    )


def columns(page, pmap):
    """[(caption, frame rectangle, [(param dict, cell rectangle)])] for a page's Q-Link columns."""
    x0, w, gap = columns_x(page)
    out = []
    for c, (caption, names) in enumerate(LAYOUT[page]):
        x = x0 + (w + gap) * c
        out.append((caption, (x, COL_TOP, x + w, COL_BOT), [(pmap[n], cell_rect(page, c, r)) for r, n in enumerate(names)]))
    return out


def cells(page, pmap):
    """Every knob cell on a page: (param dict, cell rectangle)."""
    return [q for _, _, col in columns(page, pmap) for q in col]


def notes(page):
    """(frame rectangle or None, title or None, x, first baseline y, lines) for each note block."""
    x0, w, gap = columns_x(page)
    n = len(LAYOUT[page])
    out = []
    for c, lines in NOTES.get(page, []):
        x = x0 + (w + gap) * c
        if c >= n:
            out.append(((x, COL_TOP, x + w, COL_BOT), lines[0], x + 16, COL_TOP + 58, lines[1:]))
        else:
            rows = len(LAYOUT[page][c][1])
            out.append((None, None, x + 16, ROW0 + PITCH * rows + 22, lines))
    return out
