"""Old projects must open unchanged: checks this build against what the released 0.1.0 saved.

    python tests/compat.py                    against tests/compat_0.1.0.json (part of tools/build_all.py)
    python tests/compat.py --old <0.1.0 dll>  also plays the 32 programs, the 40 states and rides of twelve knobs in
                                              both libraries, with the MPC stopped and playing, and compares every sample
    python tests/compat.py --record <dll>     writes the json from a 0.1.0 library (done once, 2026-12-26)

What a user can have saved, and what is compared:
  projects and presets  the plugin's state: every parameter reads the same after loading an old one
  automation, Q-Links   the knob's place from 0 to 1, by parameter index: every knob over its whole travel shows the same text
  added parameters      the sequencer is Off and at its defaults after an old state or program, whatever it was set to before
  the program number    programs 1 to 32 keep their number, name and every value
Needs a native build and Python's ctypes; it speaks plain VST 2.4. After the pattern of Breathz/tests/compat.py.
"""
import base64, ctypes as C, json, random, subprocess, sys
from pathlib import Path
import numpy as np
root = Path(__file__).resolve().parents[1]
GOLD = root / "tests/compat_0.1.0.json"
SOUND = 131                   # what a program sets; after it five voice meters, then twelve MPE settings
LOCKS = (136, 141)            # the two MPE locks: when on, a load keeps the MPE settings (in 0.1.0 too)
V, P, F, I, D = C.c_ssize_t, C.c_void_p, C.c_float, C.c_int32, C.c_double


class Effect(C.Structure):
    pass


DISP = C.CFUNCTYPE(V, C.POINTER(Effect), I, I, V, P, F)
SETP = C.CFUNCTYPE(None, C.POINTER(Effect), I, F)
GETP = C.CFUNCTYPE(F, C.POINTER(Effect), I)
PROC = C.CFUNCTYPE(None, C.POINTER(Effect), P, P, I)
HOST = C.CFUNCTYPE(V, P, I, I, V, P, F)
Effect._fields_ = [("magic", I), ("dispatcher", DISP), ("process", P), ("setParameter", SETP), ("getParameter", GETP),
                   ("numPrograms", I), ("numParams", I), ("numInputs", I), ("numOutputs", I), ("flags", I), ("r1", V), ("r2", V),
                   ("initialDelay", I), ("q1", I), ("q2", I), ("q3", F), ("object", P), ("user", P), ("uniqueID", I), ("version", I),
                   ("processReplacing", PROC), ("processDouble", P), ("future", C.c_char * 56)]


class Midi(C.Structure):
    _fields_ = [("type", I), ("size", I), ("delta", I), ("flags", I), ("len", I), ("off", I), ("data", C.c_ubyte * 4),
                ("detune", C.c_byte), ("rel", C.c_ubyte), ("a", C.c_byte), ("b", C.c_byte)]


class Events(C.Structure):
    _fields_ = [("n", I), ("r", V), ("e", C.c_void_p * 16)]


class Time(C.Structure):
    _fields_ = [("samplePos", D), ("sampleRate", D), ("nano", D), ("ppq", D), ("tempo", D), ("bar", D), ("c0", D), ("c1", D),
                ("num", I), ("den", I), ("smpte", I), ("rate", I), ("next", I), ("flags", I)]


class Plugin:
    def __init__(self, path):
        self.time = Time(sampleRate=44100.0, tempo=120.0, num=4, den=4, flags=1 << 10)
        self.told = []                          # parameters the plugin reported to the host
        self.host = HOST(self.answer)
        lib = C.CDLL(str(path))
        lib.VSTPluginMain.restype = C.POINTER(Effect)
        lib.VSTPluginMain.argtypes = [HOST]
        self.e = lib.VSTPluginMain(self.host)
        self.fx = self.e.contents
        self.d(0); self.d(10, f=44100.0); self.d(11, v=128); self.d(12, v=1)
        self.mpe = [self.norm(i) for i in range(SOUND + 5, SOUND + 17)]

    def answer(self, e, op, i, v, p, f):
        if op == 0:
            self.told.append(i)
        return 2400 if op == 1 else C.addressof(self.time) if op == 7 else 0

    def d(self, op, i=0, v=0, p=None, f=0.0):
        return self.fx.dispatcher(self.e, op, i, v, p, f)

    def text(self, op, i):
        b = C.create_string_buffer(256)
        self.d(op, i, 0, C.cast(b, P))
        return b.value.decode()

    def shown(self): return [self.text(7, i) for i in range(self.fx.numParams)]
    def names(self): return [self.text(8, i) for i in range(self.fx.numParams)]
    def norm(self, i): return float(self.fx.getParameter(self.e, i))
    def put(self, i, x): self.fx.setParameter(self.e, i, x)

    def save(self):
        p = P()
        n = self.d(23, 0, 0, C.cast(C.byref(p), P))
        return C.string_at(p, n)

    def load(self, data):
        for i in LOCKS:
            self.put(i, 0.0)
        assert self.d(24, 0, len(data), C.cast(C.create_string_buffer(data, len(data)), P)) == 1

    def program(self, i): self.d(2, 0, i)

    def render(self, blocks, notes, ride=None, playing=False, bpm=120.0, size=128):
        """notes = {block: [(status, a, b[, offset]), ...]}; ride = {parameter: f(0..1)}, written every block."""
        out = np.zeros((2, blocks * size), np.float32)
        ptr = (P * 2)()
        self.time.tempo = bpm
        for b in range(blocks):
            self.time.ppq = b * size * bpm / 60.0 / 44100.0 if playing else 0.0
            self.time.flags = (1 << 10) | ((1 << 9) | 2 if playing else 0)
            for j, f in (ride or {}).items():
                self.put(j, f(b / max(1.0, blocks - 1.0)))
            if notes.get(b):
                ms = [Midi(1, C.sizeof(Midi), m[3] if len(m) > 3 else 0, 0, 0, 0, (C.c_ubyte * 4)(*m[:3], 0), 0, 0, 0, 0) for m in notes[b]]
                ev = Events(len(ms), 0, (C.c_void_p * 16)(*[C.addressof(m) for m in ms]))
                self.d(25, 0, 0, C.cast(C.byref(ev), P))
            for c in range(2):
                ptr[c] = out[c, b * size:].ctypes.data
            self.fx.processReplacing(self.e, None, C.cast(ptr, P), size)
        return out

    def play(self, i, seconds=1.8, state=None, ride=None, playing=False):
        """A phrase on program i, or on a saved state: chord, line, wheel, bend, pressure and pedal."""
        self.d(12, v=0); self.d(12, v=1)
        for k, x in enumerate(self.mpe):        # a program keeps the player's MPE settings: start from the same ones
            self.put(SOUND + 5 + k, x)
        self.program(i)
        if state:
            self.load(state)
        n = int(seconds * 44100) // 128
        at = lambda x: int(n * x)
        notes = {2: [(0x90, 48, 100), (0x90, 55, 90, 7), (0x90, 64, 110, 40)], at(.25): [(0x80, 55, 0), (0x90, 67, 80, 33)],
                 at(.35): [(0xD0, 70, 0)], at(.4): [(0xB0, 64, 127), (0x80, 48, 0), (0x80, 64, 0, 9)],
                 at(.5): [(0x90, 60, 127), (0x90, 62, 60, 64), (0x90, 71, 90, 64), (0x90, 74, 90, 64)], at(.6): [(0xB0, 1, 90), (0xE0, 0, 90)],
                 at(.7): [(0xB0, 64, 0), (0x80, 60, 0)], at(.8): [(0x80, 67, 0), (0x80, 62, 0), (0x80, 71, 0), (0x80, 74, 0)],
                 at(.9): [(0xD0, 0, 0), (0xE0, 0, 64), (0xB0, 1, 0)]}
        return self.render(n, notes, ride, playing, 97.0 if playing else 120.0)


def sweep(a, i):
    """What parameter i shows at 101 places over its travel; then back where it was."""
    was, out = a.norm(i), []
    for k in range(101):
        a.put(i, k / 100.0)
        out.append(a.text(7, i))
    a.put(i, was)
    return out


def record(path):
    a = Plugin(path)
    n = a.fx.numParams
    assert n == 148, "this is not 0.1.0"
    gold = {"params": a.names(), "places": [], "states": [], "programs": []}
    for i in range(n):              # every knob over its whole travel, as automation or a Q-Link moves it
        gold["places"].append(sweep(a, i))
    random.seed(12)
    for k in range(40):             # half on a program with a few knobs moved, half with every knob somewhere else
        a.program(k % a.fx.numPrograms)
        for i in range(n):
            if i not in LOCKS and not SOUND <= i < SOUND + 5:
                a.put(i, random.random() if k >= 20 or random.random() < 0.1 else a.norm(i))
        a.put(0, 0.6)               # loud enough to compare
        a.put(26, (k % 6) / 5.0)    # every voice mode gets its turn
        for v in range(5):
            a.put(57 + 4 * v, 1.0 if random.random() < 0.8 else 0.0)
        gold["states"].append([base64.b64encode(a.save()).decode(), a.shown()])
    for k in range(a.fx.numPrograms):
        a.program(k)
        gold["programs"].append([a.text(5, 0), a.shown()[:SOUND], [round(a.norm(i), 6) for i in range(SOUND)]])
    GOLD.write_text(json.dumps(gold) + "\n", encoding="utf8")
    print("recorded", len(gold["states"]), "states,", len(gold["programs"]), "programs")


def sound(new, gold, old, part, bad):
    """The same phrases in both libraries; part = (which share, of how many)."""
    late = range(len(gold["params"]), new.fx.numParams)
    jobs = []
    up, down = (lambda x: x), (lambda x: 1.0 - x)
    for playing in (False, True):
        how = " (MPC playing)" if playing else ""
        jobs += [("program " + g[0] + how, dict(i=k, playing=playing)) for k, g in enumerate(gold["programs"])]
        jobs += [("state %d" % k + how, dict(i=0, state=base64.b64decode(g[0]), playing=playing)) for k, g in enumerate(gold["states"])]
        for k, i in enumerate((1, 4, 7, 8, 9, 10, 17, 21, 26, 27, 38, 57)):
            jobs.append(("%s automated%s" % (gold["params"][i], how), dict(i=k * 2, playing=playing, ride={i: up if k % 2 else down})))
    jobs = jobs[part[0]::part[1]]
    same = loud = 0
    for name, how in jobs:
        for i in late:                          # the new library starts with its sequencer on: it must not leak in
            new.put(i, 1.0)
        new.told = []
        a, b = old.play(**how), new.play(**how)
        loud += bool(np.sqrt((a ** 2).mean()) > 1e-3)
        extra = [i for i in new.told if i >= len(gold["params"])]
        if extra and (how.get("state") or len(extra) != len(late)):     # a program pick reports every knob, once; nothing else may
            bad.append("%s: the host was told about %r" % (name, extra))
        if not np.array_equal(a, b):
            bad.append("%s sounds different: %.1f dB" % (name, 20 * np.log10(max(1e-10, np.sqrt(((a - b) ** 2).mean()) / max(1e-9, np.sqrt((a ** 2).mean()))))))
        else:
            same += 1
    return same, len(jobs), loud


def main():
    if "--record" in sys.argv:
        return record(sys.argv[sys.argv.index("--record") + 1])
    lib = next(p for p in (root / "build/native").glob("magmaz.*") if
               p.suffix == {"win32": ".dll", "darwin": ".dylib"}.get(sys.platform, ".so"))
    new, gold, bad = Plugin(lib), json.loads(GOLD.read_text(encoding="utf8")), []
    if "--share" in sys.argv:
        k, n, old = sys.argv[sys.argv.index("--share") + 1:][:3]
        got = sound(new, gold, Plugin(old), (int(k), int(n)), bad)
        print(json.dumps({"n": got, "bad": bad}))
        return 0

    def check(what, was, now):
        if was != now:
            bad.append("%s: was %r, is %r" % (what, was, now))
    check("parameter names", gold["params"], new.names()[:len(gold["params"])])
    for i, shown in enumerate(gold["places"]):
        for k, (was, now) in enumerate(zip(shown, sweep(new, i))):
            check("%s at %.2f" % (gold["params"][i], k / 100.0), was, now)
    late = range(len(gold["params"]), new.fx.numParams)         # what later versions added: silent unless a user turns it
    off = [new.text(7, i) for i in late]
    for k, (chunk, shown) in enumerate(gold["states"]):
        for i in late:
            new.put(i, 1.0)                     # opened over an instance whose sequencer is running
        new.load(base64.b64decode(chunk))
        check("state %d" % k, shown, new.shown()[:len(shown)])
        check("state %d, added parameters" % k, off, new.shown()[len(shown):])
        again = new.save()                      # saved by this version, opened again
        new.program(0); new.load(again)
        check("state %d saved again" % k, shown, new.shown()[:len(shown)])
    for k, (name, shown, norms) in enumerate(gold["programs"]):
        for i in late:
            new.put(i, 1.0)
        new.program(k)
        check("program %s, added parameters" % name, off, new.shown()[len(gold["params"]):])
        check("program %d name" % k, name, new.text(5, 0))
        check("program %s" % name, shown, new.shown()[:SOUND])
        check("program %s places" % name, norms, [round(new.norm(i), 6) for i in range(SOUND)])
    for i in late:                              # and what is new must itself survive a save
        for k in range(8):
            new.put(i, k / 7.0)
            was, data = new.shown(), new.save()
            new.program(0); new.load(data)
            check("added parameter %d saved" % i, was, new.shown())
    new.program(0)
    print("compat: %d knobs over their whole travel, %d states (each saved again), %d programs of 0.1.0; %d added parameters"
          % (len(gold["places"]), len(gold["states"]), len(gold["programs"]), len(late)))
    if "--old" in sys.argv:
        lib_old, parts = sys.argv[sys.argv.index("--old") + 1], 6       # shares side by side: a minute's work in ten seconds
        run = [subprocess.Popen([sys.executable, __file__, "--share", str(k), str(parts), lib_old], stdout=subprocess.PIPE, text=True) for k in range(parts)]
        total = [0, 0, 0]
        for r in run:
            out = r.communicate()[0].splitlines()
            if r.returncode or not out:
                bad.append("a share of the sound check stopped: %r" % out[-3:])
                continue
            got = json.loads(out[-1])
            total = [x + y for x, y in zip(total, got["n"])]
            bad += got["bad"]
        print("sound: %d of %d phrases (programs, states, automation rides) identical to the sample; %d of them audible" % tuple(total))
    for line in bad[:20]:
        print("FAIL", line[:400])
    print("compat: %s" % ("%d FAIL" % len(bad) if bad else "PASS"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
