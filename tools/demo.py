#!/usr/bin/env python3
"""Renders a listening reel of the real plugin library: python tools/demo.py  ->  build/demo/magmaz-demo.wav

Each clip is one factory program playing a phrase written for it, straight out of host_sim (nothing added).
Needs numpy. Build the plugin first.
"""
import os
import subprocess
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
HOST = os.path.join(SDK, ".sdk-tools", "host_sim" + (".exe" if os.name == "nt" else ""))
LIB = os.path.join(PROJ, "build", "native", "magmaz" + (".dll" if os.name == "nt" else ".so"))
OUT = os.path.join(PROJ, "build", "demo")


def chords(seq, dur, vel=96):
    return [(i * dur, n, vel, dur * 0.94) for i, c in enumerate(seq) for n in c]


def line(notes, step, gate=0.8, vel=100):
    return [(i * step, n, vel - 18 * (i % 2), step * gate) for i, n in enumerate(notes) if n]


PAD = [(45, 52, 60, 64, 67), (41, 48, 57, 60, 64)]
ARP = [57, 60, 64, 67, 71, 67, 64, 60] * 2 + [53, 57, 60, 64, 69, 64, 60, 57] * 2
BASS = [33, 0, 45, 33, 0, 36, 0, 40, 33, 0, 45, 43, 0, 40, 36, 35]
# program, phrase, seconds, extra host_sim arguments
CLIPS = [
    ("First Eruption", chords(PAD, 4.0), 10.5, []),
    ("Five Strangers", line(ARP, 0.21, 1.6), 8.5, []),
    ("Obsidian Pluck", line(ARP, 0.16, 0.6), 7.0, ["--at", "2.6:Voice Mode=Random"]),
    ("Magma Chamber", line(BASS * 2, 0.17, 0.85, 112), 6.5, []),
    ("Tape Lagoon", chords([(50, 57, 65, 69), (46, 53, 62, 65)], 3.0), 8.0, []),
    ("Looping Craters", chords([(45, 57, 60, 64)], 4.0) + chords([(41, 53, 57, 60)], 4.0)[:0], 5.5, []),
    ("Geyser Bells", line([69, 76, 72, 79, 81, 76, 84, 72, 67, 74, 71, 79], 0.32, 0.5), 7.5, []),
    ("Molten Legato", [(0, 57, 100, 1.1), (1.0, 64, 100, .7), (1.6, 67, 100, .6), (2.1, 65, 100, 1.2), (3.2, 60, 100, .6), (3.7, 62, 100, 1.6)], 7.0, []),
    ("Growling Vent", [(0, 33, 110, 1.9), (2.0, 36, 110, .9), (3.0, 31, 110, 1.4)], 5.0, []),
    ("Ruined Cathedral", chords([(38, 45, 53, 57, 60)], 4.5), 9.5, []),
]


def main():
    os.makedirs(OUT, exist_ok=True)
    jobs = []
    for i, (prog, notes, sec, extra) in enumerate(CLIPS):
        names = open(os.path.join(PROJ, "src", "magmaz_bank.h"), encoding="utf-8").read()
        order = [x.split('"')[1] for x in names.splitlines() if x.strip().startswith('{ "')]
        out = os.path.join(OUT, "%02d-%s.wav" % (i + 1, prog.lower().replace(" ", "-")))
        cmd = [HOST, LIB, "render", "--out", out, "--program", str(order.index(prog)), "--seconds", str(sec),
               "--notes", ",".join("%.3f:%d:%d:%.3f" % n for n in notes)] + extra
        jobs.append((prog, sec, out, subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)))
    reel, at = np.zeros((0, 2)), 0.0
    for prog, sec, out, j in jobs:
        log = j.communicate()[0]
        if j.returncode:
            raise SystemExit("%s: %s" % (prog, log[-400:]))
        w = wave.open(out)
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2) / 32768.0
        fs, n = w.getframerate(), int(0.5 * w.getframerate())
        x = x.copy()
        x[-n:] *= np.linspace(1, 0, n)[:, None]
        print("%5.1f s  %-18s peak %.2f  rms %5.1f dB" % (at, prog, np.abs(x).max(), 10 * np.log10((x ** 2).mean() + 1e-12)))
        reel, at = np.concatenate([reel, x]), at + len(x) / fs
    path = os.path.join(OUT, "magmaz-demo.wav")
    w = wave.open(path, "wb")
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(fs)
    w.writeframes((np.clip(reel, -1, 1) * 32767).astype("<i2").tobytes())
    w.close()
    print("%.1f s -> %s" % (at, path))


if __name__ == "__main__":
    main()
