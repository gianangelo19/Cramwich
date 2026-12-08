"""Generate Cramwich's chiptune sound effects and music as WAV files (pure Python, no dependencies).

    python3 Tools/make_audio.py SourceArt/Audio

Everything is synthesised from square, triangle, saw and noise oscillators with simple envelopes,
the way 8-bit consoles did it, so the sounds are original and match the retro look.
"""
import math
import os
import random
import struct
import sys
import wave

SR = 22050
OUT = sys.argv[1] if len(sys.argv) > 1 else "Audio"
os.makedirs(OUT, exist_ok=True)


def write(name, samples, vol=0.8):
    peak = max(1e-6, max(abs(s) for s in samples))
    scale = vol / peak if peak > vol else 1.0
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s * scale)) * 32000)) for s in samples))


def osc(kind, phase, duty=0.5):
    p = phase % 1.0
    if kind == "sq":
        return 1.0 if p < duty else -1.0
    if kind == "tri":
        return 4 * abs(p - 0.5) - 1
    if kind == "saw":
        return 2 * p - 1
    if kind == "sin":
        return math.sin(2 * math.pi * p)
    return 0.0


class Noise:
    def __init__(self, seed=1):
        self.r = random.Random(seed)
        self.v = 0.0
        self.c = 0.0

    def sample(self, freq):
        self.c += freq / SR
        if self.c >= 1.0:
            self.c %= 1.0
            self.v = self.r.uniform(-1, 1)
        return self.v


def sfx(dur, f0, f1=None, kind="sq", duty=0.5, attack=0.005, decay=None, vib=0.0, vib_rate=8.0,
        noise=0.0, noise_f=8000, curve=1.0, arp=None, arp_rate=0.05, seed=3):
    """One sfxr-style blip: pitch slides f0 -> f1, optional noise, vibrato and arpeggio steps."""
    n = int(dur * SR)
    f1 = f0 if f1 is None else f1
    nz = Noise(seed)
    out = []
    ph = 0.0
    decay = dur if decay is None else decay
    for i in range(n):
        t = i / SR
        k = (t / dur) ** curve
        f = f0 + (f1 - f0) * k
        if arp:
            f *= arp[min(int(t / arp_rate), len(arp) - 1)]
        f *= 1.0 + vib * math.sin(2 * math.pi * vib_rate * t)
        ph += f / SR
        env = min(1.0, t / attack) * max(0.0, 1.0 - t / decay)
        s = osc(kind, ph, duty) * (1 - noise) + nz.sample(noise_f) * noise
        out.append(s * env)
    return out


def mix(*tracks, offsets=None):
    offsets = offsets or [0] * len(tracks)
    n = max(len(t) + int(o * SR) for t, o in zip(tracks, offsets))
    out = [0.0] * n
    for t, o in zip(tracks, offsets):
        s = int(o * SR)
        for i, v in enumerate(t):
            out[s + i] += v
    return out


def lowpass(x, a=0.2):
    y, out = 0.0, []
    for v in x:
        y += a * (v - y)
        out.append(y)
    return out


def note(n):
    """MIDI note -> Hz."""
    return 440.0 * 2 ** ((n - 69) / 12)


# ------------------------------------------------------------------ sound effects
write("SFX_Throw", mix(sfx(0.09, 1400, 500, "sq", 0.25, noise=0.35, noise_f=9000)), 0.45)
write("SFX_Hit", mix(sfx(0.07, 300, 120, "sq", 0.5, noise=0.55, noise_f=5000)), 0.6)
write("SFX_EnemyDie", mix(sfx(0.22, 520, 60, "sq", 0.5, curve=0.6),
                          sfx(0.18, 0, 0, noise=1.0, noise_f=3000, seed=5)), 0.6)
write("SFX_Crumb", sfx(0.07, 1250, 1900, "sq", 0.25, arp=[1, 1.5], arp_rate=0.035), 0.35)
write("SFX_Coin", mix(sfx(0.06, note(83), kind="sq", duty=0.5), sfx(0.25, note(88), kind="sq", duty=0.5),
                      offsets=[0, 0.06]), 0.45)
write("SFX_LevelUp", sfx(0.62, note(72), kind="sq", duty=0.5, arp=[1, 1.26, 1.5, 2, 1.5, 2, 2.52, 3],
                         arp_rate=0.075, decay=0.7), 0.5)
write("SFX_Chest", mix(sfx(0.5, 200, 1600, "saw", curve=0.7, decay=0.55),
                       sfx(0.6, note(84), kind="sq", duty=0.125, arp=[1, 1.5, 2, 2.5, 3, 4], arp_rate=0.06),
                       offsets=[0, 0.35]), 0.5)
write("SFX_Hurt", mix(sfx(0.25, 420, 90, "saw", noise=0.4, noise_f=2500, curve=0.5)), 0.6)
write("SFX_Jump", sfx(0.14, 300, 720, "sq", 0.25, curve=0.7), 0.35)
write("SFX_Bounce", sfx(0.45, 180, 900, "sin", vib=0.15, vib_rate=18, curve=0.5), 0.6)
write("SFX_Heal", sfx(0.45, note(76), kind="tri", arp=[1, 1.26, 1.5, 2], arp_rate=0.09), 0.55)
write("SFX_Magnet", mix(sfx(0.7, 120, 1400, "saw", vib=0.05, vib_rate=30, curve=1.4),
                        sfx(0.7, 0, noise=1.0, noise_f=12000, seed=9)), 0.4)
write("SFX_Boss", mix(sfx(1.4, 70, 55, "saw", vib=0.08, vib_rate=7, decay=1.5),
                      sfx(1.4, 105, 82, "sq", 0.3, vib=0.06, vib_rate=5, decay=1.5)), 0.7)
write("SFX_Select", sfx(0.08, note(84), kind="sq", duty=0.25, arp=[1, 1.5], arp_rate=0.04), 0.35)
write("SFX_Hover", sfx(0.03, note(91), kind="sq", duty=0.125), 0.2)
write("SFX_Death", sfx(1.2, note(72), kind="sq", duty=0.5, arp=[1, 0.94, 0.89, 0.84, 0.75, 0.71, 0.63, 0.5],
                       arp_rate=0.14, vib=0.02, vib_rate=6), 0.5)
write("SFX_Shield", mix(sfx(0.3, 1800, 1700, "tri", decay=0.3), sfx(0.3, 2700, 2600, "sq", 0.125, decay=0.2)), 0.45)
write("SFX_Slam", mix(sfx(0.35, 110, 40, "sin", curve=0.4), sfx(0.3, 0, noise=1.0, noise_f=1600, seed=2)), 0.75)
write("SFX_Splat", lowpass(sfx(0.25, 0, noise=1.0, noise_f=7000, seed=8), 0.25), 0.7)
write("SFX_Boomerang", sfx(0.25, 500, 900, "tri", vib=0.25, vib_rate=25), 0.4)
write("SFX_Dash", mix(sfx(0.22, 0, noise=1.0, noise_f=10000, seed=4), sfx(0.22, 900, 300, "sq", 0.125)), 0.45)
write("SFX_Slash", mix(sfx(0.12, 0, noise=1.0, noise_f=11000, attack=0.02, seed=6),
                      sfx(0.08, 2400, 700, "sq", 0.125, curve=0.6)), 0.4)
write("SFX_Buy", mix(sfx(0.08, note(88), kind="sq"), sfx(0.35, note(93), kind="sq"), offsets=[0, 0.08]), 0.45)
write("SFX_GameOver", sfx(1.6, note(67), kind="tri", arp=[1, 0.89, 0.84, 0.75, 0.66, 0.63, 0.56, 0.5],
                          arp_rate=0.2, decay=1.7), 0.6)
write("SFX_Warning", mix(sfx(0.25, 880, kind="sq"), sfx(0.25, 660, kind="sq"), sfx(0.25, 880, kind="sq"),
                         offsets=[0, 0.3, 0.6]), 0.4)


# ------------------------------------------------------------------ music
def song(bpm, bars, prog, lead_pattern, bass_style, drums, seed, lead_kind="sq", lead_duty=0.25,
         arp_on=True, swing=0.0):
    """A looping 4-channel chiptune: lead, arpeggio, bass, noise drums. prog = list of (root midi, minor?)."""
    rng = random.Random(seed)
    step = 60.0 / bpm / 4                     # 16th notes
    n_steps = bars * 16
    total = int(n_steps * step * SR)
    out = [0.0] * total
    nz = Noise(seed)

    def add_note(start_step, length_steps, freq, kind, vol, duty=0.5, decay=0.8, vib=0.0):
        s0 = int(start_step * step * SR)
        n = int(length_steps * step * SR)
        ph = 0.0
        for i in range(n):
            if s0 + i >= total:
                break
            t = i / SR
            f = freq * (1 + vib * math.sin(2 * math.pi * 6 * t) * min(1, t * 4))
            ph += f / SR
            env = min(1.0, t / 0.004) * (1.0 - decay * i / n)
            out[s0 + i] += osc(kind, ph, duty) * vol * env

    def add_drum(start_step, kind, vol):
        s0 = int(start_step * step * SR)
        if kind == "k":
            n = int(0.16 * SR)
            ph = 0.0
            for i in range(n):
                t = i / SR
                ph += (150 * math.exp(-t * 30) + 40) / SR
                out[(s0 + i) % total] += math.sin(2 * math.pi * ph) * vol * (1 - i / n)
        elif kind == "s":
            n = int(0.12 * SR)
            for i in range(n):
                out[(s0 + i) % total] += nz.sample(6000) * vol * (1 - i / n) ** 1.5
        elif kind == "h":
            n = int(0.035 * SR)
            for i in range(n):
                out[(s0 + i) % total] += nz.sample(16000) * vol * (1 - i / n)

    for bar in range(bars):
        root, minor = prog[bar % len(prog)]
        third = 3 if minor else 4
        chord = [root, root + third, root + 7]
        b0 = bar * 16
        # bass
        for k in range(16):
            if bass_style[k] == "x":
                add_note(b0 + k, 2, note(root - 12), "tri", 0.55, decay=0.3)
            elif bass_style[k] == "o":
                add_note(b0 + k, 2, note(root - 5), "tri", 0.5, decay=0.3)
        # arpeggio
        if arp_on:
            for k in range(16):
                add_note(b0 + k, 1, note(chord[k % 3] + 12), "sq", 0.09, duty=0.125, decay=0.6)
        # drums
        for k, ch in enumerate(drums):
            if ch != ".":
                add_drum(b0 + k, ch, {"k": 0.7, "s": 0.35, "h": 0.12}[ch])
        # lead: pattern of scale degrees over the chord, varied per phrase
        pat = lead_pattern[bar % len(lead_pattern)]
        for k, deg in pat:
            if deg is None:
                continue
            scale = [0, 2, 3, 5, 7, 8, 10] if minor else [0, 2, 4, 5, 7, 9, 11]
            mid = root + 12 + scale[deg % 7] + 12 * (deg // 7)
            length = 2 if k % 4 else 3
            add_note(b0 + k, length, note(mid), lead_kind, 0.22, duty=lead_duty, decay=0.5, vib=0.006)
    return out


# Run theme: C minor, i - VI - III - VII, 150 BPM, 16 bars
prog = [(60, True), (56, False), (63, False), (58, False)]
lead = [
    [(0, 0), (3, 2), (4, 4), (6, 2), (8, 4), (10, 5), (12, 4), (14, 2)],
    [(0, 2), (2, 4), (4, 7), (8, 6), (10, 4), (12, 2), (14, 4)],
    [(0, 4), (2, 2), (4, 0), (6, 2), (8, 4), (11, 7), (12, 6), (14, 4)],
    [(0, 6), (4, 4), (6, 5), (8, 6), (10, 7), (12, 8), (14, 9)],
    [(0, 7), (2, 7), (4, 6), (6, 4), (8, 2), (10, 4), (12, 2), (14, 0)],
    [(0, 2), (3, 4), (6, 2), (8, 0), (12, 2), (14, 4)],
    [(0, 4), (2, 6), (4, 7), (8, 9), (10, 7), (12, 6), (14, 4)],
    [(0, 6), (2, 5), (4, 4), (8, 2), (12, 1), (14, None)],
]
run = song(150, 16, prog, lead, "x.x.o.x.x.x.o.x.", "k.h.s.h.k.hks.h.", seed=11)
write("MUS_Run", run, 0.55)

# Menu theme: relaxed, Eb major, 104 BPM, 8 bars
mprog = [(63, False), (60, True), (56, False), (58, False)]
mlead = [
    [(0, 4), (4, 2), (8, 0), (12, 2)],
    [(0, 4), (6, 4), (8, 5), (12, 4)],
    [(0, 2), (4, 4), (8, 5), (12, 7)],
    [(0, 6), (8, 4), (12, None)],
]
menu = song(104, 8, mprog, mlead, "x.......o.......", "k...h...s...h.h.", seed=21, lead_kind="tri",
            lead_duty=0.5)
write("MUS_Menu", menu, 0.5)

# Boss theme: tense, A minor, 168 BPM, 8 bars
bprog = [(57, True), (57, True), (53, False), (55, False)]
blead = [
    [(0, 0), (2, 0), (4, 7), (6, 6), (8, 4), (10, 2), (12, 4), (14, 6)],
    [(0, 7), (2, 6), (4, 4), (8, 2), (10, 4), (12, 0), (14, 1)],
]
boss = song(168, 8, bprog, blead, "x.xxx.x.x.xxo.x.", "k.hkshk.k.hkshss", seed=31, lead_kind="saw")
write("MUS_Boss", boss, 0.55)
print("audio written to", OUT, sorted(os.listdir(OUT)))
