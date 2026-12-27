"""Magmaz skin: the live parts on top of the 3D rendered volcanic basalt instrument.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

The thirteen pages are 3D plates baked once with Blender (tools/panel_paint.py, then tools/render_plates.py ->
tools/chassis/, checked in). This script needs only Pillow + NumPy and writes skins/ (TUI.json, Q-Links.json,
PNGs) and docs/skin-preview/*.png:

  knobs      the plate holds the 3D knurled knob + forged copper collar; one film strip holds its engraved white
             pointer (shared knob_indent_line.py, tilted to match the plate camera)
  read-outs  the plate holds the obsidian glass; a subtle molten glow wash sits under the live Label, plus a
             glowing phosphor icon for choice parameters (waves, filter, LFO shape, rotation mode)
  Caldera    LAVA's volcanic chamber viewport: five 16-frame molten lava plumes driven by V1..V5 Meter, subtle
             animated rising embers, five active voice lamps (V1..V5 On), five live waveform glyphs (V1..V5 Wave),
             and the live Voice Mode name + glyph

  PATTERN    SEQ's glass: every step's pitch, strength, time and gate, and the step that plays (Seq Step)

Six function keys across thirteen pages (the SDK adds the MPE page as LAVA's sub-tab 1); every page in strict vertical
Q-Link columns (top knob = top control). All coordinates come from tools/panel_geom.py.
"""
import argparse
import json
import os
import sys
from pathlib import Path
from PIL import Image, ImageDraw

here = Path(__file__).resolve().parent
sdk = Path(os.getenv("MPC_SDK", here.parents[2]))
sys.path.insert(0, str(sdk / "tools"))
from gen_ui import (  # noqa: E402
    Obj, obj, entry, component_definition as comp, action, knob_filmstrip_data,
    overlay_component, knob_overlay_data, dump_json,
)
import art, gc_mark  # noqa: E402, F401  (gc_mark is stamped by panel_paint.py)
import panel_geom as G  # noqa: E402
from knob_indent_line import indent_line_strip  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("params", type=Path)
ap.add_argument("out", type=Path)
ap.add_argument("--preview", type=Path, required=True)
args = ap.parse_args()
for path in (args.out, args.preview):
    path.mkdir(parents=True, exist_ok=True)

P = json.loads(args.params.read_text(encoding="utf-8"))["params"]
PMAP = G.param_map(P)
CHASSIS = here / "chassis"
PTR = json.loads((CHASSIS / "pointer.json").read_text(encoding="utf-8"))
PHOSPHOR = art.PHOSPHOR
KNOB_BOX = 72
POINTER_FRAMES = 101
VALUE_SIZE = 28

# Live preview meter levels: an arpeggio/chord mid-rotation across the five volcanic chambers!
SHOW = {
    PMAP["V1 Meter"]["index"]: 0.80,
    PMAP["V2 Meter"]["index"]: 0.54,
    PMAP["V3 Meter"]["index"]: 0.96,
    PMAP["V4 Meter"]["index"]: 0.34,
    PMAP["V5 Meter"]["index"]: 0.68,
}


def handle(i):
    return "Parameter %d" % i


def rect(*v):
    return " ".join(str(int(round(x))) for x in v)


def argb(c):
    return "ff%02x%02x%02x" % tuple(c[:3])


def norm(i):
    return SHOW.get(i, P[i]["default"])


assets = {}
defs = {"knob overlay": overlay_component("KnobOverlay", knob_overlay_data(False), "ff120e0e")}
tabs, links, touch = [], [], []
ACTS = [
    action("Mouse Down", "Q-Link", "Data", ""),
    action("Double Click", "Show Overlay", "Data", "knob overlay"),
    action("Enter Pressed", "Show Overlay", "Data", "knob overlay"),
]


def asset(name, make):
    if name not in assets:
        assets[name] = make()
    return name


def frame_of(name, frames, v):
    im = assets[name]
    h = im.height // frames
    f = min(frames - 1, max(0, int(round(v * (frames - 1)))))
    return im.crop((0, f * h, im.width, (f + 1) * h))


def value_label(col, size, just="left"):
    return obj(
        ("version", 1),
        ("textStyle", obj(
            ("version", 1),
            ("font", obj(("version", 1), ("name", "Titillium Web"), ("style", "SemiBold"), ("height", float(size)))),
            ("colour", argb(col)),
            ("justification", just + " verticallyCentred"),
            ("case", "Original"),
        )),
        ("type", "Value"),
        ("handleName", "Data"),
    )


def focus(w, h, col):
    return entry("focus", "Focus", obj(
        ("version", 1), ("backgroundColour", "10ffffff"), ("outlineColour", argb(col)),
        ("backgroundInset", 1.0), ("outlineThickness", 2.0),
    ), rect(0, 0, w, h), "No", "Show", "WhenFocussed")


def film(file, frames, animated=False):
    pairs = [("version", 2), ("imageType", "FilmStrip"), ("colour", "0"),
             ("image", file), ("numFrames", frames), ("handleName", "Data")]
    if animated:
        pairs.append(("animated", True))
    return Obj(pairs)


def picture(name, file, frames, i, x, y, show=None):
    """A film strip driven by parameter i (non-interactive); show = its value in the offline preview."""
    im = assets[file]
    w, h = im.width, im.height // frames
    kids.append(entry(name, "Image", film(file, frames), rect(x, y, w, h),
                      "No", "Show", "Always", remap=[("Data", handle(i))]))
    fg.alpha_composite(frame_of(file, frames, norm(i) if show is None else show), (int(x), int(y)))


def loop(name, file, frames, x, y, tick=7):
    """A self-running ambient film strip (needs a valid handle: parameter 0 is always present)."""
    im = assets[file]
    w, h = im.width, im.height // frames
    kids.append(entry(name, "Image", film(file, frames, True), rect(x, y, w, h),
                      "No", "Show", "Always", remap=[("Data", handle(0))]))
    fg.alpha_composite(im.crop((0, (tick % frames) * h, w, (tick % frames + 1) * h)), (int(x), int(y)))


def pointer_strip():
    """The knob cap's bright ivory line, tilted to match the orthographic Blender camera."""
    c = KNOB_BOX / 2.0
    return indent_line_strip(
        KNOB_BOX, POINTER_FRAMES, (c, c + PTR["dy"]), (PTR["rx"], 0), (0, -PTR["ry"]),
        sweep=G.SWEEP, rho=(0.16, 0.95), width=0.19, depth=1.0, paint=(252, 246, 238),
    )


def glow_window(q):
    """Obsidian read-out glass with warm molten ember backlight, shaded at the top rim."""
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    wash = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(wash)
    for y in range(h):
        t = y / (h - 1.0)
        d.line([0, y, w, y], fill=(120, 42, 16, int(18 + 38 * t)))
    d.line([0, 0, w, 0], fill=(0, 0, 0, 128))
    d.line([0, 1, w, 1], fill=(0, 0, 0, 64))
    bg.alpha_composite(wash, (x0, y0))


def live_text(x, y, w, h, s, size, col, just="left"):
    """Preview approximation of the MPC's own live value Label."""
    ax = x + w if just == "right" else (x + w / 2 if just == "centred" else x)
    anc = ("r" if just == "right" else ("m" if just == "centred" else "l")) + "m"
    ImageDraw.Draw(fg).text((ax, y + h / 2), s, font=art.font(int(round(size * 0.72)), "bold"), fill=col, anchor=anc)


def cell(par, q):
    """One knob cell: touching anywhere selects its Q-Link column, dragging the knob turns it."""
    i = par["index"]
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    p = G.parts(q)
    kx, ky = p["knob"]
    wx0, wy0, wx1, wy1 = p["window"]
    kind = G.ICONS.get(par["name"])
    file = asset("pointer.png", pointer_strip)
    text_w = wx1 - wx0 - 14 - (42 if kind else 0)
    key = "cell %d %d %d" % (w, h, text_w)
    if key not in defs:
        defs[key] = comp(ACTS, [
            focus(w, h, PHOSPHOR),
            entry("knob", "Knob", knob_filmstrip_data(file, POINTER_FRAMES),
                  rect(kx - x0 - KNOB_BOX / 2, ky - y0 - KNOB_BOX / 2, KNOB_BOX, KNOB_BOX), "No", "Show", "Always"),
            entry("value", "Label", value_label(PHOSPHOR, VALUE_SIZE),
                  rect(wx0 - x0 + 9, wy0 - y0, text_w, wy1 - wy0), "No", "Show", "Always"),
        ], "00000000")
    kids.append(entry(par["name"], key, obj(("version", 1), ("handleName", "Data")),
                      rect(x0, y0, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(i))]))
    touch.append((len(tabs), par["name"], x0, y0, w, h))
    glow_window(p["window"])
    disp = (par["display"] + " " + (par.get("label") or "")).strip()
    live_text(wx0 + 9, wy0, text_w, wy1 - wy0, disp, VALUE_SIZE, PHOSPHOR)
    fg.alpha_composite(frame_of(file, POINTER_FRAMES, norm(i)), (int(kx - KNOB_BOX / 2), int(ky - KNOB_BOX / 2)))
    if kind:
        n = len(par["choices"])
        file2 = asset("icon_%s.png" % kind, lambda k=kind: art.icons(k, 38, PHOSPHOR))
        picture(par["name"] + " icon", file2, n, i, wx1 - 42, wy0 + (wy1 - wy0 - 38) // 2)


def begin(name):
    global bg, fg, kids
    bg = Image.open(CHASSIS / ("plate_%s.png" % G.plate_slug(name))).convert("RGBA")
    assert bg.size == (G.W, G.H)
    fg = Image.new("RGBA", bg.size)
    kids = []


def qmap(groups):
    q = {13 + c - 4 * r: v for c, col in enumerate(groups) for r, v in enumerate(col)}
    return Obj(("Q-Link %d" % n, q.get(n, -1)) for n in range(1, 17))


def finish(name, groups, boxes):
    num = len(tabs)
    _, key, sub = G.TABS[num]
    assert G.TABS[num][0] == name
    file = "page_%d.png" % num
    assets[file] = bg.convert("RGB")
    tabs.append(obj(
        ("version", 1), ("tabName", name), ("fnKeyIndex", key), ("fnKeySubIndex", sub),
        ("componentDefinition", comp([], kids, "ff120e0e", bg_image=file)),
        ("qlinkBoundsData", boxes),
    ))
    links.append(obj(("Tab", key + 1), ("SubTab", sub + 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))
    im = bg.copy()
    im.alpha_composite(fg)
    slug_name = "%d-%s" % (num + 1, name)
    im.convert("RGB").save(args.preview / (slug_name + ".png"))
    d = ImageDraw.Draw(im)
    for b in boxes:
        x, y, w, h = map(int, b.split())
        d.rounded_rectangle((x, y, x + w, y + h), 6, outline=(255, 138, 60), width=2)
    im.convert("RGB").save(args.preview / (slug_name + " (Q-Link frames).png"))


def caldera_window():
    """Behind LAVA's copper-framed glass: five erupting volcanic voice chambers, drifting embers,
    active voice ember lamps, live voice waveforms, and the current rotation mode."""
    gx0, gy0, gx1, gy1 = G.LAMP_GLASS
    bg.alpha_composite(art.field(), (gx0, gy0))

    # Subtle ambient rising volcanic sparks
    ex, ey, _, _ = G.EMBER_BOX
    loop("embers", asset("embers.png", art.ember_strip), art.EMBER_FRAMES, gx0 + ex, gy0 + ey, tick=9)

    # Five live molten voice plumes (V1..V5 Meter)
    plume = asset("plume.png", art.plume_strip)
    on_led = asset("voice_on.png", art.voice_on_strip)
    mwave = asset("mini_wave.png", art.mini_wave_strip)
    for v, vx in enumerate(G.VENT_X, 1):
        picture("V%d plume" % v, plume, art.LEVEL_FRAMES, PMAP["V%d Meter" % v]["index"],
                gx0 + vx - G.PLUME_W // 2, gy0 + G.PLUME_Y)
        picture("V%d lamp" % v, on_led, 2, PMAP["V%d On" % v]["index"],
                gx0 + vx - 14, gy0 + G.LED_Y)
        picture("V%d wave" % v, mwave, 5, PMAP["V%d Wave" % v]["index"],
                gx0 + vx - G.MWAVE_W // 2, gy0 + G.MWAVE_Y)

    # Live Voice Mode label + glyph in the top-right telemetry bar
    mode_p = PMAP["Voice Mode"]
    mx, my, mw, mh = G.MODE_LBL
    if "mode label" not in defs:
        defs["mode label"] = comp([], [
            entry("value", "Label", value_label(PHOSPHOR, 26, "right"), rect(0, 0, mw, mh), "No", "Show", "Always"),
        ], "00000000")
    kids.append(entry("mode read", "mode label", obj(("version", 1), ("handleName", "Data")),
                      rect(gx0 + mx, gy0 + my, mw, mh), "No", "Show", "Always",
                      remap=[("Data", handle(mode_p["index"]))]))
    live_text(gx0 + mx, gy0 + my, mw, mh, mode_p["display"], 26, PHOSPHOR, "right")
    mode_ico = asset("icon_mode.png", lambda: art.icons("mode", 38, PHOSPHOR))
    picture("mode glyph", mode_ico, len(mode_p["choices"]), mode_p["index"],
            gx0 + G.MODE_ICO[0], gy0 + G.MODE_ICO[1])


# The pattern the offline preview of SEQ shows (0..1 per step): pitch, strength, time, gate; step 5 plays.
DEMO = ((0.5, 0.65, 0.75, 0.56, 0.81, 0.75, 0.65, 0.29), (1, 0.6, 0.85, 0.5, 0.93, 0.6, 0.8, 0.66),
        (0.7, 0.3, 0.5, 0.2, 0.75, 0.4, 0.6, 0.5), (0, 0, 1 / 3.0, 0, 0, 2 / 3.0, 0, 1))


def pattern_window():
    """SEQ: the three rows as bars, the gate glyphs and the running light, all live."""
    gx, gy = G.SEQ_GLASS[:2]
    bg.alpha_composite(art.seq_field(), (gx, gy))
    inset = (G.SEQ_STEP - G.SEQ_BAR_W) // 2
    rows = (("Pitch", "seq_pitch.png", art.seq_pitch_strip, 25, G.SEQ_PITCH[0]),
            ("Strength", "seq_strength.png", art.seq_strength_strip, 16, G.SEQ_STR[0]),
            ("Time", "seq_time.png", art.seq_time_strip, 17, G.SEQ_TIME[0]),
            ("Gate", "seq_gate.png", lambda: art.icons("gate", 28, PHOSPHOR), 4, G.SEQ_GATE_Y))
    for s in range(8):
        x = gx + G.SEQ_STEP * s
        for k, (row, file, make, frames, y) in enumerate(rows):
            picture("S%d %s bar" % (s + 1, row), asset(file, make), frames, PMAP["S%d %s" % (s + 1, row)]["index"],
                    x + (2 if row == "Gate" else inset), gy + y, DEMO[k][s])
        lamp = asset("seq_lamp_%d.png" % (s + 1), lambda n=s + 1: art.step_lamp_strip(n, (28, 14)))
        picture("S%d lamp" % (s + 1), lamp, 9, PMAP["Seq Step"]["index"], x + 2, gy + G.SEQ_LAMP_Y, 5 / 8.0)


def page(name):
    begin(name)
    if name == "LAVA":
        caldera_window()
    if name == "SEQ":
        pattern_window()
    groups, boxes = [], []
    for caption, (fx0, fy0, fx1, fy1), col in G.columns(name, PMAP):
        for par, q in col:
            cell(par, q)
        if caption.startswith("STEP "):
            n = int(caption[5:])
            lamp = asset("step_lamp_%d.png" % n, lambda k=n: art.step_lamp_strip(k, G.STEP_LAMP))
            picture("step %d lamp" % n, lamp, 9, PMAP["Seq Step"]["index"], *G.step_lamp(fx0, fx1), 3 / 8.0)
        groups.append([par["index"] for par, _ in col])
        boxes.append(rect(fx0 + 3, G.ROW0 - 3, fx1 - fx0 - 6, G.PITCH * (len(col) - 1) + G.CELL_H + 6))
    finish(name, groups, boxes)


for name in G.PAGES:
    page(name)
art.tile_art().save(args.params.parent / "tile_art.png")

# Program Mode Q-Links (4 vertical columns of 4 = 16 knobs):
# PITCH LIFE, TEXTURE, FILTER & MODE, ENV & OUT.
PROGRAM_MODE = [
    ["Haze", "Magma", "Tremor", "Ember"],
    ["Ash", "Scree", "Dusk", "Ruins"],
    ["Cutoff", "Reso", "Env Cutoff", "Voice Mode"],
    ["Attack", "Release", "Rev Mix", "Level"],
]

# ---- sanity checks ------------------------------------------------------------------------------------------
for a in range(len(touch)):
    for b in range(a + 1, len(touch)):
        ta, na, ax, ay, aw, ah = touch[a]
        tb, nb, bx, by, bw, bh = touch[b]
        if ta == tb and ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah:
            sys.exit("touch areas overlap on page %d: %s / %s" % (ta + 1, na, nb))

# Every sound parameter (before V1 Meter) must be placed on a page!
sound_end = PMAP["V1 Meter"]["index"]
seq_first = PMAP["Seq Run"]["index"]
controls = P[:sound_end] + P[seq_first:PMAP["Seq Step"]["index"]]
placed = {n for _, n, *_ in touch}
missing = [p["name"] for p in controls if p["name"] not in placed]
assert not missing, "not on any page: %s" % missing
assert len(tabs) == len(G.TABS)

total = 0
for name, im in assets.items():
    im.save(args.out / name, optimize=True)
    if not name.startswith("page_"):
        total += im.width * im.height * 4
print("skin: %d images, film strips and pictures unpack to %.1f MB (pages %.1f MB)" %
      (len(assets), total / 1e6, len(tabs) * 1280 * 628 * 4 / 1e6))

# Replacement strings for choice and bool parameters
strings = [obj(("key", handle(p["index"])), ("value", p["choices"]))
           for p in controls if p["choices"]]
info = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(
    ("version", 1),
    ("componentDefinitions", obj(
        ("version", 2), ("importFiles", []),
        ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs.items()]),
    )),
    ("replacementStrings", strings),
    ("info", info),
    ("tabs", tabs),
)
q = obj(
    ("version", 4),
    ("info", info),
    ("Screen Mode Q-Links", obj(("version", 4), ("map", links))),
    ("Program Mode Q-Links", qmap([[PMAP[n]["index"] for n in col] for col in PROGRAM_MODE])),
)
for fn, data in (("TUI", obj(("pageData", tui))), ("Q-Links", q)):
    (args.out / (fn + ".json")).write_text(dump_json(data) + "\n", encoding="utf8")
