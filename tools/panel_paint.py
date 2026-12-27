"""panel_paint.py - the silkscreen print on Magmaz's volcanic basalt panel, drawn from code.

    python tools/panel_paint.py [page ...]   writes tools/chassis/print_<slug>.png (3 x screen pixels)

Warm volcanic-ash ivory ink on matte basalt obsidian: the Greasy.wtf mark and the MAGMAZ wordmark in the header,
a thin rounded frame with a warm ivory header tab round every Q-Link column, calibrated scale marks round every
knob (with molten lava-orange 12 o'clock ticks on bipolar trims), crisp parameter labels, plain-English notes,
and on LAVA the Caldera frame with Press / Slide hints. Original lettering; no maker's marks but our own.
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
PANEL = (16, 14, 15)          # matte volcanic basalt black
IVORY = (236, 228, 220)       # warm volcanic ash ink
SOFT = (164, 154, 148)        # pumice grey for subtitles, frames and notes
LAVA = (255, 118, 42)         # accent: molten lava orange
RULE = (64, 56, 54)           # subtle warm rule under the header
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {
        "semi": "BarlowSemiCondensed-SemiBold.ttf",
        "medium": "BarlowSemiCondensed-Medium.ttf",
        "black": "TitilliumWeb-Black.ttf",
        "bold": "TitilliumWeb-Bold.ttf",
    }[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=IVORY, anchor="lm", track=0.0, kind="semi"):
    """Draw text at screen pixel x, y. Returns width in screen pixels."""
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def measure(s, size, track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        return f.getlength(s) / S
    return sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)


def frame(d, box, title):
    """A thin rounded frame with a warm ivory header tab at top left, dark letters on light."""
    x0, y0, x1, y1 = box
    d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=9 * S, outline=SOFT, width=int(1.4 * S))
    w = measure(title, 19, 1.8)
    d.rounded_rectangle([x0 * S, y0 * S, (x0 + w + 30) * S, (y0 + G.TAB_H) * S], radius=9 * S, fill=IVORY)
    d.rectangle([x0 * S, (y0 + 12) * S, (x0 + 12) * S, (y0 + G.TAB_H) * S], fill=IVORY)
    d.rectangle([(x0 + w + 18) * S, y0 * S, (x0 + w + 30) * S, (y0 + 12) * S], fill=IVORY)
    text(d, x0 + 15, y0 + G.TAB_H / 2.0 - 0.5, title, 19, PANEL, "lm", 1.8)


def scale(d, x, y, bipolar, steps=0):
    """Scale marks round a knob: eleven (ends + middle longer), or one per discrete choice."""
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 9 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or (2 <= steps <= 9)
        r0, r1 = r + 5, r + (12 if major else 9.5)
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r0, r1)]
        col = LAVA if bipolar and n % 2 == 1 and i == n // 2 else IVORY if major else SOFT
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=col, width=int((2.2 if major else 1.5) * S))


def wordmark(d, x, y):
    """MAGMAZ: heavy, wide-set volcanic wordmark. Returns right edge."""
    return x + text(d, x, y, "MAGMAZ", 31, IVORY, "lm", 6.2, "black")


def header(im, d, page):
    gc_mark.stamp(im, 64 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, IVORY)
    x = wordmark(d, 182, G.HEADER_Y - 1) + 22
    d.line([x * S, (G.HEADER_Y - 14) * S, x * S, (G.HEADER_Y + 14) * S], fill=SOFT, width=int(1.4 * S))
    text(d, x + 20, G.HEADER_Y, G.SUBTITLE[page], 22, SOFT, "lm", 0.4, "medium")
    w = text(d, G.W - 74, G.HEADER_Y, page, 22, IVORY, "rm", 3.0)
    d.rounded_rectangle([(G.W - 74 - w - 30) * S, (G.HEADER_Y - 5) * S, (G.W - 74 - w - 14) * S, (G.HEADER_Y + 5) * S],
                        radius=5 * S, fill=LAVA)
    d.line([44 * S, 57 * S, (G.W - 44) * S, 57 * S], fill=RULE, width=int(1.2 * S))


def paint(page, pmap):
    im = Image.new("RGB", (G.W * S, G.H * S), PANEL)
    d = ImageDraw.Draw(im)
    header(im, d, page)
    for caption, box, _ in G.columns(page, pmap):
        frame(d, box, caption)
    if page == "LAVA":
        frame(d, G.LAMP_FRAME, "CALDERA")
        for y, (a, b) in zip(G.HINT_Y, (("PRESS", "TOUCH"), ("SLIDE", "CUTOFF"))):
            w = text(d, 62, y, a, 22, IVORY, "lm", 1.6)
            d.line([(62 + w + 9) * S, y * S, (62 + w + 23) * S, y * S], fill=LAVA, width=int(1.8 * S))
            text(d, 62 + w + 32, y, b, 22, SOFT, "lm", 1.2)
    if page == "SEQ":
        frame(d, G.SEQ_FRAME, "PATTERN")
    for par, cell in G.cells(page, pmap):
        p = G.parts(cell)
        choices = len(par["choices"]) if par["kind"] in ("choice", "bool") and len(par["choices"]) <= 9 else 0
        scale(d, p["knob"][0], p["knob"][1], G.is_bipolar(par), choices)
        label = G.short(par["name"])
        room = cell[2] - 5 - p["name"][0]
        track = 1.5
        while measure(label, 22, track) > room and track > 0.2:
            track -= 0.2
        assert text(d, p["name"][0], p["name"][1], label, 22, IVORY, "lm", track) <= room + 2, "name too long: " + label
    for box, title, x, y, lines in G.notes(page):
        if box:
            frame(d, box, title)
        for line in lines:
            text(d, x, y, line, 21, SOFT, "lm", 0.2, "medium")
            y += 28
    im.save(os.path.join(OUT, "print_%s.png" % G.plate_slug(page)))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    pmap = G.param_map(G.load_params())
    pages = sys.argv[1:] or G.PAGES         # or only the pages named
    for page in pages:
        paint(page, pmap)
    print("print: %d pages" % len(pages))
