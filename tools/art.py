"""Magmaz artwork behind the obsidian glass, choice icons, and Sounds mode tile background (Pillow + NumPy).

Behind LAVA's Caldera viewport:
  - Volcanic basalt ridge silhouette with five geothermal vents (V1..V5) on a dark obsidian seismograph grid
  - Five 16-frame live molten lava plumes / thermal columns driven by V1..V5 Meter (erupting in real time as
    voices rotate or fire in unison)
  - Subtle 24-frame ambient ember drift loop so the volcanic glass breathes gently even at rest
  - Five active voice ember lamps (V1..V5 On) and five live waveform glyphs (V1..V5 Wave)
  - Live Voice Mode glyph (Forward, Backward, Random, Staccato, Legato, Mono)

Plus glowing molten-amber phosphor icons for read-out windows (waveforms, sub wave, filter slope, LFO shapes
including Volcano, and rotation modes), and the high-impact volcanic caldera Sounds mode tile art.
"""
import math
from functools import lru_cache
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import panel_geom as G

HERE = Path(__file__).resolve().parent
ASH = (236, 228, 220)
PHOSPHOR = (255, 182, 114)       # crisp incandescent warm amber for live read-out values (>11:1 on obsidian)
LAVA = (255, 118, 42)            # primary molten orange
EMBER = (228, 56, 20)            # deep magma crimson-orange
WHITE_HOT = (255, 232, 178)      # peak eruption glow
DIM = (146, 94, 68)              # quiet telemetry print behind the glass
LEVEL_FRAMES = 16
EMBER_FRAMES = 24
SS = 4                           # vector line art supersampling factor


@lru_cache(None)
def font(size, kind="semi"):
    name = {
        "semi": "BarlowSemiCondensed-SemiBold.ttf",
        "medium": "BarlowSemiCondensed-Medium.ttf",
        "black": "TitilliumWeb-Black.ttf",
        "bold": "TitilliumWeb-Bold.ttf",
    }[kind]
    return ImageFont.truetype(str(HERE / "fonts" / name), size)


def text(im, xy, s, size=24, col=ASH, anchor="lm", kind="semi", track=0.0):
    d = ImageDraw.Draw(im)
    f = font(size, kind)
    if not track:
        d.text(xy, s, font=f, fill=col, anchor=anchor)
        return
    widths = [d.textlength(ch, font=f) for ch in s]
    total = sum(widths) + track * (len(s) - 1)
    x, y = xy
    x -= total / 2 if anchor[0] == "m" else total if anchor[0] == "r" else 0
    for ch, w in zip(s, widths):
        d.text((x, y), ch, font=f, fill=col, anchor="l" + anchor[1])
        x += w + track


def strip(frames):
    w, h = frames[0].size
    im = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        im.paste(f, (0, i * h))
    return im


def _hash(i):
    x = (i * 2654435761 + 1013904223) & 0xFFFFFFFF
    x ^= x >> 16
    x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= x >> 15
    return (x & 0xFFFF) / 65535.0


# ---- Caldera viewport background ----------------------------------------------------------------------------
def field():
    """Inside LAVA's copper-framed obsidian viewport: caldera contour grid, basalt mountain silhouette,
    five dormant vent craters, and the voice telemetry bar at the bottom."""
    w, h = G.GW, G.GH
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = xx / w - 0.5, yy / h - 0.5
    vignette = np.clip(1.0 - 1.15 * (u * u + v * v), 0.2, 1.0)
    # Warm obsidian cabinet with a faint subterranean magma warmth pooling near the caldera floor (y ~ 260)
    floor_glow = np.exp(-((yy - 266.0) / 52.0) ** 2) * np.exp(-((xx - w * 0.5) / (w * 0.52)) ** 2)
    r = 10.0 * vignette + 34.0 * floor_glow
    g = 6.0 * vignette + 11.0 * floor_glow
    b = 6.0 * vignette + 6.0 * floor_glow
    im = Image.fromarray(np.clip(np.stack([r, g, b], -1), 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    im.putalpha(Image.new("L", im.size, 238))
    d = ImageDraw.Draw(im)

    # Subtle seismograph reticle lines inside the caldera chamber (y = 54..286)
    for gy in (88, 134, 180, 226):
        for gx in range(14, w - 14, 12):
            d.line([gx, gy, gx + 4, gy], fill=(54, 28, 20, 150), width=1)
    for vx in G.VENT_X:
        for gy in range(60, 240, 10):
            d.line([vx, gy, vx, gy + 3], fill=(64, 32, 22, 140), width=1)

    # Distant volcanic ridge silhouette (subtle layered basalt contour behind the 5 vents)
    ridge_far = []
    for x in range(0, w + 1, 2):
        # Smooth multi-peak volcanic horizon with subtle caldera dips at each vent
        nx = x / float(w)
        y = 248.0 - 24.0 * math.sin(nx * math.pi) - 10.0 * math.sin(nx * 5.0 * math.pi + 0.3)
        y -= 6.0 * math.cos(nx * 11.0 * math.pi)
        ridge_far.append((x, y))
    d.polygon([(0, G.RULE_BOT)] + ridge_far + [(w, G.RULE_BOT)], fill=(22, 12, 11, 225))
    d.line(ridge_far, fill=(96, 46, 30, 170), width=1)

    # Foreground basalt caldera floor with 5 sculpted crater rims centered on G.VENT_X
    ridge_near = []
    for x in range(0, w + 1, 2):
        base_y = 266.0 + 4.0 * math.sin(x * 0.045)
        for vx in G.VENT_X:
            dx = (x - vx) / 24.0
            # Crater cone: rises to rim walls around |dx| ~ 0.9, dips into vent throat at dx = 0
            cone = -16.0 * math.exp(-((abs(dx) - 0.72) / 0.42) ** 2)
            throat = 6.0 * math.exp(-(dx / 0.38) ** 2)
            base_y += cone + throat
        ridge_near.append((x, base_y))
    d.polygon([(0, G.RULE_BOT)] + ridge_near + [(w, G.RULE_BOT)], fill=(12, 7, 7, 255))
    d.line(ridge_near, fill=(142, 68, 40, 210), width=2)

    # Dormant lava ember bed in each crater throat + faint unlit vertical segment tracks
    for vx in G.VENT_X:
        d.ellipse([vx - 11, 263, vx + 11, 272], fill=(48, 16, 10, 255), outline=(112, 46, 24, 190))
        for seg in range(14):
            sy = 250 - seg * 13
            sw = 18 - seg * 0.45
            d.rounded_rectangle([vx - sw, sy - 4, vx + sw, sy + 4], radius=2, fill=(32, 15, 12, 185))

    # Top and bottom rules & telemetry captions
    text(im, (14, G.TOP_Y + G.TOP_H / 2), "5 VOICES", 21, DIM, "lm", track=2.0)
    d.line([12, G.RULE_TOP, w - 12, G.RULE_TOP], fill=(82, 42, 28, 220), width=1)
    d.line([12, G.RULE_BOT, w - 12, G.RULE_BOT], fill=(82, 42, 28, 220), width=1)

    for idx, vx in enumerate(G.VENT_X, 1):
        # Divider hairlines between the 5 voice bays
        if idx < 5:
            mx = int((vx + G.VENT_X[idx]) / 2)
            d.line([mx, G.RULE_BOT + 8, mx, h - 10], fill=(48, 26, 20, 180), width=1)
        text(im, (vx, G.VLAB_Y), "V%d" % idx, 19, (186, 132, 100), "mm", track=1.2)
    return im


# ---- Live molten voice plume (16 frames, driven by V1..V5 Meter) -------------------------------------------
def plume_frame(level_idx):
    """One voice's thermal lava plume at level 0..15.
    Frame 0 is a quiet ember in the crater; frames 1..15 erupt upward in incandescent segmented lava bars
    surrounded by a soft volcanic bloom."""
    w, h = G.PLUME_W, G.PLUME_H
    v = level_idx / float(LEVEL_FRAMES - 1)
    im = Image.new("RGBA", (w * SS, h * SS))
    d = ImageDraw.Draw(im)
    cx = w * SS / 2.0
    # Base crater throat glow inside plume coordinates (crater sits near y = 267 - 62 = 205)
    base_y = 205 * SS
    if level_idx == 0:
        d.ellipse([cx - 10 * SS, base_y - 3 * SS, cx + 10 * SS, base_y + 4 * SS], fill=(118, 36, 16, 130))
        return im.resize((w, h), Image.LANCZOS)

    # Number of lit lava segments (1..14)
    lit = max(1, int(round(v * 14.0)))
    # Soft molten bloom rising from the crater throat
    aura = Image.new("RGBA", im.size)
    ad = ImageDraw.Draw(aura)
    top_y = (188 - (lit - 1) * 13) * SS
    ad.ellipse([cx - (16 + 12 * v) * SS, top_y - 10 * SS, cx + (16 + 12 * v) * SS, base_y + 10 * SS],
               fill=(238, 72, 22, int(65 + 115 * v)))
    ad.ellipse([cx - 14 * SS, base_y - 8 * SS, cx + 14 * SS, base_y + 8 * SS],
               fill=(255, 134, 48, int(110 + 110 * v)))
    im.alpha_composite(aura.filter(ImageFilter.GaussianBlur(8.5 * SS)))

    # Crisp segmented magma column (matches the dormant slots drawn in field())
    # Crater glow core
    d = ImageDraw.Draw(im)
    d.ellipse([cx - 11 * SS, base_y - 4 * SS, cx + 11 * SS, base_y + 4 * SS],
              fill=(255, 168, 78, int(160 + 95 * v)))
    for seg in range(lit):
        sy = (188 - seg * 13) * SS
        sw = (18 - seg * 0.45) * SS
        t = seg / 13.0
        # Color gradient: deep magma crimson at base -> vibrant lava orange -> white-hot gold at peak!
        if t < 0.55:
            u = t / 0.55
            col = (int(232 + 23 * u), int(64 + 82 * u), int(20 + 28 * u), 255)
        else:
            u = (t - 0.55) / 0.45
            col = (255, int(146 + 88 * u), int(48 + 132 * u), 255)
        d.rounded_rectangle([cx - sw, sy - 4 * SS, cx + sw, sy + 4 * SS], radius=2 * SS, fill=col)

    # Extra hot spark cap right above the top lit bar
    if lit >= 3:
        cap_y = (188 - (lit - 1) * 13 - 10) * SS
        d.ellipse([cx - 3.5 * SS, cap_y - 3.5 * SS, cx + 3.5 * SS, cap_y + 3.5 * SS],
                  fill=(255, 228, 174, int(130 + 110 * v)))

    # Subtle outer halo on the segments so they feel genuinely incandescent behind glass
    halo = im.filter(ImageFilter.GaussianBlur(2.6 * SS))
    out = Image.new("RGBA", im.size)
    out.alpha_composite(halo)
    out.alpha_composite(im)
    return out.resize((w, h), Image.LANCZOS)


def plume_strip():
    return strip([plume_frame(i) for i in range(LEVEL_FRAMES)])


# ---- Ambient rising embers (24-frame self-running loop) ----------------------------------------------------
def ember_strip():
    """Subtle drifting volcanic sparks over the caldera sky, seamlessly looping over EMBER_FRAMES."""
    _, _, w, h = G.EMBER_BOX
    sparks = []
    for k in range(14):
        sx = 18 + _hash(k * 7 + 1) * (w - 36)
        phase = _hash(k * 13 + 3)
        drift = (_hash(k * 17 + 5) - 0.5) * 18.0
        rad = 1.1 + _hash(k * 19 + 9) * 1.4
        sparks.append((sx, phase, drift, rad))
    frames = []
    for f in range(EMBER_FRAMES):
        t = f / float(EMBER_FRAMES)
        im = Image.new("RGBA", (w, h))
        d = ImageDraw.Draw(im)
        for sx, ph, drift, rad in sparks:
            u = (t + ph) % 1.0
            # Rise from bottom (h - 10) to top (10)
            y = h - 10 - u * (h - 24)
            x = sx + math.sin(u * math.tau + ph * 6.0) * drift
            alpha = int(math.sin(u * math.pi) ** 1.4 * 155)
            if alpha < 8:
                continue
            r_glow = rad * 2.4
            d.ellipse([x - r_glow, y - r_glow, x + r_glow, y + r_glow], fill=(245, 92, 28, alpha // 3))
            d.ellipse([x - rad, y - rad, x + rad, y + rad], fill=(255, 206, 134, alpha))
        frames.append(im)
    return strip(frames)


# ---- Active voice ember lamp (2 frames: Off / On) ----------------------------------------------------------
def voice_on_strip():
    w, h = 28, 12
    frames = []
    for on in (0, 1):
        im = Image.new("RGBA", (w * SS, h * SS))
        d = ImageDraw.Draw(im)
        box = [3 * SS, 3 * SS, (w - 3) * SS, (h - 3) * SS]
        if not on:
            d.rounded_rectangle(box, radius=3 * SS, fill=(38, 18, 14, 255), outline=(74, 38, 28, 220), width=SS)
        else:
            glow = Image.new("RGBA", im.size)
            ImageDraw.Draw(glow).rounded_rectangle([1 * SS, 1 * SS, (w - 1) * SS, (h - 1) * SS],
                                                   radius=4 * SS, fill=(255, 118, 36, 150))
            im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(2.2 * SS)))
            d = ImageDraw.Draw(im)
            d.rounded_rectangle(box, radius=3 * SS, fill=(255, 152, 62, 255))
            d.rounded_rectangle([6 * SS, 4.2 * SS, (w - 6) * SS, 6.2 * SS], radius=SS, fill=(255, 232, 182, 235))
        frames.append(im.resize((w, h), Image.LANCZOS))
    return strip(frames)


# ---- Glowing phosphor vector icons (read-outs & caldera voice strip) ---------------------------------------
def _draw_glow_lines(w, h, draw_fn, colour=PHOSPHOR, glow_col=LAVA):
    im = Image.new("RGBA", (w * SS, h * SS))
    d = ImageDraw.Draw(im)
    draw_fn(d, w * SS, h * SS, colour)
    halo = im.filter(ImageFilter.GaussianBlur(2.0 * SS))
    _, _, _, al = halo.split()
    halo = Image.merge("RGBA", (
        Image.new("L", im.size, glow_col[0]),
        Image.new("L", im.size, glow_col[1]),
        Image.new("L", im.size, glow_col[2]),
        al.point(lambda v: min(255, int(v * 1.1))),
    ))
    halo.alpha_composite(im)
    return halo.resize((w, h), Image.LANCZOS)


def _wave_points(kind, w, h, pad_x, pad_y):
    """Square, Saw, Shark, Triangle, Sine."""
    x0, x1 = pad_x, w - pad_x
    y0, y1 = pad_y, h - pad_y
    ym = (y0 + y1) / 2.0
    amp = (y1 - y0) / 2.0
    n = 48
    pts = []
    if kind == "Square":
        xm = (x0 + x1) / 2.0
        return [(x0, ym), (x0, y0), (xm, y0), (xm, y1), (x1, y1), (x1, ym)]
    if kind == "Saw":
        xm = (x0 + x1) / 2.0
        return [(x0, ym), (xm, y0), (xm, y1), (x1, ym)]
    if kind == "Shark":
        # Classic sharp-rise curved-fall shark-fin wave
        for i in range(n + 1):
            u = i / float(n)
            if u < 0.16:
                v = -1.0 + 2.0 * (u / 0.16)
            else:
                t = (u - 0.16) / 0.84
                v = 1.0 - 2.0 * (t ** 0.42)
            pts.append((x0 + (x1 - x0) * u, ym - amp * v))
        return pts
    if kind == "Triangle":
        return [(x0, ym), (x0 + (x1 - x0) * 0.25, y0), (x0 + (x1 - x0) * 0.75, y1), (x1, ym)]
    # Sine
    for i in range(n + 1):
        u = i / float(n)
        pts.append((x0 + (x1 - x0) * u, ym - amp * math.sin(u * math.tau)))
    return pts


def _lfo_points(kind, w, h, pad_x, pad_y):
    """Sine, Saw, Ramp, Square, Volcano."""
    x0, x1 = pad_x, w - pad_x
    y0, y1 = pad_y, h - pad_y
    ym = (y0 + y1) / 2.0
    amp = (y1 - y0) / 2.0
    if kind == "Sine":
        return _wave_points("Sine", w, h, pad_x, pad_y)
    if kind == "Saw":
        return [(x0, y0), (x1, y1), (x1, y0)]
    if kind == "Ramp":
        return [(x0, y1), (x1, y0), (x1, y1)]
    if kind == "Square":
        return _wave_points("Square", w, h, pad_x, pad_y)
    # Volcano: stepped erratic volcanic eruption silhouette
    steps = [0.65, 0.45, 0.20, 0.78, 0.08, 0.35, 0.90, 0.28, 0.58]
    pts = []
    for i, s in enumerate(steps):
        xa = x0 + (x1 - x0) * i / len(steps)
        xb = x0 + (x1 - x0) * (i + 1) / len(steps)
        y = y0 + (y1 - y0) * s
        pts.extend([(xa, y), (xb, y)])
    return pts


def _filter_points(kind, w, h, pad_x, pad_y):
    """Low (24 dB resonant LP), Band (36 dB BP)."""
    x0, x1 = pad_x, w - pad_x
    y0, y1 = pad_y, h - pad_y
    n = 48
    pts = []
    for i in range(n + 1):
        u = i / float(n)
        if kind == "Low":
            val = (0.72 + 0.48 * math.exp(-((u - 0.50) / 0.085) ** 2)) / math.sqrt(1.0 + (u / 0.56) ** 8)
            val = min(1.0, val)
        else:
            val = math.exp(-((u - 0.50) / 0.13) ** 2)
        pts.append((x0 + (x1 - x0) * u, y1 - val * (y1 - y0)))
    return pts


def _draw_mode_icon(kind, d, W, H, colour):
    """Forward, Backward, Random, Staccato, Legato, Mono."""
    cx, cy = W / 2.0, H / 2.0
    lw = max(2, int(round(2.1 * SS)))
    col = colour + (255,)
    dim = (int(colour[0] * 0.55), int(colour[1] * 0.55), int(colour[2] * 0.55), 220)
    r_dot = 2.6 * SS
    if kind in ("Forward", "Backward"):
        # 5 voice nodes on an arc with directional arrow
        xs = [W * (0.18 + 0.16 * i) for i in range(5)]
        d.line([(xs[0], cy - 4 * SS), (xs[-1], cy - 4 * SS)], fill=dim, width=int(1.4 * SS))
        for i, x in enumerate(xs):
            d.ellipse([x - r_dot, cy - 4 * SS - r_dot, x + r_dot, cy - 4 * SS + r_dot], fill=col)
        ay = cy + 7 * SS
        d.line([(W * 0.22, ay), (W * 0.78, ay)], fill=col, width=lw)
        if kind == "Forward":
            d.line([(W * 0.64, ay - 4.5 * SS), (W * 0.78, ay), (W * 0.64, ay + 4.5 * SS)], fill=col, width=lw)
        else:
            d.line([(W * 0.36, ay - 4.5 * SS), (W * 0.22, ay), (W * 0.36, ay + 4.5 * SS)], fill=col, width=lw)
    elif kind == "Random":
        pts = [(W * 0.20, H * 0.68), (W * 0.38, H * 0.26), (W * 0.55, H * 0.72),
               (W * 0.72, H * 0.32), (W * 0.84, H * 0.58)]
        d.line(pts, fill=dim, width=int(1.6 * SS))
        for x, y in pts:
            d.ellipse([x - r_dot, y - r_dot, x + r_dot, y + r_dot], fill=col)
    elif kind == "Staccato":
        # Stacked split unison voice bars with crisp gaps
        for i, y in enumerate((0.24, 0.42, 0.60, 0.78)):
            d.line([(W * 0.18, H * y), (W * 0.44, H * y)], fill=col, width=lw)
            d.line([(W * 0.56, H * y), (W * 0.82, H * y)], fill=col, width=lw)
    elif kind == "Legato":
        # Continuous slurred unison lines with curved tie
        for y in (0.34, 0.52, 0.70):
            d.line([(W * 0.18, H * y), (W * 0.82, H * y)], fill=col, width=int(1.7 * SS))
        d.arc([W * 0.20, H * 0.16, W * 0.80, H * 0.56], start=200, end=340, fill=col, width=lw)
    else:  # Mono: all 5 voices converged into one bold line
        for dy in (-9, -4.5, 4.5, 9):
            d.line([(W * 0.16, cy + dy * SS), (W * 0.50, cy)], fill=dim, width=int(1.3 * SS))
        d.line([(W * 0.46, cy), (W * 0.84, cy)], fill=col, width=int(3.0 * SS))
        d.ellipse([W * 0.82 - 3.2 * SS, cy - 3.2 * SS, W * 0.82 + 3.2 * SS, cy + 3.2 * SS], fill=col)


def icons(kind, size=38, colour=PHOSPHOR):
    """Film strip of glowing phosphor icons for a read-out window."""
    pad_x, pad_y = 6 * SS, 9 * SS
    lw = max(2, int(round(2.1 * SS)))
    frames = []
    if kind == "wave":
        for name in ("Square", "Saw", "Shark", "Triangle", "Sine"):
            frames.append(_draw_glow_lines(size, size,
                          lambda d, W, H, c, n=name: d.line(_wave_points(n, W, H, pad_x, pad_y),
                                                            fill=c + (255,), width=lw, joint="curve"), colour))
    elif kind == "subwave":
        for name in ("Sine", "Square"):
            frames.append(_draw_glow_lines(size, size,
                          lambda d, W, H, c, n=name: d.line(_wave_points(n, W, H, pad_x, pad_y),
                                                            fill=c + (255,), width=lw, joint="curve"), colour))
    elif kind == "filter":
        for name in ("Low", "Band"):
            frames.append(_draw_glow_lines(size, size,
                          lambda d, W, H, c, n=name: d.line(_filter_points(n, W, H, pad_x, pad_y),
                                                            fill=c + (255,), width=lw, joint="curve"), colour))
    elif kind == "lfo":
        for name in ("Sine", "Saw", "Ramp", "Square", "Volcano"):
            frames.append(_draw_glow_lines(size, size,
                          lambda d, W, H, c, n=name: d.line(_lfo_points(n, W, H, pad_x, pad_y),
                                                            fill=c + (255,), width=lw, joint="curve"), colour))
    elif kind == "mode":
        for name in ("Forward", "Backward", "Random", "Staccato", "Legato", "Mono"):
            frames.append(_draw_glow_lines(size, size,
                          lambda d, W, H, c, n=name: _draw_mode_icon(n, d, W, H, c), colour))
    elif kind == "gate":
        for name in ("Play", "Slide", "Rest", "Skip"):
            frames.append(_draw_glow_lines(size, size,
                          lambda d, W, H, c, n=name: _draw_gate_icon(n, d, W, H, c), colour))
    return strip(frames)


# ---- The sequencer: SEQ's pattern glass, the step lamps and the gate glyphs --------------------------------
def seq_field():
    """Inside SEQ's glass: the three rows' captions, the pitch and time centre lines, the step numbers."""
    w, h = G.SEQ_GLASS[2] - G.SEQ_GLASS[0], G.SEQ_GLASS[3] - G.SEQ_GLASS[1]
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    v = np.clip(1.0 - 1.0 * ((xx / w - 0.5) ** 2 + (yy / h - 0.5) ** 2), 0.2, 1.0)
    im = Image.fromarray(np.clip(np.stack([13 * v, 7 * v, 6 * v], -1), 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    im.putalpha(Image.new("L", im.size, 238))
    d = ImageDraw.Draw(im)
    for (cap, y), (ry, rh) in zip(G.SEQ_CAPTIONS, (G.SEQ_PITCH, G.SEQ_STR, G.SEQ_TIME)):
        text(im, (10, y), cap, 21, (186, 132, 100), "lm", track=1.8)
        for s in range(8):
            x = G.SEQ_STEP * s + (G.SEQ_STEP - G.SEQ_BAR_W) // 2
            d.rounded_rectangle([x, ry, x + G.SEQ_BAR_W - 1, ry + rh - 1], radius=3, fill=(26, 13, 10, 255))
        if cap != "STRENGTH":
            for x in range(6, w - 6, 8):
                d.line([x, ry + rh // 2, x + 3, ry + rh // 2], fill=(112, 58, 38, 210), width=1)
    for s in range(8):
        text(im, (G.SEQ_STEP * s + G.SEQ_STEP // 2, G.SEQ_NUM_Y), str(s + 1), 22, (186, 132, 100), "mm")
    return im


def _bar(h, y0, y1, hot):
    w = G.SEQ_BAR_W
    im = Image.new("RGBA", (w * SS, h * SS))
    box = [4 * SS, y0 * SS, (w - 4) * SS, y1 * SS]
    glow = Image.new("RGBA", im.size)
    ImageDraw.Draw(glow).rounded_rectangle(box, radius=2 * SS, fill=LAVA + (150,))
    im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(2.4 * SS)))
    col = tuple(int(a + (b - a) * hot) for a, b in zip((236, 92, 34), (255, 190, 96)))
    ImageDraw.Draw(im).rounded_rectangle(box, radius=2 * SS, fill=col + (255,))
    return im.resize((w, h), Image.LANCZOS)


def seq_pitch_strip(frames=25):
    """A block that stands at the step's pitch: middle = the key itself."""
    h = G.SEQ_PITCH[1]
    return strip([_bar(h, y - 4, y + 4, 0.7) for y in (h - 7 - (h - 14) * i / (frames - 1.0) for i in range(frames))])


def seq_strength_strip(frames=16):
    h = G.SEQ_STR[1]
    return strip([_bar(h, h - 5 - (h - 9) * i / (frames - 1.0), h - 3, i / (frames - 1.0)) for i in range(frames)])


def seq_time_strip(frames=17):
    """Grows up from the middle for a longer step, down for a shorter one."""
    h, out = G.SEQ_TIME[1], []
    for i in range(frames):
        y = h / 2.0 - (h / 2.0 - 4) * (2.0 * i / (frames - 1.0) - 1.0)
        out.append(_bar(h, min(y, h / 2.0) - 1.5, max(y, h / 2.0) + 1.5, i / (frames - 1.0)))
    return strip(out)


def step_lamp_strip(step, size):
    """Nine frames for Seq Step (0 = none, 1..8): lit only while this step plays."""
    w, h = size
    frames = []
    for f in range(9):
        im = Image.new("RGBA", (w * SS, h * SS))
        box = [3 * SS, 3 * SS, (w - 3) * SS, (h - 3) * SS]
        if f == step:
            glow = Image.new("RGBA", im.size)
            ImageDraw.Draw(glow).rounded_rectangle([SS, SS, (w - 1) * SS, (h - 1) * SS], radius=4 * SS, fill=(255, 118, 36, 170))
            im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(2.0 * SS)))
            ImageDraw.Draw(im).rounded_rectangle(box, radius=3 * SS, fill=(255, 178, 92, 255))
        else:
            ImageDraw.Draw(im).rounded_rectangle(box, radius=3 * SS, fill=(38, 18, 14, 255), outline=(96, 52, 38, 230), width=SS)
        frames.append(im.resize((w, h), Image.LANCZOS))
    return strip(frames)


def _draw_gate_icon(kind, d, W, H, colour):
    """Play, Slide, Rest, Skip."""
    lw, col = max(2, int(round(2.2 * SS))), colour + (255,)
    if kind == "Play":
        d.polygon([(W * 0.32, H * 0.24), (W * 0.74, H * 0.50), (W * 0.32, H * 0.76)], fill=col)
    elif kind == "Slide":
        d.line([(W * 0.16, H * 0.70), (W * 0.36, H * 0.70), (W * 0.64, H * 0.32), (W * 0.84, H * 0.32)], fill=col, width=lw, joint="curve")
    elif kind == "Rest":
        d.line([(W * 0.24, H * 0.50), (W * 0.76, H * 0.50)], fill=col, width=lw)
    else:
        for a, b in ((0.28, 0.72), (0.72, 0.28)):
            d.line([(W * a, H * 0.28), (W * b, H * 0.72)], fill=col, width=lw)


def mini_wave_strip():
    """Compact 5-frame waveform glyph strip for the Caldera's five voice bays."""
    w, h = G.MWAVE_W, G.MWAVE_H
    pad_x, pad_y = 5 * SS, 7 * SS
    lw = max(2, int(round(1.9 * SS)))
    frames = []
    for name in ("Square", "Saw", "Shark", "Triangle", "Sine"):
        frames.append(_draw_glow_lines(w, h,
                      lambda d, W, H, c, n=name: d.line(_wave_points(n, W, H, pad_x, pad_y),
                                                        fill=c + (255,), width=lw, joint="curve"),
                      PHOSPHOR, LAVA))
    return strip(frames)


# ---- Sounds mode tile art (810 x 330, scaled by tools/make_tile.py to 270 x 110) --------------------------
def tile_art(w=810, h=330):
    """Volcanic caldera glowing in molten copper-orange and obsidian: five incandescent magma plumes
    rising over basalt peaks with smooth atmospheric bloom, vivid and unmistakable in the MPC Sounds grid."""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = xx / float(w), yy / float(h)
    # Deep volcanic obsidian sky running into warm crimson-lava horizon
    top_col = np.array([22.0, 10.0, 14.0], np.float32)
    mid_col = np.array([112.0, 26.0, 12.0], np.float32)
    hot_col = np.array([255.0, 114.0, 28.0], np.float32)
    horizon = np.clip(v ** 1.4, 0.0, 1.0)
    rgb = top_col[None, None, :] * (1.0 - horizon)[:, :, None] + mid_col[None, None, :] * horizon[:, :, None]

    # Smooth atmospheric magma bloom behind each of the five vents (zero hard oval edges!)
    levels = (0.58, 0.84, 0.98, 0.66, 0.76)
    xs = (120.0, 260.0, 405.0, 550.0, 690.0)
    bloom = np.zeros((h, w), np.float32)
    for x, lv in zip(xs, levels):
        cy = h - 42.0 - lv * 105.0
        sy = 55.0 + lv * 95.0
        bloom += (0.55 + 0.45 * lv) * np.exp(-((xx - x) / 72.0) ** 2 - ((yy - cy) / sy) ** 2)
    bloom = np.clip(bloom, 0.0, 1.35)
    rgb = rgb + hot_col[None, None, :] * (0.62 * bloom)[:, :, None]
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").convert("RGBA")

    # Crisp incandescent segmented lava columns rising from the five vents
    bars = Image.new("RGBA", (w, h))
    bd = ImageDraw.Draw(bars)
    for x, lv in zip(xs, levels):
        y_bot = h - 42
        segs = int(lv * 11)
        for s in range(segs):
            sy = y_bot - 14 - s * 17
            sw = 34 - s * 1.0
            t = s / 10.0
            c = (255, int(108 + 128 * t), int(32 + 136 * t), 225)
            bd.rounded_rectangle([x - sw, sy - 5, x + sw, sy + 5], radius=3, fill=c)
    im.alpha_composite(bars.filter(ImageFilter.GaussianBlur(14)))
    im.alpha_composite(bars)

    # Sculpted basalt mountain silhouette along the lower horizon
    d = ImageDraw.Draw(im)
    ridge = []
    for x in range(0, w + 1, 3):
        base_y = h - 44 + 7 * math.sin(x * 0.025)
        for vx in xs:
            dx = (x - vx) / 52.0
            base_y += -36.0 * math.exp(-((abs(dx) - 0.72) / 0.42) ** 2) + 12.0 * math.exp(-(dx / 0.38) ** 2)
        ridge.append((x, base_y))
    d.polygon([(0, h)] + ridge + [(w, h)], fill=(15, 7, 8, 250))
    d.line(ridge, fill=(255, 148, 62, 225), width=3)

    # Subtle drifting volcanic sparks
    for k in range(30):
        ex = int(_hash(k * 11 + 3) * w)
        ey = int(18 + _hash(k * 17 + 7) * (h - 88))
        er = 1.5 + _hash(k * 23 + 5) * 2.4
        d.ellipse([ex - er * 2.2, ey - er * 2.2, ex + er * 2.2, ey + er * 2.2], fill=(255, 118, 36, 70))
        d.ellipse([ex - er, ey - er, ex + er, ey + er], fill=(255, 224, 156, 185))

    return im.convert("RGB")
