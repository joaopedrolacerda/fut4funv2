"""Build the match sounds from real recordings (Freesound, CC0; see Sources/Freesound/CREDITS.md).

Each take is cut at the hit found near a given time, cleaned (DC, rumble and hiss filters), resampled to
44.1 kHz and placed in the stadium: a little of the stands' reflections and a short tail, in stereo.
Several takes of the frequent sounds are written (S_Kick, S_Kick2, ...) and the game picks one at random.
The hard kick is the strongest recorded kick pitched slightly down, with more stadium and the air rushing
past the ball. The final whistle is three blasts of the same recorded referee whistle. S_Post stays the original.

The MP3s are decoded with the engine's own libsndfile, so nothing else needs installing.
Run from the project root with the engine's Python, then import with import_sounds.py:
    python Tools/EditorMigration/make_sounds.py
"""
import array
import ctypes
import math
import os
from pathlib import Path
import random
import sys
import wave

HERE = Path(__file__).resolve().parent
OUT = HERE / "Sources" / "Audio"
RECORDINGS = HERE / "Sources" / "Freesound"
RATE = 44100
TAU = math.tau


def smooth(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3 - 2 * x)


def write(name, left, right, peak=.89):
    OUT.mkdir(parents=True, exist_ok=True)
    top = max(1e-9, max(abs(v) for v in left), max(abs(v) for v in right))
    gain = peak / top
    count = len(left)
    fade = int(.02 * RATE)
    data = array.array("h")
    for i, (a, b) in enumerate(zip(left, right)):
        g = gain * smooth((count - i) / fade)
        data.append(int(32767 * a * g))
        data.append(int(32767 * b * g))
    if sys.byteorder == "big":
        data.byteswap()
    with wave.open(str(OUT / ("S_" + name + ".wav")), "wb") as file:
        file.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
        file.writeframes(data.tobytes())


class Biquad:
    """RBJ cookbook filter. 'bp' has 0 dB peak gain; set() can be called while running."""

    def __init__(self, kind, freq, q=.707):
        self.kind = kind
        self.x1 = self.x2 = self.y1 = self.y2 = 0.0
        self.set(freq, q)

    def set(self, freq, q):
        w = TAU * min(freq, RATE * .45) / RATE
        c, s = math.cos(w), math.sin(w)
        al = s / (2 * q)
        if self.kind == "lp":
            b0, b1, b2 = (1 - c) / 2, 1 - c, (1 - c) / 2
        elif self.kind == "hp":
            b0, b1, b2 = (1 + c) / 2, -(1 + c), (1 + c) / 2
        else:
            b0, b1, b2 = al, 0.0, -al
        a0 = 1 + al
        self.b0, self.b1, self.b2 = b0 / a0, b1 / a0, b2 / a0
        self.a1, self.a2 = -2 * c / a0, (1 - al) / a0

    def __call__(self, x):
        y = self.b0 * x + self.b1 * self.x1 + self.b2 * self.x2 - self.a1 * self.y1 - self.a2 * self.y2
        self.x2, self.x1, self.y2, self.y1 = self.x1, x, self.y1, y
        return y


def whoosh(rng, count, at, length, f0, f1, gain):
    """Air rushing past a fast ball: a band of noise sweeping down."""
    out = [0.0] * count
    bp = Biquad("bp", f0, 1.3)
    start = int(at * RATE)
    for i in range(start, min(count, start + int(length * RATE))):
        u = (i - start) / (length * RATE)
        if i % 32 == 0:
            bp.set(f0 * (f1 / f0) ** u, 1.3)
        env = smooth(u / .12) * (1 - smooth((u - .3) / .7))
        out[i] = gain * env * bp(rng.uniform(-1, 1))
    return out


def mix(*tracks):
    return [sum(v) for v in zip(*tracks)]


class Comb:
    def __init__(self, size, feedback, damp):
        self.buf, self.i, self.fb, self.damp, self.store = [0.0] * size, 0, feedback, damp, 0.0

    def __call__(self, x):
        out = self.buf[self.i]
        self.store = out * (1 - self.damp) + self.store * self.damp
        self.buf[self.i] = x + self.store * self.fb
        self.i = (self.i + 1) % len(self.buf)
        return out


class Allpass:
    def __init__(self, size):
        self.buf, self.i = [0.0] * size, 0

    def __call__(self, x):
        b = self.buf[self.i]
        self.buf[self.i] = x + b * .5
        self.i = (self.i + 1) % len(self.buf)
        return b - x


# Stand reflections: (delay ms, gain, pan -1 left .. 1 right).
STANDS = ((29, .34, -.55), (44, .27, .5), (71, .3, .15), (96, .2, -.35), (133, .15, .7), (171, .09, -.6))


def stadium(dry, wet=.12, early=.3, tail=.82, damp=.4, width=.8):
    """Open-air stadium: dry sound in the middle, stand reflections and a diffuse Freeverb tail in stereo."""
    count = len(dry)
    left, right = list(dry), list(dry)
    # Early reflections, darker than the direct sound.
    for side, out in ((-1, left), (1, right)):
        lp = Biquad("lp", 2800)
        delayed = [0.0] * count
        for ms, gain, pan in STANDS:
            d = int(ms * RATE / 1000)
            g = early * gain * (1 + .6 * pan * side) / 1.6
            for i in range(d, count):
                delayed[i] += g * dry[i - d]
        for i in range(count):
            out[i] += lp(delayed[i])
    # Diffuse tail (Freeverb tunings scaled up for a large space), pre-delayed.
    pre = int(.035 * RATE)
    for spread, out in ((0, left), (37, right)):
        combs = [Comb(int(1.45 * s) + spread, tail, damp) for s in (1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617)]
        alls = [Allpass(int(1.2 * s) + spread) for s in (556, 441, 341, 225)]
        for i in range(count):
            x = dry[i - pre] * .015 if i >= pre else 0.0
            y = sum(c(x) for c in combs)
            for a in alls:
                y = a(y)
            out[i] += wet * y * (1 + width * (.5 if spread else -.5)) * 3
    return left, right


def libsndfile():
    engine = Path(sys.executable).resolve().parents[5]  # Engine/Binaries/ThirdParty/Python3/<ver>/Win64/python.exe
    for candidate in (engine / "Binaries" / "ThirdParty" / "libsndfile" / "Win64" / "libsndfile-1.dll",
                      Path(os.environ.get("LIBSNDFILE", ""))):
        if candidate.is_file():
            return ctypes.CDLL(str(candidate))
    raise SystemExit("libsndfile not found: run with the engine's Python or set LIBSNDFILE")


class SfInfo(ctypes.Structure):
    _fields_ = [("frames", ctypes.c_int64), ("samplerate", ctypes.c_int), ("channels", ctypes.c_int),
                ("format", ctypes.c_int), ("sections", ctypes.c_int), ("seekable", ctypes.c_int)]


_cache = {}


def recording(name):
    """Mono samples of Sources/Freesound/<name>.mp3, resampled to RATE."""
    if name in _cache:
        return _cache[name]
    sf = libsndfile()
    sf.sf_open.restype = ctypes.c_void_p
    sf.sf_open.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(SfInfo)]
    sf.sf_readf_float.restype = ctypes.c_int64
    sf.sf_readf_float.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_float), ctypes.c_int64]
    sf.sf_close.argtypes = [ctypes.c_void_p]
    info = SfInfo()
    handle = sf.sf_open(str(RECORDINGS / (name + ".mp3")).encode(), 0x10, ctypes.byref(info))
    if not handle:
        raise SystemExit("cannot decode " + name)
    raw = []
    while True:
        buf = (ctypes.c_float * (4096 * info.channels))()
        got = sf.sf_readf_float(handle, buf, 4096)
        if got <= 0:
            break
        raw.extend(buf[:got * info.channels])
    sf.sf_close(handle)
    ch = info.channels
    mono = [sum(raw[i:i + ch]) / ch for i in range(0, len(raw), ch)]
    _cache[name] = resample(mono, info.samplerate, RATE)
    return _cache[name]


def resample(x, src, dst):
    """Linear interpolation after a gentle anti-alias filter (the sources are 44.1 or 48 kHz)."""
    if src == dst:
        return list(x)
    if dst < src:
        lp = Biquad("lp", .45 * dst)
        x = [lp(v) for v in x]
    step = src / dst
    out = []
    pos = 0.0
    while pos < len(x) - 1:
        i = int(pos)
        f = pos - i
        out.append(x[i] * (1 - f) + x[i + 1] * f)
        pos += step
    return out


def onset(x, near, window=.25):
    """First sample within ±window s of 'near' that reaches a quarter of the loudest peak there."""
    lo, hi = max(0, int((near - window) * RATE)), min(len(x), int((near + window) * RATE))
    peak = max(abs(v) for v in x[lo:hi])
    for i in range(lo, hi):
        if abs(x[i]) >= .25 * peak:
            return i
    return lo


def cut(name, near, length, pre=.006, fade=.04, highpass=60, lowpass=16000, rate=1.0):
    """A take: from just before the hit near 'near' for 'length' s, filtered, faded, optionally re-pitched."""
    x = recording(name)
    start = max(0, onset(x, near) - int(pre * RATE))
    seg = x[start:start + int(length * rate * RATE)]
    if rate != 1.0:
        seg = resample(seg, RATE * rate, RATE)
    hp, hp2, lp = Biquad("hp", highpass), Biquad("hp", highpass), Biquad("lp", lowpass)
    out = [lp(hp2(hp(v))) for v in seg]
    count = len(out)
    nf = int(fade * RATE)
    ni = int(.002 * RATE)
    return [v * smooth(i / ni) * smooth((count - i) / nf) for i, v in enumerate(out)]


def normalized(x, peak=1.0):
    top = max(1e-9, max(abs(v) for v in x))
    return [v * peak / top for v in x]


def pad(x, seconds):
    return x + [0.0] * int(seconds * RATE)


def place(dry, name, wet, early, tail=.8):
    left, right = stadium(dry, wet=wet, early=early, tail=tail)
    write(name, left, right)


def loop(seg, times, xfade=.03):
    """Repeat a steady segment with crossfades (to lengthen a whistle blast)."""
    n = int(xfade * RATE)
    out = list(seg)
    for _ in range(times):
        for k in range(n):
            w = k / n
            out[len(out) - n + k] = out[len(out) - n + k] * (1 - w) + seg[k] * w
        out.extend(seg[n:])
    return out


def kicks():
    # Normal kicks: three different real kicks.
    for name, (src, near, length) in (("Kick", ("555042", .07, .32)), ("Kick2", ("261267", .06, .3)),
                                      ("Kick3", ("813402", 1.98, .34))):
        place(pad(normalized(cut(src, near, length, highpass=55)), .35), name, wet=.08, early=.22)
    # Full-power strikes: the punchiest kicks a touch lower, with the ball's rush of air and more stadium.
    rng = random.Random(7)
    for name, (src, near, length, rate) in (("KickHard", ("813402", .58, .36, .93)),
                                            ("KickHard2", ("555042", .07, .32, .9)),
                                            ("KickHard3", ("813402", .58, .36, .88))):
        dry = pad(normalized(cut(src, near, length, highpass=45, rate=rate)), .5)
        air = whoosh(rng, len(dry), .02, .4, 1600, 450, .05)
        # Gentle saturation thickens the impact like a close, loud kick.
        dry = [math.tanh(1.6 * v) / math.tanh(1.6) + a for v, a in zip(dry, air)]
        place(dry, name, wet=.15, early=.38)


def touches():
    # Receptions: cushioned kicks from a juggling/keepy-up recording.
    for k, near in enumerate((5.72, 6.95, 8.16)):
        dry = pad(normalized(cut("733222", near, .24, highpass=70)), .25)
        place(dry, "Receive" + (str(k + 1) if k else ""), wet=.05, early=.14)
    # Dribble taps: soft touches from another juggling session; trim the boomy low end.
    for k, near in enumerate((.83, 3.38, 9.79, 11.40)):
        dry = pad(normalized(cut("788267", near, .16, highpass=110, fade=.05)), .15)
        place(dry, "Tap" + (str(k + 1) if k else ""), wet=.03, early=.08)


def net():
    """Ball into the net, then a soft bounce on the grass behind the line."""
    swish = normalized(cut("813410", 1.39, .65, pre=.03, highpass=90, lowpass=7000, fade=.2))
    catch = normalized(cut("555042", .07, .25, highpass=55), .45)
    bounce = normalized(cut("788267", 3.38, .14, highpass=110), .3)
    dry = pad(swish, .6)
    for at, part in ((int(.03 * RATE), catch), (int(.42 * RATE), bounce)):
        for i, v in enumerate(part):
            dry[at + i] += v
    place(dry, "Net", wet=.08, early=.2)


def whistles():
    blast = cut("218318", .13, .95, pre=.02, highpass=300, fade=.35)
    place(pad(normalized(blast), .5), "Whistle", wet=.1, early=.3)
    # Final whistle: two short blasts and a long one.
    short = normalized(cut("218318", .13, .24, pre=.02, highpass=300, fade=.07))
    x = recording("218318")
    start = onset(x, .13) - int(.02 * RATE)
    hp = Biquad("hp", 300)
    raw = [hp(v) for v in x[start:start + int(1.2 * RATE)]]
    attack, steady, release = raw[:int(.25 * RATE)], raw[int(.25 * RATE):int(.45 * RATE)], raw[int(.45 * RATE):]
    long = attack + loop(steady, 3)
    n = int(.03 * RATE)
    tail = [v * smooth((len(release) - i) / (.3 * RATE)) for i, v in enumerate(release)]
    for k in range(n):
        long[len(long) - n + k] = long[len(long) - n + k] * (1 - k / n) + tail[k] * k / n
    long.extend(tail[n:])
    long = normalized(long)
    gap = int(.36 * RATE)
    total = [0.0] * (2 * gap + len(long) + int(.6 * RATE))
    for at, part, gain in ((0, short, .95), (gap, short, 1.0), (2 * gap, long, 1.0)):
        for i, v in enumerate(part):
            total[at + i] += gain * v
    place(total, "WhistleEnd", wet=.1, early=.3)


def groans():
    """Crowd 'oooh' on a near miss; the second take is the same crowd a little lower."""
    for name, rate in (("Ooh", 1.0), ("Ooh2", .94)):
        dry = normalized(cut("619007", .38, 2.1, pre=.08, highpass=90, fade=.6, rate=rate))
        place(pad(dry, .4), name, wet=.12, early=.25)


if __name__ == "__main__":
    kicks()
    touches()
    net()
    whistles()
    groans()
    print("Sounds written to", OUT)
