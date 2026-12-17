"""Export the two known Godot 4.7 AudioStreamWAV resources, reproduce impactos.gd and make UI cues."""
import array
import hashlib
import math
from pathlib import Path
import random
import struct
import sys
import wave

OUT = Path(__file__).resolve().parent / "Sources" / "Audio"
RATE = 24000


def save(name, rate, channels, data):
    OUT.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUT / ("S_" + name + ".wav")), "wb") as file:
        file.setparams((channels, 2, rate, 0, "NONE", "not compressed"))
        file.writeframes(data)


def extract(root, name, target, duration, fingerprint):
    data = (root / (name + ".res")).read_bytes()
    # Only these exact uncompressed Godot resources are known to store s16le
    # stereo at this rate. Refuse unknown layouts rather than guessing codecs.
    if hashlib.sha256(data).hexdigest().upper() != fingerprint:
        raise ValueError(f"{name} changed. Re-export AudioStreamWAV with Godot.")
    length = 22050 * duration * 4
    pos = data.index(struct.pack("<I", length)) + 4
    save(target, 22050, 2, data[pos:pos + length])


def smooth(x):
    x = max(0, min(1, x))
    return x*x*(3-2*x)


def synth(name, duration):
    rng = random.Random(941)
    count = int(duration * RATE)
    low = phase = 0
    samples = array.array("h")
    for i in range(count):
        t = i/RATE
        w = math.tau*t
        noise = rng.uniform(-1, 1)
        low += .29 * (noise-low)
        phase += math.tau*(93+109*math.exp(-65*t))/RATE
        s = (.88*math.sin(phase)+.38*math.sin(phase*1.74))*math.exp(-28*t)
        s += 1.6*low*math.exp(-49*t)+.65*noise*math.exp(-175*t)
        if name == "Post":
            s = .65*s + sum(g*math.sin(w*f)*math.exp(-d*t) for g,f,d in
                            ((.53,434,6.5),(.38,733,9),(.36,1285,13),(.26,2197,25),(.18,3573,42)))
        elif name == "Hover":
            s = .22*math.sin(w*660)*math.exp(-48*t)
        elif name == "Click":
            s = (.31*math.sin(w*495)+.19*math.sin(w*990))*math.exp(-29*t)
        fade = smooth(t/.001)*smooth((count-i)/300)
        samples.append(int(31700*math.tanh(s)*fade))
    if sys.byteorder == "big":
        samples.byteswap()
    save(name, RATE, 1, samples.tobytes())


if __name__ == "__main__":
    root = Path(sys.argv[1])
    extract(root, "arquibancada", "Crowd", 10, "5D97D1008B18277C97A0189925D7048526098706475CF2D7612B4C3571A3031E")
    extract(root, "comemoracao", "Goal", 4, "3AA3FB93B6F3A6DAEF10CE2C5D245AC7C5F116D8C392D76D4F0A39E6B83CFDF9")
    for sound, length in (("Kick", .24), ("Post", .9), ("Hover", .075), ("Click", .14)):
        synth(sound, length)
