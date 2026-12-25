"""Frequency, Chroma and Ghostlight: a deck and its song, liquid colour, and ten small ghosts in a toy theatre.

Nothing is sampled. Every recording is worked out here from what makes it, and is CC0-1.0.
Generator: SPDX-License-Identifier: LGPL-2.1-only. Imported by generate_aelo_theme_audio.py.
"""
import sys
from pathlib import Path
import numpy as np

RATE = 44100; R = 32000; TAU = 2 * np.pi
BPM = 118; BEAT = 60 / BPM; BARS = 8; N = round(BARS * 4 * BEAT * R)      # 16.3 seconds, and round again
hz = lambda m: 440 * 2 ** ((m - 69) / 12)
tt = lambda s: np.arange(round(s * R)) / R


def band(x, lo, hi, order=2):
    f = np.fft.rfft(x); w = np.fft.rfftfreq(len(x), 1 / R); g = 1 / np.sqrt(1 + (w / max(hi, 1)) ** (2 * order))
    if lo: g *= 1 / np.sqrt(1 + (lo / np.maximum(w, 1e-3)) ** (2 * order))
    return np.fft.irfft(f * g, len(x))


def put(out, x, beat, g=1., swing=0.):
    """Into the loop at a beat; what runs over the end comes round to the front."""
    a = round((beat + swing) * BEAT * R) % N; i = (a + np.arange(len(x))) % N; np.add.at(out, i, x * g)


def echo(x, beats, back=.55, n=6, lo=350, hi=2600):
    """A tape echo: every repeat is duller than the last."""
    out = x.copy(); y = x
    for k in range(1, n + 1): y = band(np.roll(y, round(beats * BEAT * R)), lo, hi / (1 + .12 * k), 1) * back; out += y
    return out


def spring(x, wet=.3, secs=1.5, seed=3):
    """A spring reverb: it boings a little."""
    r = np.random.default_rng(seed); t = tt(secs); chirp = np.sin(TAU * (180 * t + 1500 * t ** 2 / secs)) * np.exp(-t * 5); ir = (r.normal(size=len(t)) * .5 + chirp) * np.exp(-t * 3.4); ir = band(ir, 260, 4200)
    ir /= np.sqrt((ir ** 2).sum()); n = len(x); k = np.zeros(n); m = min(n, len(ir)); k[:m] = ir[:m]; return x + wet * np.fft.irfft(np.fft.rfft(x) * np.fft.rfft(k), n)


def env(t, a, d, hold=0.): return np.clip(t / a, 0, 1) * np.exp(-np.clip(t - hold, 0, None) / d)
def saw(f, t, n=14, vib=None):
    p = TAU * f * t if vib is None else TAU * f * np.cumsum(vib) / R
    return sum(np.sin(k * p + k * .7) / k for k in range(1, n + 1) if f * k < R * .42)


def kick():
    t = tt(.36); f = 48 + 150 * np.exp(-t / .018); return np.tanh(2.1 * np.sin(TAU * np.cumsum(f) / R) * np.exp(-t / .12)) + .18 * np.random.default_rng(1).normal(size=len(t)) * np.exp(-t / .003)


def clap(seed=2):
    t = tt(.34); r = np.random.default_rng(seed); e = sum((t >= a) * np.exp(-np.clip(t - a, 0, None) / d) for a, d in ((0, .006), (.011, .006), (.021, .006), (.030, .075))); return band(r.normal(size=len(t)), 850, 7500) * e


def sub(m, beats):
    t = tt(beats * BEAT * .96); p = TAU * np.cumsum(hz(m) * (1 + .5 * np.exp(-t / .012))) / R; return (np.tanh(1.7 * np.sin(p)) + .35 * np.sin(2 * p) + .16 * np.sin(3 * p) * np.exp(-t / .2)) * np.clip(t / .006, 0, 1) * np.clip((t[-1] - t) / .03, 0, 1)


def pad(notes, beats, bright=2600):
    """Seven soft saws a note, slowly drifting against each other: velvet."""
    t = tt(beats * BEAT + .7); x = 0; r = np.random.default_rng(sum(notes))
    for m in notes:
        for d in (-.0045, -.002, .0016, .0041): x = x + saw(hz(m) * (1 + d), t + r.uniform(0, 1), 12)
    return band(x / len(notes), 120, bright, 1) * np.clip(t / .35, 0, 1) * np.clip((t[-1] - t) / .7, 0, 1)


def pluck(m, length=.5, tone=1.):
    t = tt(length); x = 0
    for d in (-.003, .003):
        for h in range(1, 13):
            if hz(m) * h < 12000: x = x + np.sin(TAU * hz(m) * (1 + d) * h * t + h) / h * np.exp(-t * (5 + 4.2 * h / tone))
    return x * np.clip(t / .002, 0, 1) * np.clip((length - t) / .03, 0, 1)


def ting(m, length=1.4):
    """A wine glass, struck with a fingernail."""
    t = tt(length); f = hz(m); return sum(g * np.sin(TAU * f * q * t) * np.exp(-t / d) for q, g, d in ((1, 1, .55), (2.005, .35, .3), (2.76, .32, .16), (5.4, .16, .06), (8.9, .06, .03))) * np.clip(t / .0015, 0, 1)


VOW = {'a': ((760, 90, 1), (1180, 110, .6), (2600, 160, .25)), 'o': ((430, 70, 1), (820, 90, .45), (2500, 160, .12)), 'u': ((330, 60, 1), (720, 80, .25), (2300, 150, .06)), 'e': ((480, 70, 1), (1850, 120, .42), (2500, 160, .3))}


def voice(m, beats, v='a', to=None, who=1, slide=0):
    """A sung note: a buzzing throat, and a mouth that changes shape."""
    L = beats * BEAT; t = tt(L + .10); r = np.random.default_rng(m * 7 + who); u = np.clip(t / L, 0, 1); vib = 1 + .008 * np.sin(TAU * (5.1 + .2 * who) * t + who) * np.clip((t - .16) / .25, 0, 1) + .002 * np.interp(t, np.linspace(0, t[-1], 40), r.normal(size=40)); f = hz(m) * vib * 2 ** (-slide / 12 * np.exp(-t / .05)) * (1 + .003 * (who - 2)); p = TAU * np.cumsum(f) / R; x = 0; to = to or v
    for h in range(1, 26):
        q = hz(m) * h
        if q > 6000: break
        g = sum(a1 * (1 - u) / (1 + ((q - c1) / b1) ** 2) + a2 * u / (1 + ((q - c2) / b2) ** 2) for (c1, b1, a1), (c2, b2, a2) in zip(VOW[v], VOW[to])); x = x + np.sin(h * p + h * who) * (g + .015) / h ** .45
    return (x + .05 * band(r.normal(size=len(t)), 1800, 7000)) * np.clip(t / .045, 0, 1) * np.clip((L + .06 - t) / .09, 0, 1)


def hat(open_=False, seed=1):
    d = .15 if open_ else .028; t = tt(.42 if open_ else .10); r = np.random.default_rng(seed); return band(r.normal(size=len(t)), 6800, 15500) * np.exp(-t / d)


def pump(o, depth=.62):
    """Everything soft bows to the kick."""
    b = (np.arange(N) / R / BEAT) % 1; return o * (1 - depth * np.exp(-b / .20) * np.clip(b / .01, 0, 1))


# B minor.  Two bars each: Bm9 | Gmaj9 | D add9 | A sus, A
CH = [(47, 54, 61, 62, 66), (43, 54, 57, 59, 66), (50, 57, 61, 64, 66), (45, 57, 61, 64, 71)]


def stem(name):
    o = np.zeros(N)
    if name == 'drums':
        for b in range(32): put(o, kick(), b, 1.)
        for b in range(1, 32, 2): put(o, clap(b), b, .34)
        put(o, kick(), 15.75, .5); put(o, kick(), 31.5, .5); put(o, clap(3), 31.75, .18); o = spring(o, .05, 1.)
    elif name == 'bass':
        for k, r in enumerate((35, 31, 38, 33)):
            for b, m, d in ((.5, 0, .45), (1.5, 0, .45), (2.25, 0, .2), (2.5, 0, .45), (3.5, 12, .4), (4.5, 0, .45), (5.5, 0, .45), (6.25, 7, .22), (6.5, 7, .4), (7.25, 12, .22), (7.5, 10 if k in (0, 3) else 11, .4)): put(o, sub(r + m, d), k * 8 + b, 1.)
    elif name == 'pad':
        for k, c in enumerate(CH): put(o, pad(c[1:], 8), k * 8, 1.)
        o = pump(spring(o, .25, 2.5), .7)
    elif name == 'choir':
        for k, c in enumerate(CH):
            for w in range(1, 4):
                for m, g in ((c[2] , .8), (c[3], .8), (c[4], 1.)): put(o, voice(m + (12 if w == 3 and m < 62 else 0), 7.6, 'u', 'a', w), k * 8 + .02 * w, .3 * g)
        o = pump(spring(o, .5, 2.8), .45)
    elif name == 'arp':
        for k, c in enumerate(CH):
            n = [c[1], c[2], c[4], c[2] + 12, c[3] + 12, c[4], c[2], c[4] + 12]
            for j in range(32): put(o, pluck(n[(j * 3) % 8], .42, .7 + .6 * np.sin(np.pi * (j / 32))), k * 8 + j / 4, .5 + .2 * (j % 4 == 0))
        o = pump(spring(echo(o, .75, .34, 3, 300, 5200), .2), .4)
    elif name == 'bells':
        for b, m in ((0, 78), (1.5, 81), (3, 85), (4.5, 83), (6, 78), (8, 78), (9.5, 81), (11, 83), (12.5, 81), (14, 74), (16, 78), (17.5, 81), (19, 85), (20.5, 88), (22, 85), (24, 85), (25.5, 83), (27, 81), (28.5, 76), (30, 73)): put(o, ting(m), b, .6)
        o = spring(echo(o, .75, .45, 5, 500, 6500), .3, 2.2)
    elif name == 'vox':
        for b, m, d, v, to, s in ((1, 66, .4, 'o', 'a', 1), (1.5, 69, .4, 'a', 'a', 0), (2, 73, .9, 'a', 'o', 2), (3.25, 71, .7, 'e', 'a', 0), (4, 69, .45, 'a', 'u', 0), (4.5, 66, 1.4, 'o', 'a', 1), (9, 66, .4, 'o', 'a', 1), (9.5, 69, .4, 'a', 'a', 0), (10, 71, 1.4, 'a', 'e', 2), (11.75, 69, .4, 'e', 'e', 0), (12.25, 66, 1.8, 'a', 'u', 0), (17, 69, .4, 'o', 'a', 1), (17.5, 73, .4, 'a', 'a', 0), (18, 76, 1.2, 'a', 'o', 2), (19.5, 74, .45, 'e', 'a', 0), (20, 73, .9, 'a', 'a', 0), (21, 69, 1.4, 'o', 'u', 0), (25, 73, .4, 'a', 'a', 1), (25.5, 71, .4, 'e', 'a', 0), (26, 69, .9, 'a', 'o', 0), (27, 64, 1.6, 'o', 'a', 1), (29, 66, .4, 'u', 'a', 0), (29.5, 69, .4, 'a', 'a', 0), (30, 71, 1.5, 'a', 'u', 2)): put(o, voice(m, d, v, to, 2, s) + .5 * voice(m, d, v, to, 1, s), b, .7)
        o = spring(echo(o, .75, .36, 4, 300, 4200), .35, 2.2)
    elif name == 'hats':
        for b in range(32):
            put(o, hat(True, b), b + .5, .55)
            for k in range(4): put(o, hat(False, b * 4 + k), b + k / 4 + (.03 if k % 2 else 0), .30 if k == 0 else .20 + .06 * (k == 3))
            if b % 4 == 3: put(o, ting(98, .08) * .3, b + .75, .5)
    elif name == 'lift':       # only after a drop: the whole sky sings
        for b, m, d in ((0, 78, 1.4), (1.5, 76, .45), (2, 74, .9), (3, 73, .9), (4, 74, 1.4), (5.5, 73, .45), (6, 69, 1.9), (8, 78, 1.4), (9.5, 76, .45), (10, 74, .9), (11, 81, .9), (12, 78, 2.9), (15, 76, .9), (16, 78, 1.4), (17.5, 81, .45), (18, 85, 1.4), (19.5, 83, .45), (20, 81, 1.9), (22, 78, 1.9), (24, 76, 1.4), (25.5, 78, .45), (26, 76, .9), (27, 73, .9), (28, 73, 1.9), (30, 69, 1.9)):
            t = tt(d * BEAT + .12); e = np.clip(t / .02, 0, 1) * np.clip((t[-1] - t) / .12, 0, 1); v = 1 + .004 * np.sin(TAU * 5.2 * t) * np.clip((t - .2) / .3, 0, 1); x = sum(saw(hz(m) * (1 + q), t, 14, v) for k, q in enumerate((-.007, -.003, .0005, .0035, .008))) + .6 * saw(hz(m - 12), t, 10); put(o, band(x, 250, 7500, 1) * e, b, .5)
        o = pump(spring(echo(o, .75, .3, 3, 300, 5200), .35, 2.4), .55)
    return o


def deck(name):
    r = np.random.default_rng(sum(map(ord, name)))
    if name == 'rise':       # what you hear while you hold the button
        t = tt(6); u = t / 6; f = 55 * 2 ** (3.2 * u); x = np.sin(TAU * np.cumsum(f) / R + 1.6 * np.sin(TAU * np.cumsum(f * 1.01) / R)) * (.35 + .65 * u); n = band(r.normal(size=len(t)), 700, 9000) * u ** 2; gate = .55 + .45 * np.sign(np.sin(TAU * np.cumsum(2.3 * 2 ** (3.1 * u)) / R)); return (band(x, 60, 5000) * .6 + n * .7) * (1 - u + u * gate)
    if name == 'drop':
        t = tt(3.4); f = 31 + 150 * np.exp(-t / .05) + 30 * np.exp(-t / .5); x = np.tanh(3 * np.sin(TAU * np.cumsum(f) / R) * np.exp(-t / .85)); c = band(r.normal(size=len(t)), 500, 11000) * np.exp(-t / .55) * .45; k = band(r.normal(size=len(t)), 40, 700) * np.exp(-t / .13); return spring(x * 1.2 + c + k, .25, 1.5)
    if name == 'blade':      # one blade swings out and stops: air, then heavy crystal against its stop
        t = tt(.8); w = band(r.normal(size=len(t)), 500, 5200) * np.sin(np.pi * np.clip(t / .13, 0, 1)) ** 2 * .7; q = np.clip(t - .115, 0, None); k = (t >= .115) * (sum(g * np.sin(TAU * f * q) * np.exp(-q / d) for f, g, d in ((523, .5, .16), (1244, .4, .12), (2217, .25, .07), (3951, .15, .04))) + np.sin(TAU * np.cumsum(62 + 80 * np.exp(-q / .02)) / R) * np.exp(-q / .07) * 1.1); return spring(w + k, .18, 1.)
    if name == 'open':       # a sheet of glass slides out, and a chord lights up behind it
        t = tt(.9); w = band(r.normal(size=len(t)), 900, 7000) * np.sin(np.pi * np.clip(t / .22, 0, 1)) ** 2 * .6; x = w
        for k, m in enumerate((66, 73, 78, 81)): q = np.clip(t - .06 - .035 * k, 0, None); x = x + (q > 0) * ting(m, .9)[: len(t)] * 0 + (q > 0) * np.sin(TAU * hz(m) * q) * np.exp(-q / .28) * .4 + (q > 0) * np.sin(TAU * hz(m) * 2.76 * q) * np.exp(-q / .07) * .14
        return spring(x, .3, 1.2)
    if name == 'close':
        t = tt(.6); w = band(r.normal(size=len(t)), 700, 5200) * np.sin(np.pi * np.clip(t / .2, 0, 1)) ** 2 * .6; x = w
        for k, m in enumerate((78, 73, 66)): q = np.clip(t - .05 * k, 0, None); x = x + (q > 0) * np.sin(TAU * hz(m) * q) * np.exp(-q / .13) * .4
        return spring(x, .2, .8)
    if name == 'key': t = tt(.35); return ting(86, .35) * .6 + band(r.normal(size=len(t)), 1800, 9000) * np.exp(-t / .004) * .9 + np.sin(TAU * 260 * t) * np.exp(-t / .015) * .7
    if name == 'tick': t = tt(.05); return np.sin(TAU * 2600 * t) * np.exp(-t / .004) + .5 * np.sin(TAU * 900 * t) * np.exp(-t / .008)
    if name == 'needle':     # the needle finds the groove
        t = tt(1.6); c = np.zeros(len(t)); i = r.integers(0, len(t) - 40, 70); c[i] = r.uniform(-1, 1, 70); return band(c, 700, 7000) * 3 * np.exp(-t / .9) + band(r.normal(size=len(t)), 200, 4200) * .10 * np.exp(-t / .8) + np.sin(TAU * 88 * t) * np.exp(-t / .06) * .9
    if name == 'crackle': n = 4 * R; c = np.zeros(n); i = r.integers(0, n - 40, 60); c[i] = r.uniform(-1, 1, 60) ** 3; return np.fft.irfft(np.fft.rfft(c) * np.fft.rfft(np.exp(-np.arange(n) / 9) * np.sin(np.arange(n) * .9)), n) + .02 * band(r.normal(size=n), 300, 5000)
    if name == 'back':       # you turn the record with your hand
        t = tt(.42); f = 900 * np.abs(np.cos(np.pi * t / .42)) + 120; return band(np.sin(TAU * np.cumsum(f) / R + 2 * np.sin(TAU * np.cumsum(f * .51) / R)) + .6 * r.normal(size=len(t)), 260, 5200) * np.sin(np.pi * t / .42) ** .6
    if name == 'pay': x = np.zeros(round(1.2 * R)); y = ting(85, 1.); x[: len(y)] += y; z = ting(90, 1.); i = round(.11 * R); x[i:i + len(z)] += z; return x
    if name == 'mute': t = tt(.5); return np.sin(TAU * np.cumsum(420 * np.exp(-t / .14) + 50) / R) * np.exp(-t / .16) + ting(66, .5) * .4
    if name == 'solo': t = tt(.3); return np.sin(TAU * np.cumsum(120 + 500 * (t / .3) ** 2) / R) * np.sin(np.pi * t / .3) * .8
    if name == 'pull':       # a string of light is plucked
        t = tt(1.1); return spring(pluck(54, 1.1, 2.2) + .5 * pluck(66, 1.1, 1.6), .35, 1.5)
    raise KeyError(name)


STEMS = {'drums': (.78, 32000), 'pad': (.40, 22050), 'choir': (.36, 22050), 'vox': (.42, 22050), 'arp': (.34, 22050), 'bells': (.34, 32000), 'hats': (.20, 32000), 'bass': (.60, 16000), 'lift': (.40, 22050)}
DECK = {'rise': .5, 'drop': .95, 'blade': .6, 'open': .5, 'close': .4, 'key': .32, 'tick': .2, 'needle': .5, 'crackle': .16, 'back': .45, 'pay': .4, 'mute': .5, 'solo': .35, 'pull': .5}




def bubble(f, d=.09, up=.6): t = tt(d + .05); return np.sin(TAU * np.cumsum(f * (1 + up * np.clip(t / d, 0, 1) ** 1.6)) / R) * np.exp(-t / (d * .42)) * np.clip(t / .0025, 0, 1)
def add(o, x, at, g=1.): i = round(at * R); n = min(len(x), len(o) - i); o[i:i + n] += x[:n] * g if n > 0 else 0
def loop(x, fade): n = round(fade * R); y = x[n:].copy(); k = np.linspace(0, 1, n); y[-n:] = y[-n:] * np.sqrt(1 - k) + x[:n] * np.sqrt(k); return y
def slowly(n, rate, r): m = max(4, int(n / R * rate) + 3); return np.interp(np.linspace(0, m - 1, n), np.arange(m), r.uniform(0, 1, m))
def wet(f, L, r):          # a finger round the rim of a wine glass
    t = tt(L); w = 1 + .0016 * np.sin(TAU * 4.7 * t) + .001 * np.sin(TAU * 1.3 * t); p = TAU * np.cumsum(f * w) / R; return (np.sin(p) + .22 * np.sin(2.003 * p) + .06 * np.sin(4.1 * p)) * (.8 + .2 * np.sin(TAU * 6.3 * t + 1)) + .03 * band(r.normal(size=len(t)), 1500, 6000)


def chroma(n):
    r = np.random.default_rng(sum(map(ord, n)))
    if n == 'drip': x = np.zeros(round(.5 * R)); add(x, bubble(620, .07, 1.1), 0); add(x, bubble(1350, .03, .5), .012, .4); return spring(x, .25, .9)
    if n == 'plop': x = np.zeros(round(.9 * R)); add(x, bubble(240, .16, 1.5), .02); add(x, bubble(520, .08, 1.), .10, .5); add(x, band(r.normal(size=round(.12 * R)), 500, 5000) * np.exp(-tt(.12) / .02), 0, .35); [add(x, bubble(r.uniform(700, 1800), .035, .6), .16 + .05 * k + r.uniform(0, .04), .22) for k in range(6)]; return spring(x, .2, 1.)
    if n == 'glass': return spring(ting(74, 1.1) + .5 * ting(81, 1.1), .2, 1.2)
    if n == 'touch': return ting(86, .5) * .7 + np.pad(bubble(900, .03, .4), (0, round(.5 * R)))[: round(.5 * R)] * .5
    if n == 'open':          # a drop swells into a sheet
        t = tt(1.1); f = 130 * (1 + 2.1 * np.clip(t / .45, 0, 1) ** 1.4); x = np.sin(TAU * np.cumsum(f) / R) * np.sin(np.pi * np.clip(t / .55, 0, 1)) * .8; w = band(r.normal(size=len(t)), 300, 3200) * np.sin(np.pi * np.clip(t / .5, 0, 1)) ** 2 * .35; y = x + w
        for k, m in enumerate((62, 69, 74, 78)): add(y, wet(hz(m), .8, r) * np.sin(np.pi * tt(.8) / .8) ** .7 * .16, .18 + .05 * k)
        return spring(y, .3, 1.4)
    if n == 'shut': x = np.zeros(round(.9 * R)); t = tt(.3); add(x, np.sin(TAU * np.cumsum(420 * np.exp(-t / .12) + 90) / R) * np.sin(np.pi * t / .3), 0, .8); add(x, chroma('plop'), .24, .9); return x
    if n == 'drink':         # a bottle fills: the note climbs, and the liquid gurgles
        L = 2.1; t = tt(L); u = t / L; f = 170 * 2 ** (1.75 * u ** 1.3); g = .5 + .5 * np.sin(TAU * np.cumsum(7.5 + 5 * u) / R); x = np.sin(TAU * np.cumsum(f * (1 + .10 * g)) / R) * g ** 1.6 * .7 + band(r.normal(size=len(t)), 250, 2600) * (.18 + .5 * g ** 2) * .55
        for k in range(26): add(x, bubble(r.uniform(300, 700) * (1 + 1.3 * k / 26), r.uniform(.04, .09), .9), k * L / 28, .35)
        x *= np.clip(t / .08, 0, 1) * np.clip((L - t) / .15, 0, 1); y = np.zeros(round(3. * R)); add(y, x, 0); add(y, chroma('glass'), 2.02, .5); return spring(y, .16, 1.2)
    if n == 'pour':
        L = 1.9; t = tt(L); u = t / L; g = .5 + .5 * np.sin(TAU * np.cumsum(10 - 3 * u) / R); x = band(r.normal(size=len(t)), 300, 4800) * (.35 + .35 * g) * np.sin(np.pi * u) ** .6
        for k in range(40): add(x, bubble(r.uniform(420, 1500), r.uniform(.025, .07), .8), r.uniform(0, L - .15), .3)
        y = np.zeros(round(2.8 * R)); add(y, x, 0); [add(y, wet(hz(m), 1.4, r) * np.sin(np.pi * tt(1.4) / 1.4) * .15, .9 + .07 * k) for k, m in enumerate((66, 73, 78, 81))]; return spring(y, .22, 1.5)
    if n == 'back':          # every colour comes home
        L = 3.4; t = tt(L); y = band(r.normal(size=len(t)), 200, 6500) * np.sin(np.pi * np.clip(t / 1.8, 0, 1)) ** 2 * .5
        for k, m in enumerate((50, 57, 62, 66, 69, 74, 78, 81, 86)): add(y, wet(hz(m), 2.4, r) * np.clip(tt(2.4) / .3, 0, 1) * np.exp(-tt(2.4) / 1.1) * .2, .12 * k); add(y, ting(m + 12, 1.4), .12 * k + .1, .22)
        return spring(y, .4, 2.4)
    if n == 'stretch': t = tt(.6); u = t / .6; return np.sin(TAU * np.cumsum(300 + 620 * u ** 2 + 30 * np.sin(TAU * 26 * t)) / R) * np.sin(np.pi * u) ** .7 * .6 + band(r.normal(size=len(t)), 800, 4000) * np.sin(np.pi * u) * .2
    if n == 'snap': x = np.zeros(round(.5 * R)); add(x, bubble(380, .06, 2.2), 0); add(x, bubble(1100, .04, .8), .05, .6); add(x, ting(90, .4), .01, .25); return x
    if n == 'tick': return bubble(1500, .018, .4)
    if n == 'coin': x = np.zeros(round(1.1 * R)); add(x, ting(88, .9), 0); add(x, ting(93, .9), .1); return x
    if n == 'rain':          # outside the window
        L = 7.; m = round(L * R); x = band(r.normal(size=m), 300, 3000) * .35 * (.8 + .2 * slowly(m, 1.2, r)) + band(r.normal(size=m), 40, 220) * .5
        for k in range(520): i = r.integers(0, m - 2000); d = band(np.concatenate([r.normal(size=60), np.zeros(740)]), 1200, 7000); x[i:i + 800] += d * r.uniform(.05, .5) ** 2 * 6
        return loop(x, .8)
    if n == 'room':          # a very slow chord, played on glasses
        L = 21.; x = np.zeros(round(L * R))
        for at, ms in ((0, (50, 57, 66, 69, 76)), (5, (47, 54, 62, 69, 73)), (10, (43, 55, 62, 66, 73)), (15, (45, 57, 64, 71, 73))):
            for k, m in enumerate(ms): q = tt(6.2); add(x, (wet(hz(m), 6.2, r) * .5 + saw(hz(m), q, 5) * .10) * np.sin(np.pi * q / 6.2) ** .8, at + .13 * k - (0 if at else 0), .5 / (1 + .15 * k))
        for at, m in ((1.6, 78), (3.4, 81), (6.8, 76), (8.6, 73), (11.4, 78), (12.9, 85), (16.6, 83), (18.2, 76)): add(x, ting(m, 1.6), at, .16)
        return loop(spring(x, .5, 2.8), 1.)


def tine(m, L=1.6): t = tt(L); f = hz(m); r = np.random.default_rng(m); return (np.sin(TAU * f * t) * np.exp(-t / .62) + .30 * np.sin(TAU * f * 3.98 * t) * np.exp(-t / .16) + .14 * np.sin(TAU * f * 9.6 * t) * np.exp(-t / .035)) * np.clip(t / .001, 0, 1) + .05 * band(r.normal(size=len(t)), 2500, 9000) * np.exp(-t / .004)
def oo(f, L, seed=1, air=.10):          # Wisp: a small round voice. f is a list of (moment, pitch)
    t = tt(L); r = np.random.default_rng(seed); p = np.interp(t / L, [a for a, _ in f], [np.log2(b) for _, b in f]); k = np.hanning(1400); k /= k.sum(); p = np.convolve(np.pad(p, 700, 'edge'), k, 'same')[700:-700]; ph = TAU * np.cumsum(2 ** p * (1 + .012 * np.sin(TAU * 6.2 * t) * np.clip(t / .15, 0, 1))) / R
    return (np.sin(ph) + .34 * np.sin(2 * ph) + .12 * np.sin(3 * ph) + .05 * np.sin(4 * ph) + air * band(r.normal(size=len(t)), 500, 2600)) * np.clip(t / .03, 0, 1) * np.clip((L - t) / .09, 0, 1)
def clink(L=.7, fs=(1830, 2710, 4120, 5980), d=.10, seed=2): t = tt(L); r = np.random.default_rng(seed); return sum(np.sin(TAU * f * t + r.uniform(0, 6)) * np.exp(-t / (d / (1 + .5 * i))) / (1 + .6 * i) for i, f in enumerate(fs)) * np.clip(t / .0008, 0, 1)
def puff(L, lo, hi, r, shape=.5): t = tt(L); u = t / L; return band(r.normal(size=len(t)), lo, hi) * np.sin(np.pi * u ** shape) ** 2


def ghostlight(n):
    r = np.random.default_rng(sum(map(ord, n)))
    if n == 'touch': return spring(tine(81, .9), .18, 1.)
    if n == 'tick': return clink(.06, (3200, 5100), .012)
    if n == 'coin': x = np.zeros(round(1.2 * R)); add(x, tine(86), 0); add(x, tine(93), .09); return spring(x, .15, 1.)
    if n == 'flame':          # the wick catches
        x = np.zeros(round(1.7 * R)); add(x, puff(.12, 1500, 8000, r, .4), 0, .5); t = tt(1.4); fl = band(r.normal(size=len(t)), 90, 900) * np.clip(t / .05, 0, 1) * np.exp(-t / .38) * (.7 + .5 * slowly(len(t), 22, r)); add(x, fl, .09, 1.5); [add(x, tine(m, 1.2), .16 + .055 * k, .28) for k, m in enumerate((74, 78, 81, 86))]; return spring(x, .25, 1.3)
    if n == 'lift':           # the handle, the glass, and then the light goes out of the world
        x = np.zeros(round(2.2 * R)); add(x, clink(.5, (930, 1710, 2630, 3900), .07), 0, .7); add(x, clink(.7), .07, .5); t = tt(1.9); u = t / 1.9; add(x, np.sin(TAU * np.cumsum(92 * 2 ** (-1.1 * u)) / R) * np.sin(np.pi * u ** .5) ** 1.4, .1, 1.1); add(x, puff(1.7, 160, 1500, r, .6), .1, .55)
        for k, m in enumerate((86, 81, 77, 74, 69)): add(x, tine(m, 1.3)[::-1][: round(1.1 * R)] * np.clip((1.1 - tt(1.1)) / .05, 0, 1), .15 + .09 * k, .25)
        return spring(x, .35, 1.8)
    if n == 'set': x = np.zeros(round(1.5 * R)); add(x, clink(.4, (410, 890, 1730, 2600), .05), .02, .9); add(x, clink(.5), .09, .35); add(x, puff(.9, 200, 2200, r, .5), 0, .35); [add(x, tine(m, 1.2), .12 + .06 * k, .28) for k, m in enumerate((69, 74, 78, 81))]; return spring(x, .25, 1.2)
    if n == 'shutter':        # an old camera with a flash bulb
        x = np.zeros(round(1.9 * R)); add(x, clink(.09, (1400, 2900, 4700), .012), 0, .9); t = tt(1.2); add(x, band(r.normal(size=len(t)), 200, 9000) * np.exp(-t / .07) * np.clip(t / .002, 0, 1), .025, 1.5); add(x, np.sin(TAU * np.cumsum(120 * np.exp(-t / .1) + 45) / R) * np.exp(-t / .12), .025, 1.1); add(x, clink(.1, (1150, 2500, 3900), .014), .13, .7); [add(x, clink(.05, (r.uniform(2500, 4500), 6000), .01), .32 + .055 * k, .28) for k in range(9)]; t = tt(1.4); add(x, np.sin(TAU * np.cumsum(2400 + 5200 * (t / 1.4) ** .6) / R) * np.exp(-t / .5) * np.clip(t / .2, 0, 1), .1, .035); return spring(x, .2, 1.1)
    if n == 'print': x = np.zeros(round(2. * R)); [add(x, tine(m, 1.3), .075 * k, .5 - .03 * k) for k, m in enumerate((69, 74, 76, 81, 86, 88))]; add(x, puff(1.1, 2500, 9000, r, .6), 0, .10); return spring(x, .35, 1.8)
    if n == 'boo': return spring(oo([(0, 520), (.25, 760), (.55, 640), (1, 430)], .62), .22, 1.1)
    if n == 'eek': return spring(oo([(0, 700), (.18, 1240), (.6, 1130), (1, 900)], .38, 4), .2, .9)
    if n == 'hee': x = np.zeros(round(1.3 * R)); [add(x, oo([(0, 700 + 90 * (k % 3)), (.3, 980 + 70 * (k % 2)), (1, 720)], .13, k, .16), .115 * k + .012 * (k % 2), .9 - .07 * k) for k in range(6)]; return spring(x, .18, 1.)
    if n == 'yawn': return spring(oo([(0, 430), (.35, 660), (.6, 560), (1, 300)], 1.25, 7, .28), .25, 1.3)
    if n == 'sigh': return spring(oo([(0, 610), (.3, 700), (1, 470)], .5, 9, .2) * .7, .3, 1.2)
    if n == 'open': x = np.zeros(round(1.5 * R)); [add(x, clink(.05, (r.uniform(1700, 2600), 4300), .012, k), .028 * k, .28) for k in range(6)]; [add(x, tine(m, 1.2), .06 + .05 * k, .42) for k, m in enumerate((74, 78, 81, 85, 86))]; add(x, puff(.5, 400, 3500, r, .6), 0, .25); return spring(x, .25, 1.2)
    if n == 'shut': x = np.zeros(round(1.2 * R)); [add(x, tine(m, .9), .05 * k, .4) for k, m in enumerate((86, 81, 78, 74))]; [add(x, clink(.05, (r.uniform(1700, 2600), 4300), .012, k), .02 + .024 * k, .28) for k in range(6)]; add(x, clink(.2, (640, 1500, 2700), .03), .2, .6); return spring(x, .2, 1.)
    if n == 'cloth':          # velvet, brass rings, a rope
        x = np.zeros(round(2.2 * R)); add(x, puff(1.5, 120, 2400, r, .7), 0, 1.2); add(x, puff(.8, 80, 700, r, .5), .8, .8); [add(x, clink(.12, (r.uniform(1800, 3400), r.uniform(3600, 5200), 6900), .02, k), .05 + 1.05 * (k / 16) ** .8, .14) for k in range(17)]; t = tt(.3); add(x, np.sin(TAU * np.cumsum(95 * np.exp(-t / .09) + 40) / R) * np.exp(-t / .08), 1.16, .9); return spring(x, .3, 1.5)
    if n == 'echo': x = np.zeros(round(2.4 * R)); [add(x, tine(m, 1.2), .16 * k, .6 * .8 ** k) for k, m in enumerate((74, 81, 78, 86, 81, 90, 86))]; [add(x, tine(m, 1.)[::-1], .1 + .16 * k, .22) for k, m in enumerate((86, 90, 93))]; return spring(x, .5, 2.)
    if n == 'found':          # one more ghost on the roll
        x = np.zeros(round(2.4 * R)); [add(x, tine(m), at, g) for at, m, g in ((0, 74, .6), (.14, 78, .6), (.28, 81, .6), (.44, 86, .8), (.44, 78, .4), (.44, 69, .4), (.62, 90, .35), (.72, 93, .3))]; return spring(x, .3, 1.8)
    if n == 'crickets':
        L = 9.; m = round(L * R); x = band(r.normal(size=m), 60, 420) * .30 * (.5 + .6 * slowly(m, .5, r))
        for f, per, g, o in ((4310, .62, .055, .1), (4720, .83, .035, .4), (3950, 1.21, .03, .7)):
            k = o
            while k < L - .4:
                for j in range(3): t = tt(.035); add(x, np.sin(TAU * f * t) * np.sin(np.pi * t / t[-1]) ** 2, k + .055 * j, g)
                k += per * r.uniform(.92, 1.1)
        return loop(x, .8)
    if n == 'other':          # the other side: the air has a voice there
        L = 13.; m = round(L * R); t = tt(L)[:m]; x = np.zeros(m); 
        for f, w in ((330, 40), (495, 50), (742, 70), (1110, 110)): x += band(r.normal(size=m), f - w, f + w, 3) * (.15 + slowly(m, .35, r) ** 2) * (330 / f) ** .4 * 1.6
        for k, no in enumerate((38, 45, 50, 57)): x += np.sin(TAU * hz(no) * t + k) * (.4 + .6 * slowly(m, .25, r)) * .16
        for at, no in ((1.2, 81), (4., 77), (6.6, 86), (9.4, 74)): add(x, tine(no, 1.8)[::-1], at, .10)
        return loop(spring(x, .5, 2.6), 1.)
    if n == 'waltz':          # sixteen bars, a comb and a cylinder
        b = 60 / 132; L = 48 * b; N = round(L * R); x = np.zeros(N + round(3 * R)); Q = lambda at, m, g: add(x, tine(m, 1.7), at * b + r.uniform(0, .008), g)
        bars = (((62, 65, 69), ((0, 81), (1, 86), (2, 84))), ((61, 64, 69), ((0, 85), (2, 81))), ((62, 65, 69), ((0, 89), (1, 88), (2, 86))), ((58, 62, 67), ((0, 82), (2, 86))), ((55, 62, 70), ((0, 91), (1, 89), (2, 86))), ((57, 60, 65), ((0, 84), (1, 81), (2, 77))), ((57, 61, 64), ((0, 79), (1, 81), (2, 85))), ((57, 61, 67), ((0, 81),)),
                ((62, 65, 69), ((0, 81), (1, 86), (2, 84))), ((61, 64, 69), ((0, 85), (2, 81))), ((60, 65, 69), ((0, 89), (1, 91), (2, 93))), ((58, 62, 65), ((0, 94), (2, 89))), ((55, 58, 62), ((0, 91), (.5, 89), (1, 88), (2, 86))), ((57, 61, 64), ((0, 85), (1, 88), (2, 91))), ((50, 57, 65), ((0, 86), (.5, 89), (1, 93), (2, 98))), ((50, 57, 62), ((0, 86),)))
        for i, (c, mel) in enumerate(bars):
            Q(3 * i, c[0] - (12 if c[0] > 58 else 0), .55); [Q(3 * i + k, m, .22) for k in (1, 2) for m in c[1:]]; [Q(3 * i + a, m, .62) for a, m in mel]; [Q(3 * i + a + .5, m - 12, .10) for a, m in mel[:1]]
        y = x[:N].copy(); y[:len(x) - N] += x[N:]; w = spring(np.tile(y, 2), .28, 2.2)[N:]; return w
    raise KeyError(n)


def ooh(m, L, r, v=0, vow=(420, 860)):      # one ghost, singing: a round mouth, a little breath
    t = tt(L); vib = 1 + .010 * np.sin(TAU * (5.2 + .5 * v) * t + v) * np.clip((t - .25) / .5, 0, 1); p = TAU * hz(m) * np.cumsum(vib) / R; x = 0
    for h in range(1, 14):
        f = hz(m) * h
        if f > 5200: break
        g = 1 / (1 + ((f - vow[0]) / 170) ** 2) + .55 / (1 + ((f - vow[1]) / 210) ** 2) + .05; x = x + np.sin(h * p + v * h) * g / h ** .5
    return (x + .10 * band(r.normal(size=len(t)), 700, 3000)) * np.clip(t / .12, 0, 1) ** .7 * np.clip((L - t) / .25, 0, 1)


BARS = (((62, 65, 69), ((0, 81), (1, 86), (2, 84))), ((61, 64, 69), ((0, 85), (2, 81))), ((62, 65, 69), ((0, 89), (1, 88), (2, 86))), ((58, 62, 67), ((0, 82), (2, 86))), ((55, 62, 70), ((0, 91), (1, 89), (2, 86))), ((57, 60, 65), ((0, 84), (1, 81), (2, 77))), ((57, 61, 64), ((0, 79), (1, 81), (2, 85))), ((57, 61, 67), ((0, 81),)),
        ((62, 65, 69), ((0, 81), (1, 86), (2, 84))), ((61, 64, 69), ((0, 85), (2, 81))), ((60, 65, 69), ((0, 89), (1, 91), (2, 93))), ((58, 62, 65), ((0, 94), (2, 89))), ((55, 58, 62), ((0, 91), (.5, 89), (1, 88), (2, 86))), ((57, 61, 64), ((0, 85), (1, 88), (2, 91))), ((50, 57, 65), ((0, 86), (.5, 89), (1, 93), (2, 98))), ((50, 57, 62), ((0, 86),)))


def ghostlight2(n):
    r = np.random.default_rng(sum(map(ord, n)) + 5)
    if n == 'sing': return spring(ooh(74, 1.15, r, 1), .25, 1.4)
    if n == 'gasp':           # the lamp is lifted, and ten small ghosts notice the dark
        x = np.zeros(round(2. * R)); [add(x, oo([(0, 300 + 70 * k), (.22, 520 + 95 * k), (.5, 560 + 90 * k), (1, 380 + 60 * k)], .55 + .05 * (k % 4), k, .2), .02 + .035 * k * ((k * 7) % 3), .5) for k in range(9)]; return spring(x, .4, 1.8)
    if n == 'yay': x = np.zeros(round(2. * R)); [add(x, oo([(0, 420 + 60 * k), (.35, 700 + 105 * k), (.75, 780 + 100 * k), (1, 640 + 80 * k)], .75, k, .16), .03 * ((k * 5) % 7), .5) for k in range(9)]; [add(x, tine(m, 1.2), .3 + .06 * k, .3) for k, m in enumerate((74, 78, 81, 86))]; return spring(x, .3, 1.5)
    if n == 'whee': return spring(oo([(0, 620), (.3, 1250), (.5, 1150), (.7, 1420), (1, 760)], .8, 3, .14), .25, 1.2)
    if n == 'boing': t = tt(.4); return np.sin(TAU * np.cumsum(260 * (1 + .55 * np.sin(TAU * 11 * t) * np.exp(-t / .1)) * (1 + .9 * np.clip(t / .1, 0, 1))) / R) * np.exp(-t / .1) * np.clip(t / .004, 0, 1)
    if n == 'rope':           # a flat comes down: rope through a brass pulley, and a soft thump
        x = np.zeros(round(1.9 * R)); t = tt(1.); u = t / 1.; ch = np.clip(np.sin(TAU * np.cumsum(19 - 9 * u) / R), 0, 1) ** 3; add(x, band(r.normal(size=len(t)), 500, 3600) * ch * (1 - .5 * u), 0, .9); add(x, np.sin(TAU * np.cumsum(880 + 130 * np.sin(TAU * 3.1 * t) + 160 * u) / R) * ch * .10, 0, 1.); [add(x, clink(.09, (1900 + 80 * k, 3300, 5100), .012, k), .02 + .085 * k * (1 + .03 * k), .22) for k in range(9)]; t = tt(.3); add(x, np.sin(TAU * np.cumsum(130 * np.exp(-t / .06) + 52) / R) * np.exp(-t / .07), .92, 1.1); add(x, band(r.normal(size=len(t)), 200, 1500) * np.exp(-t / .03), .92, .5); return spring(x, .22, 1.2)
    if n == 'fly': return ghostlight2('rope')[: round(1.05 * R)][::-1] * np.clip((1.05 - tt(1.05)[: round(1.05 * R)]) / .1, 0, 1)
    if n == 'spot': x = np.zeros(round(1.2 * R)); t = tt(.25); add(x, np.sin(TAU * np.cumsum(170 * np.exp(-t / .03) + 60) / R) * np.exp(-t / .05), 0, 1.); add(x, clink(.2, (620, 1480, 2900, 4600), .03), 0, .8); add(x, puff(.7, 1500, 7000, r, .4), .02, .18); return spring(x, .35, 1.3)
    if n == 'clap':           # an empty theatre, clapping
        L = 4.2; m = round(L * R); x = np.zeros(m); e = lambda t: np.clip(t / .5, 0, 1) * np.clip((L - .5 - t) / 1.6, 0, 1)
        for k in range(620): at = r.uniform(0, L - .3); d = band(np.concatenate([r.normal(size=130), np.zeros(700)]), r.uniform(500, 1100), r.uniform(1800, 3800)); add(x, d, at, float(e(at)) * r.uniform(.2, 1))
        return spring(x, .45, 2.)
    if n == 'gala':           # the same waltz, with everybody: sixteen bars, twice as rich
        b = 60 / 132; N = round(48 * b * R); x = np.zeros(N + round(3.5 * R)); z = np.zeros_like(x)
        for i, (c, mel) in enumerate(BARS):
            at = 3 * i * b; [add(z, ooh(m, 3 * b + .2, r, k, (400, 800)), at, .17) for k, m in enumerate(c)]; root = c[0] - 24 if c[0] > 52 else c[0] - 12; q = tt(b * 1.3); add(x, (np.sin(TAU * hz(root) * q) + .4 * np.sin(TAU * hz(root) * 2 * q) + .15 * np.sin(TAU * hz(root) * 3 * q)) * np.exp(-q / .28) * np.clip(q / .006, 0, 1), at, .85)
            for k in (1, 2):
                for m in c: q = tt(.34); add(x, saw(hz(m), q, 7) * np.exp(-q / .09) * np.clip(q / .008, 0, 1), at + k * b, .11)
                add(x, band(r.normal(size=round(.05 * R)), 5000, 10000) * np.exp(-tt(.05) / .014), at + k * b, .10)
            for j, (a, m) in enumerate(mel):
                L = ((mel[j + 1][0] if j + 1 < len(mel) else 3) - a) * b; add(x, tine(m, 1.7), at + a * b, .55); add(z, ooh(m - 12, L + .12, r, 3, (520, 1000)), at + a * b, .42)
                if i >= 8: q = tt(L + .1); add(x, saw(hz(m - 12), q, 9, 1 + .009 * np.sin(TAU * 5.6 * q)) * np.clip(q / .07, 0, 1) * np.clip((L + .1 - q) / .1, 0, 1), at + a * b, .16)
            if i in (0, 8): add(x, puff(1.6, 3000, 10000, r, .25), at, .16)
        for i in (7, 15): t = tt(3 * b); add(x, band(r.normal(size=len(t)), 40, 160) * (t / t[-1]) ** 2, 3 * i * b, 1.2)
        y = x + z; o = y[:N].copy(); o[:len(y) - N] += y[N:]; return spring(np.tile(o, 2), .30, 2.2)[N:]
    return ghostlight(n)


SETS = {'ghostlight': (ghostlight, {'touch': .32, 'tick': .12, 'coin': .4, 'flame': .6, 'lift': .7, 'set': .55, 'shutter': .75, 'print': .4, 'boo': .42, 'eek': .42, 'hee': .4, 'yawn': .34, 'sigh': .3, 'open': .45, 'shut': .42, 'cloth': .6, 'echo': .45, 'found': .55, 'crickets': .22, 'other': .40, 'waltz': .45}), 'ghostlight2': (ghostlight2, {'touch': .32, 'tick': .12, 'coin': .4, 'flame': .6, 'lift': .7, 'set': .55, 'shutter': .75, 'print': .4, 'boo': .42, 'eek': .42, 'hee': .4, 'yawn': .34, 'sigh': .3, 'cloth': .6, 'echo': .45, 'found': .55, 'crickets': .22, 'other': .40, 'waltz': .45, 'sing': .4, 'gasp': .5, 'yay': .5, 'whee': .45, 'boing': .35, 'rope': .45, 'fly': .42, 'spot': .5, 'clap': .4, 'gala': .6}), 'chroma': (chroma, {'drip': .5, 'plop': .6, 'glass': .4, 'touch': .3, 'open': .6, 'shut': .6, 'drink': .7, 'pour': .6, 'back': .7, 'stretch': .35, 'snap': .5, 'tick': .2, 'coin': .4, 'rain': .16, 'room': .30})}




# ── what the viewer plays: (recording, how fast, how loud), some of them at once ──
SEMI = lambda *n: [2 ** (k / 12) for k in n]
STRINGS = (1, 1.122, 1.335, 1.498, 1.682, 2, 2.245, 2.67)
PLAY = {
    'frequency': {
        'focus': [[('tick', 1 + i * .07, .7)] for i in range(8)],
        'select': [[('blade', 1 + i * .03, .55), ('pull', STRINGS[i], .7)] for i in range(8)],
        'pluck': [[('pull', q, .75)] for q in STRINGS],
        'blade': [[('blade', .9 + i * .05, .5)] for i in range(8)],
        'press': [[('key', 1 + .12 * i, .8)] for i in range(4)],
        'tick': [[('tick', .7 + .2 * i, .55 + .1 * i)] for i in range(5)],
        'off': [[('mute', .9, .8)]], 'on': [[('mute', 1.4, .8)]],
        'scratch': [[('back', 1, .6)], [('back', .8, .7)]],
        'needle': [[('needle', 1.12, .7)]], 'arrive': [[('needle', 1, 1)]],
        'open': [[('open', 1, .8)]], 'close': [[('close', 1, .7)]], 'pay': [[('pay', 1, .8)]], 'send': [[('pay', .84, .7)]],
        'drop': [[('drop', 1.06, .55)], [('drop', 1.03, .75)], [('drop', 1, .95)]],
    },
    # Drops of glass. A tool answers like one of them, and a colour like five glasses in tune.
    'chroma': {
        'focus': [[('drip', 1 + .07 * i, .55)] for i in range(6)],
        'press': [[('snap', .9 + .06 * i, .8)] for i in range(6)],
        'touch': [[('touch', 1 + .09 * i, .9)] for i in range(5)],
        'pearl': [[('drip', 1 + .12 * i, .7), ('glass', q, .5)] for i, q in enumerate((1, 1.122, 1.26, 1.498, 1.68))],
        'tick': [[('tick', .7 + .2 * i, .8)] for i in range(5)],
        'ripple': [[('plop', q, .6)] for q in (.85, 1, 1.2)],
        'fall': [[('back', 1, .7)]], 'grow': [[('open', 1, .7)]], 'glass': [[('glass', 1, .5)]],
        'take': [[('snap', 1, .9)]], 'put': [[('plop', 1, .9)]],
        'stretch': [[('stretch', 1, .6)]], 'let': [[('stretch', 1.4, .4)]], 'snap': [[('snap', .94, 1)]],
        'drink': [[('drink', 1, 1)]], 'pour': [[('pour', 1, 1)]], 'land': [[('plop', 1, 1)]], 'home': [[('back', 1, 1)]],
        'open': [[('open', 1, .9)]], 'close': [[('shut', 1, .8)]], 'pay': [[('coin', 1, .8)]], 'send': [[('coin', .84, .7)]],
        'none': [[('drip', .8, .5)]], 'apply': [[('plop', 1.1, .7), ('glass', 1.498, .5)]], 'on': [[('drip', 1.3, .8)]], 'off': [[('drip', .85, .8)]],
    },
    # Ten small ghosts, a note each. Under them: rope, brass, canvas and an old lamp.
    'ghostlight': {
        'sing': [[('sing', 2 ** ((n - 3) / 12), .8)] for n in (-7, -5, -3, 0, 2, 4, 5, 7, 9, 12)],
        'press': [[('sing', 2 ** ((n - 3) / 12), 1), ('tick', 1, .8)] for n in (-7, -5, -3, 0, 2, 4, 5, 7, 9, 12)],
        'touch': [[('touch', q, .9)] for q in (1, 1.189, 1.335, 1.498, 1.782)],
        'dial': [[('touch', 1.1 + .12 * i, .8), ('tick', 1, .7)] for i in range(4)],
        'tick': [[('tick', .7 + .2 * i, .9)] for i in range(5)],
        'creak': [[('rope', 1.3 + .1 * i, .4, .30)] for i in range(4)],
        'boing': [[('boing', q, .9)] for q in (.9, 1.05, 1.2)], 'whee': [[('whee', q, .8)] for q in (.9, 1.05, 1.2)],
        'eek': [[('eek', 1, .5)]], 'hee': [[('hee', 1, .5)], [('hee', 1.12, .7)]], 'gasp': [[('gasp', 1, .9)]], 'yay': [[('yay', 1, .8)]], 'yawn': [[('yawn', 1, .8)]],
        'sigh': [[('sigh', .85 + .09 * i, .6)] for i in range(6)],
        'open': [[('rope', 1, .9)]], 'close': [[('fly', 1, .8)]],
        'rise': [[('fly', 1.1 - .1 * i, .7)] for i in range(4)], 'land': [[('set', .8 + .12 * i, .7)] for i in range(4)],
        'cloth': [[('cloth', q, 1)] for q in (1, .9, 1.1)], 'spot': [[('spot', q, .9)] for q in (1, 1.1, .9)],
        'lift': [[('lift', 1, 1)]], 'home': [[('set', 1, 1)]], 'shutter': [[('shutter', 1, 1)]], 'print': [[('print', 1, .8)]], 'found': [[('found', 1, 1)]],
        'echo': [[('echo', 1, 1)]], 'gone': [[('echo', .8, .6)]], 'sight': [[('echo', .8, .7)]], 'comet': [[('whee', 1, .8), ('found', 1.4, .5)]],
        'pay': [[('coin', 1, .8)]], 'send': [[('coin', .84, .7)]], 'clap': [[('clap', 1, 1)]], 'arrive': [[('flame', 1, 1)]],
        'none': [[('boing', .8, .5)]], 'on': [[('touch', 1.5, .8)]], 'off': [[('touch', .8, .8)]],
    },
}
CUES = {theme: tuple(table) for theme, table in PLAY.items()}
MANY = {(theme, key): len(takes) for theme, table in PLAY.items() for key, takes in table.items()}
HARD = ('drop',)      # what may arrive like a blow
SOURCE = {'frequency': (deck, DECK), 'chroma': SETS['chroma'], 'ghostlight': SETS['ghostlight2']}
_made = {}


def spun(x, rate, out=RATE):
    """At another speed, and at the rate it is stored in: a clean resampling in one step."""
    n = max(8, round(len(x) * out / R / rate)); pad = np.concatenate([x, np.zeros(max(64, len(x) // 8))]); m = round(len(pad) * n / len(x))
    f = np.fft.rfft(pad); g = np.zeros(m // 2 + 1, complex); k = min(len(f), len(g)); g[:k] = f[:k]; return np.fft.irfft(g, m)[:n] * m / len(pad)


def raw(theme, name):
    if (theme, name) not in _made:
        make, peaks = SOURCE[theme]; x = np.asarray(make(name), float); _made[theme, name] = x / np.abs(x).max() * peaks[name]
    return _made[theme, name]


def phrase(theme, key, step=0):
    """One cue, as it is stored: quiet, beginning and ending in silence, with nothing harsher than a tick in it."""
    takes = PLAY[theme][key][step]; parts = [spun(raw(theme, take[0]), take[1])[:round(take[3] * RATE) if take[3:] else None] * take[2] for take in takes]
    x = np.zeros(max(map(len, parts)))
    for p in parts: x[:len(p)] += p
    full = max(SOURCE[theme][1][take[0]] * take[2] for take in takes); peak = .150 * min(full, 1.) ** .72
    x = band44(x, 28, 9000); x *= peak / np.abs(x).max()
    steep = np.abs(np.diff(x)).max()
    if steep > (edge := .055 if key in HARD else .030): x = band44(x, 28, 5200); x *= min(1., edge / np.abs(np.diff(x)).max())
    a = min(len(x) // 8, 24); e = min(len(x) // 3, round(.03 * RATE)); x[:a] *= np.linspace(0, 1, a); x[-e:] *= np.linspace(1, 0, e) ** 1.5
    return np.rint(x * 32767).astype('<i2')


def band44(x, lo, hi):
    n = len(x) + 2048; f = np.fft.rfft(x, n); w = np.fft.rfftfreq(n, 1 / RATE)
    return np.fft.irfft(f / np.sqrt(1 + (w / hi) ** 6) / np.sqrt(1 + (lo / np.maximum(w, 1e-3)) ** 4), n)[:len(x)]


def round_(x, rate):
    m = round(len(x) * rate / R); f = np.fft.rfft(x); g = np.zeros(m // 2 + 1, complex); k = min(len(f), len(g)); g[:k] = f[:k]; return np.fft.irfft(g, m)


def loops(theme):
    """What goes on behind a theme: parts of one length, one after the other, at half the usual rate."""
    make, peaks = SOURCE[theme]; names = {'chroma': ('rain', 'room'), 'ghostlight': ('waltz', 'other', 'crickets', 'gala')}[theme]; made = {n: np.asarray(make(n), float) for n in names}; out = []
    n = round(20 * RATE / 2) if theme == 'chroma' else round(len(made['waltz']) * RATE / 2 / R)
    for name in names:
        x = made[name]
        if theme == 'chroma': x = np.tile(x, max(1, round(n / (RATE / 2) * R / len(x))))
        elif len(x) != len(made['waltz']): m = round(1.5 * R); x = loop(np.tile(x, 4)[:len(made['waltz']) + m], 1.5)      # night has no beat: it runs into itself
        f = np.fft.rfft(x); g = np.zeros(n // 2 + 1, complex); k = min(len(f), len(g)); g[:k] = f[:k]; x = np.fft.irfft(g, n); out.append(x / np.abs(x).max() * peaks[name])
    return np.rint(np.concatenate(out) * 32767).astype('<i2')


def song():
    """Frequency's song: a file for every blade, each at the rate it needs. They are all sixteen and a bit seconds long."""
    for name in (*STEMS, 'crackle', 'rise'):
        s = name in STEMS; x = stem(name) if s else np.asarray(deck(name), float); peak, rate = STEMS[name] if s else (DECK[name], 22050)
        if name == 'rise': x[-160:] *= np.linspace(1, 0, 160)
        x = round_(x, rate); x = x / np.abs(x).max() * peak; yield f'frequency_song_{name}.wav', np.rint(x * 32767).astype('<i2'), rate
