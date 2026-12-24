"""The sounds of Paradox: a clock whose hand comes off, the cuts you make with it, and everything that comes through them.

Nothing is sampled. All recordings are CC0-1.0. Generator: SPDX-License-Identifier: LGPL-2.1-only.
"""
import numpy as np
import aelo_night_audio as night
from aelo_night_audio import (AH, LOOP, OO, RATE, TAU, Take, bell, bowed, choir, clock, dice, finished, glass, gust, hiss, hz, iron, placed,
                              rumble, shaped, string, struck, swell, thud, tine, wander)
from aelo_void_audio import debris, marble, splinter

night.ROOMS['paradox'] = (2.6, 4200, (9, 17, 31, 53, 83), .44)      # very large, and clear
SCALE = (0, 2, 4, 7, 9, 12, 14, 16)                                 # over D, wide open and bright


def tick(rng, size=1., wood=.35):
    """An escapement: the tooth lets go, pushes, and drops. Three small knocks, never quite the same."""
    n = round(.07 * RATE * size); out = np.zeros(n)
    for at, g, f in ((0, .55, 4300), (.0042, .40, 3300), (.0105, 1., 2500)):
        f *= rng.uniform(.96, 1.05) / size; i = round(at * size * RATE)
        x = struck(((f, 1, .0055 * size), (f * 1.83, .6, .0035 * size), (f * 2.9, .3, .002 * size), (610 / size, wood, .011 * size)), .055 * size, .14, rng, .5)
        x = x[:n - i]; out[i:i + len(x)] += g * x / np.abs(x).max()
    return out


def clunk(rng, f=1.):
    """A brass detent dropping home."""
    a = thud(92 * f, .055, rng, .7); b = iron(62 + 12 * np.log2(f), .45, rng, 1.5, .5); c = tick(rng, 1.7, .8); out = np.zeros(max(len(a), len(b), len(c)) + 400)
    for x, g, at in ((c, .5, 0), (a, 1., 260), (b, .55, 250)): out[at:at + len(x)] += g * x / np.abs(x).max()
    return out


def chime(note, length, rng, ring=1., soft=.8):
    """A struck steel rod in a long case."""
    f = float(hz(note)); rows = []
    for r, g, d in ((1, 1, 1.5), (2.002, .36, .9), (2.76, .20, .42), (4.07, .16, .30), (5.40, .09, .16), (8.93, .04, .05), (.5, .10, 1.2)): s = rng.uniform(.10, .45); rows += [(f * r - s, .55 * g, d * ring), (f * r + s, .45 * g, d * ring * .93)]
    return struck(rows, length, soft, rng, .22)


def row(length, times, rng, size=lambda u: 1., level=lambda u: 1.):
    """Many ticks at the times given."""
    out = np.zeros(round(length * RATE) + RATE // 4)
    for i, at in enumerate(times):
        if not 0 <= at < length: continue
        u = at / length; x = tick(rng, size(u) * (1. if i % 2 else 1.09)); k = round(at * RATE); out[k:k + len(x)] += level(u) * x[:len(out) - k]
    return out[:round(length * RATE)]


def rush(length, low, high, rng, up=True):
    """A stack of tones that all climb, or all fall, and pass each other."""
    t = clock(length); out = np.zeros(len(t))
    for k in range(7):
        at = (k / 7 + t / length * .85) % 1; at = at if up else 1 - at
        out += np.sin(TAU * np.cumsum(low * (high / low) ** at) / RATE + rng.uniform(0, TAU)) * np.sin(np.pi * at) ** 2
    return out


def later(x): return x[::-1]


def gasp(x, length):
    """Backwards, and cut off dead at the end."""
    x = x[:round(length * RATE)][::-1].copy(); t = np.arange(len(x)) / RATE; return x * np.clip((t[-1] - t) / .006, 0, 1)


def fit(x, n): return np.pad(x, (0, max(0, n - len(x))))[:n]


def lake(rng, length=.5, high=7600, low=260, d=.030, rows=3):
    """Ice cracking far across a lake: the high part of the crack always arrives first, so it falls like a shot."""
    t = clock(length); out = np.zeros(len(t))
    for k in range(rows):
        at = .018 * k * rng.uniform(.6, 1.4); u = np.clip(t - at, 0, None); f = low + (high - low) * np.exp(-u / (d * rng.uniform(.7, 1.3)))
        out += (t >= at) * np.sin(TAU * np.cumsum(f) / RATE) * np.exp(-u / (d * 3.2)) * rng.uniform(.5, 1.) / (1 + k * .5)
    return out + .5 * fit(splinter(min(.2, length), rng), len(t))


def shard(note, length, rng, ring=1.):
    """One piece of sea crystal, tapped: high, a little out of tune with itself, and it rings long."""
    f = float(hz(note)); rows = []
    for r, g, d in ((1, 1, .62), (1.507, .42, .40), (2.32, .34, .26), (2.89, .22, .18), (3.93, .16, .10), (5.61, .09, .05), (.5, .16, .30)): s = rng.uniform(.3, 1.6); rows += [(f * r - s, .55 * g, d * ring), (f * r + s, .45 * g, d * ring * .9)]
    return struck(rows, length, .5, rng, .16)


def stutter(x, grain, times, rng=None, tight=1.):
    """The record jumps: the first moment again and again, and then at last what comes after it."""
    n = round(grain * RATE); g = x[:n].copy(); e = round(.002 * RATE); g[:e] *= np.linspace(0, 1, e); g[-e:] *= np.linspace(1, 0, e); parts = []
    for k in range(times): m = max(200, round(n * tight ** k)); h = g[:m].copy(); h[-e:] *= np.linspace(1, 0, e); parts.append(h * (.7 + .3 * k / max(1, times - 1)))
    return np.concatenate(parts + [x])


def drop(rng, length=2.8, size=1.):
    """The blow. You feel it before you hear it, and it falls away under you."""
    t = clock(length); f = 27 + 128 * np.exp(-t / .055) + 34 * np.exp(-t / (.42 * size)); x = np.tanh(2.6 * np.sin(TAU * np.cumsum(f) / RATE) * np.exp(-t / (.62 * size)))
    y = hiss(len(t), 40, 1500, rng) * np.exp(-t / .16) * np.clip(t / .002, 0, 1); z = hiss(len(t), 900, 9000, rng) * np.exp(-t / .035); return 1.15 * x + .8 * y + .5 * z


def pop(low=420, high=1500, d=.07, ring=.02):
    """One hole in the film closes."""
    t = clock(d + .06); f = low + (high - low) * np.clip(t / d, 0, 1) ** 1.7; return np.sin(TAU * np.cumsum(f) / RATE) * np.clip(t / .004, 0, 1) * np.where(t < d, .35 + .65 * t / d, np.exp(-(t - d) / ring))


def stretch(rng, length=.6, low=240, high=1300, up=True):
    """Wet film pulled thin: it squeaks in little slips, and it hisses."""
    t = clock(length); u = t / length if up else 1 - t / length; w = wander(len(t), 13, rng); f = low * (high / low) ** (u ** 1.4) * (1 + .16 * w); g = np.clip(.5 + .5 * np.sin(TAU * np.cumsum(16 + 44 * u) / RATE), 0, 1) ** 2
    x = np.sin(TAU * np.cumsum(f) / RATE + 1.4 * np.sin(TAU * np.cumsum(f * 2.01) / RATE)); return (x * (.25 + .75 * g) * .5 + hiss(len(t), 1400, 8800, rng) * (.18 + .30 * g)) * np.sin(np.pi * np.clip(t / length, 0, 1)) ** .5


def by(x, length=.9, at=.45, near_=.10, fall=.24):
    """It comes towards you, and it is gone."""
    t = clock(length); p = np.cumsum(1 - fall * np.tanh((t - at) / .09)); return np.interp(p, np.arange(len(x)), x, 0, 0) / (1 + ((t - at) / near_) ** 2) * np.clip((length - t) / .08, 0, 1)


def flight(rng, length, notes):
    """Zoom. Wind that keeps climbing, light that keeps climbing, and every age going past with its own instrument."""
    n = round(length * RATE); t = clock(length); u = t / length; k = .35 + .65 * np.clip(np.sin(np.pi * np.clip(u * .86 + .08, 0, 1)), 0, 1); out = []
    out += [(fit(rush(length, 90, 5600, rng), n) * k, 0, .85, .7), (hiss(n, 300, 1500, rng) * k * (.55 + .45 * np.sin(TAU * np.cumsum(3.4 + 5 * (1 - u)) / RATE)), 0, .5, .6), (fit(rumble(length, rng, 30, 130), n) * k, 0, .7, .6)]
    up = np.zeros(n)
    for j in range(5): q = (u * 1.15 + j / 5) % 1; up += np.sin(TAU * np.cumsum(110 * 2 ** (4 * q)) / RATE) * np.sin(np.pi * q) ** 2
    out += [(up * k * fit(swell(t, .4, length * .4, .6), n), 0, .20, 1.2)]
    kinds = [lambda m: string(m, 1., rng, .8, .1), lambda m: tine(m, 1., rng, .8, 26), lambda m: choir((m, m + 7), 1., AH, rng, 2), lambda m: chime(m, 1., rng, 1.), lambda m: row(1., np.arange(9) * .11, rng, lambda v: 1.3), lambda m: bell(m, 1., .9, rng, 1.), lambda m: shard(m + 12, 1., rng, .9), lambda m: bowed((m, m + 7), 1., rng, 2, .4)]
    at = .10; j = 0
    while at < length - .55:
        out += [(by(kinds[j % 8](notes[j % len(notes)]), .8, .40, .11), at, .85, .9), (by(hiss(RATE, 500, 5200, rng), .5, .25, .05), at + .15, .5, .7)]; at += (.17 + .20 * at / length) * rng.uniform(.85, 1.15); j += 1
    return out


def under(length, rng, low=90, high=900, rate=3.):
    """What you hear with your head in the water."""
    n = round(length * RATE); return hiss(n, low, high, rng, 2) * (.35 + .65 * wander(n, rate, rng))


def shatter(rng, length=1.6, count=170):
    n = round(length * RATE); return fit(splinter(.3, rng), n) + .8 * fit(lake(rng, .6, 6800, 120, .05, 4), n) + .9 * debris(length, count, rng, 1500, 8200, .0, 3.4, 1.3)


def openup(rng):
    """The film tears from a slit, its holes run together, and clear light rings behind it. Closing it is this very recording played backwards."""
    t = Take(1.2).add(stretch(rng, .52, 200, 1500), 0, .75, .5).add(rush(.55, 200, 4200, rng) * swell(clock(.55), .12, .25, .2), 0, .30, .5).add(thud(82, .07, rng, .4), 0, .5, .4)
    for k, at in enumerate(np.sort(rng.uniform(.12, .56, 9))): t.add(pop(300 + 90 * k, 900 + 190 * k, .035 + .03 * rng.random()), at, .22 + .02 * k, .8)
    for k, n in enumerate((74, 81, 86, 90)): t.add(shard(n, .8, rng, .7), .46 + .030 * k, .34 - .04 * k, 1.3)
    return t


def sing(note, length, rng, bright=1.):
    """A thin blade of glass and bronze, set ringing: high, and it shivers."""
    f = float(hz(note)); rows = []
    for r, g, d in ((1, .8, .9), (2.756, 1., .75), (5.404, .7, .5), (8.933, .4 * bright, .3), (11.34, .22 * bright, .2)): s = rng.uniform(1.5, 5.); rows += [(f * r - s, .5 * g, d), (f * r + s, .5 * g, d * .9)]
    return struck(rows, length, .35, rng, .10)


def swish(rng, length=.34, low=500, high=9000, at=.42):
    """The air it goes through."""
    n = round(length * RATE); return by(fit(rush(length * 1.3, low, high, rng), round(length * 1.6 * RATE)), length, at * length, .05, .3) + .5 * by(hiss(round(length * 1.6 * RATE), high * .4, high, rng), length, at * length, .03, .3)[:n]


def cue(key, i, rng):
    if key == 'take':                                                                                                            # the hand comes off: three ticks, each slower, a blade drawn out of a clock, and the world holds its breath
        t = Take(3.4)
        for at, g in ((0, .9), (.13, .8), (.33, .7)): t.add(tick(rng, .9 - .2 * at, .35), at, g, .6)
        t.add(clunk(rng, .8), .34, .8, .5).add(gasp(sing(81, .5, rng), .42), .22, .55, .9).add(swish(rng, .5, 700, 9000, .5), .30, .8, .8).add(sing(74, 1.8, rng, 1.3), .52, .75, 1.3).add(shard(86, 1.4, rng, 1.2), .54, .4, 1.4)
        return t.add(drop(rng, 1.6, .8), .56, .62, .6).add(gasp(choir((62, 69, 74), 1., AH, rng, 2), .9), .0, .26, 1.2).add(under(1.9, rng, 80, 700) * swell(clock(1.9), .3, .5, 1.1), .7, .30, 1.2), 3.2, 1.1
    if key == 'put':                                                                                                             # and goes home: it slides back in, locks, and the ticking runs up to speed again
        t = Take(2.4).add(gasp(sing(76, .6, rng), .40), 0, .6, .9).add(stretch(rng, .34, 300, 1300, False), .05, .45, .6).add(clunk(rng, 1.), .40, 1., .5).add(thud(73, .10, rng, .4), .40, .7, .4)
        for k, at in enumerate((.62, .86, 1.04, 1.18, 1.30)): t.add(tick(rng, .8 + .06 * k, .3), at, .55 + .07 * k, .6)
        for k, n in enumerate((62, 69, 74, 78)): t.add(chime(n, 1.4, rng, 1.), .44 + .03 * k, .34, 1.2)
        return t, 2.2, 1.
    if key == 'swing': return Take(.6).add(swish(rng, .32, 500, 7000, .4), 0, .8, .7).add(sing(86, .5, rng, .7), .06, .22, 1.1), .6, .9
    if key == 'slash':                                                                                                           # through the picture: air, glass, and then the cut starts to sing
        n = (74, 78, 81)[i % 3]; t = Take(2.6).add(swish(rng, .30, 700, 9500, .3), 0, 1., .7).add(lake(rng, .5, 9500, 300, .022, 5), .05, .95, .9).add(splinter(.25, rng), .06, .6, .8).add(sing(n, 1.7, rng, 1.2), .07, .55, 1.4).add(thud((70, 60, 48)[i % 3], .12 + .06 * i, rng, .5), .06, .9 + .3 * i, .4)
        for k in range(5 + 3 * i): t.add(shard(n + (0, 7, 12, 16, 19, 24, 12, 19)[k % 8], .9, rng, .7), .10 + .045 * k * rng.uniform(.8, 1.2), .30 - .02 * k, 1.4)
        if i == 2: t.add(drop(rng, 1.8, 1.), .05, 1.0, .5).add(debris(1.2, 90, rng, 1800, 8800, 0, 2., 1.), .1, .6, 1.2)
        return t, (1.9, 2., 2.3)[i % 3], 1.1
    if key == 'rip':                                                                                                             # it opens, and the other place sounds through it
        t = Take(2.4).add(stretch(rng, .62, 160, 1700), 0, .85, .6).add(rush(.7, 160, 3800, rng) * swell(clock(.7), .18, .3, .2), 0, .4, .6)
        for k, at in enumerate(np.sort(rng.uniform(.10, .62, 13))): t.add(pop(260 + 80 * k, 800 + 170 * k, .03 + .03 * rng.random()), at, .20 + .015 * k, .9)
        return t.add(choir((62, 69, 74, 78), 1.7, AH, rng, 3) * swell(clock(1.7), .35, .4, .9), .30, .36, 1.6).add(string(57, 1.6, rng, .8, .1), .34, .30, 1.4), 2.2, 1.
    if key == 'turn': return Take(1.4).add(stutter(chime(74, .9, rng, 1.), .040, 3), 0, .7, 1.1).add(row(.4, np.arange(6) * .045, rng, lambda v: 1.2), 0, .5, .7).add(pop(300, 1500, .10, .03), .02, .5, .8).add(shard(81, .8, rng, .7), .14, .4, 1.3), 1.4, 1.
    if key == 'snip':                                                                                                            # a window, cut in two, and both halves give up
        t = Take(1.9).add(swish(rng, .26, 800, 9500, .3), 0, 1., .6).add(sing(79, 1., rng, 1.), .05, .5, 1.2).add(lake(rng, .3, 8800, 400, .016, 3), .04, .8, .7).add(stretch(rng, .40, 1500, 300, False), .10, .6, .6)
        for k, at in enumerate((.50, .60, .69, .76, .82)): t.add(pop(600 + 150 * k, 1700 + 200 * k, .045, .02), at, .5 - .05 * k, .9)
        return t.add(debris(.7, 24, rng, 2200, 8600, 0, 2., .8), .08, .45, 1.1), 1.7, .95
    if key == 'tear':                                                                                                            # one tear, all the way round the screen
        t = Take(2.6).add(stretch(rng, 1.25, 120, 1900), 0, 1., .6).add(rush(1.3, 120, 5200, rng) * swell(clock(1.3), .5, .5, .2), 0, .6, .7).add(thud(52, .2, rng, .4), 0, .8, .4)
        for k, at in enumerate(np.linspace(.06, 1.16, 9)): t.add(lake(rng, .3, 5200 + 420 * k, 260, .014, 2), at * rng.uniform(.96, 1.04), .40, 1.).add(shard(62 + SCALE[k % 8], .7, rng, .5), at + .02, .28, 1.3)
        return t, 2.2, 1.
    if key == 'coil':                                                                                                            # and it winds itself up: a spring and a scale that run ahead of each other, and a lid that clicks shut
        t = Take(3.4); at = 0.
        for k in range(26): u = k / 25; t.add(tick(rng, .7 + .8 * u, .25), at, .75 - .25 * u, .6); (k % 2 == 0) and t.add(shard(62 + SCALE[(k // 2) % 8] + 12 * (k // 16), .8, rng, .6), at + .004, .34, 1.3); at += .028 + .075 * u ** 2
        for k, n in enumerate((50, 57, 62, 66, 69, 74)): t.add(chime(n, 1.8, rng, 1.1), at + .012 * k, .42, 1.3)
        return t.add(clunk(rng, .9), at, .9, .6).add(gasp(glass((74, 78, 81), 1., rng), at), 0, .26, 1.), 3.2, 1.05
    n_ = SCALE[i % 8]
    if key == 'focus': return Take(.7).add(later(shard(74 + n_, .11, rng, .3)), 0, .5, .4).add(shard(74 + n_, .6, rng, .45), .075, .8, 1.2), .8, 1.
    if key == 'select': return Take(1.9).add(stutter(shard(62 + n_, 1.4, rng, 1.2), .045, 2), 0, 1., 1.1).add(shard(74 + n_, 1., rng, .8), .09, .5, 1.3).add(marble(50 + n_, .3, rng, .3), 0, .5, .5), 1.9, 1.
    if key == 'tick': return Take(.16).add(tick(rng, .8, .2), 0, .8, .4).add(shard(98, .1, rng, .06), .003, .35, .6), .18, .6
    if key == 'click': return Take(.6).add(lake(rng, .16, 5200, 420, .010, 2), 0, .7, .4).add(marble(74, .3, rng, .3), .004, .9, .8), .7, .8
    if key == 'lift': return Take(.6).add(later(shard(69, .18, rng, .3)), 0, .7, .5).add(clunk(rng, 1.6), .17, .5, .5), .6, .8
    if key == 'lock': return Take(.8).add(clunk(rng, 1.1), 0, .9, .6).add(shard(74, .6, rng, .5), .01, .5, 1.1), .9, 1.
    if key == 'bell': return Take(2.).add(stutter(bell(86, 1.5, .5, rng, .5), .07, 2), 0, 1., 1.), 2.2, 1.
    if key in ('open', 'close'): return openup(dice('paradox/openup')), 1.2, .8
    if key == 'slip':                                                                                                            # a hole opens, somebody else's hour sounds through it, and it closes
        m = (62, 66, 69, 74)[i % 4]; x = (string(m, 1.2, rng, .8, .1), tine(m, 1.2, rng, .8, 26), choir((m, m + 7), 1.2, AH, rng, 2), chime(m, 1.2, rng, 1.))[i % 4]
        return Take(2.).add(pop(180, 520 + 60 * i, .11, .05), 0, .9, .7).add(stretch(rng, .30, 300, 1100), .02, .40, .7).add(x[:len(x)] * swell(clock(len(x) / RATE), .10, .6, .4)[:len(x)], .12, .34, 1.3).add(stretch(rng, .26, 300, 1200, False), 1.22, .30, .7).add(pop(500, 1900 + 200 * i, .05), 1.46, .6, .9), 2., 1.1
    if key == 'crack':                                                                                                           # three blows from the other side. every one runs further than the last
        g = (.55, .8, 1.1)[i % 3]; t = Take(1.4).add(thud((62, 54, 46)[i % 3], (.12, .18, .28)[i % 3], rng, .5), 0, 1.2 * g, .5)
        for k, at in enumerate(np.cumsum(rng.uniform(.012, .055, (4, 7, 12)[i % 3])) - .012): t.add(lake(rng, .5, rng.uniform(5200, 9000), rng.uniform(140, 420), rng.uniform(.014, .040), 3), at, g * (1. - .05 * k), .9)
        return t.add(debris(.9, (12, 26, 60)[i % 3], rng, 2600, 9000, .02, 2., .6), .04, .35 * g, 1.1).add(shard((86, 81, 74)[i % 3], .9, rng, .8), .01, .28, 1.4).add(gasp(glass((74, 81, 86), .5, rng), .42), .05, .16 * (i + 1), 1.), (1., 1.1, .62)[i % 3], 1.05
    if key == 'smash':                                                                                                           # boom. it all goes past you, and then you are flying
        t = Take(6.4).add(drop(rng, 3., 1.25), 0, 2.1, .5).add(shatter(rng, 2.2, 300), .012, 1.15, 1.2).add(gust(1.2, 90, 4200, rng, .8), .01, .8, 1.).add(thud(33, .5, rng, .3), .0, 1.2, .4)
        for k in range(9): t.add(by(debris(1., 40, rng, 1800, 9000, 0, 1., .9), .6, .22 + .02 * k, .07), .06 + .07 * k, .75 - .05 * k, 1.4)
        for x, at, g, w in flight(rng, 3.75, (62, 69, 74, 66, 78, 71, 64, 81)): t.add(x, .30 + at, g * .60, w)
        for k, n in enumerate((38, 50, 57, 62, 66, 69, 76)): t.add(chime(n, 2.3, rng, 1.2), 3.92 + .014 * k, .40, 1.3)
        return t.add(choir((50, 57, 62, 66, 69), 4., AH, rng, 3) * swell(clock(4.), 3., .4, .6), .3, .55, 1.7, .4).add(stretch(rng, .5, 200, 1500), 3.55, .35, .8).add(pop(260, 1300, .10, .05), 4.0, .5, .9), 6.2, 1.15
    if key == 'appear': return Take(.9).add(gasp(shard(86, .7, rng, .6), .60), 0, .6, 1.).add(gasp(shard(93, .7, rng, .5), .60), .04, .3, 1.2).add(rush(.6, 500, 6000, rng) * swell(clock(.6), .5, .05, .04), 0, .16, .7), 1., 1.
    if key == 'photo':
        t = Take(1.8).add(clunk(rng, 1.7), 0, .8, .4).add(lake(rng, .3, 8200, 600, .014, 2), .05, .9, .7).add(hiss(round(.5 * RATE), 300, 5200, rng) * np.exp(-clock(.5) / .10) * np.clip(clock(.5) / .004, 0, 1), .05, .7, 1.2)
        return t.add(stutter(shard(81, .8, rng, .7), .04, 3), .16, .4, 1.2), 1.9, 1.
    if key == 'break':                                                                                                           # the tick sticks, everything goes, and then it hangs there and shines
        x = tick(rng, 1.6, .4); t = Take(5.); at = 0.
        for k in range(3): t.add(x, at, .5 + .16 * k, .4); at += .040 * .8 ** k
        t.add(drop(rng, 2.2, .7), at, 1.5, .5).add(shatter(rng, 2.6, 260), at, 1.25, 1.1).add(later(choir((62, 66, 69, 74), .6, AH, rng, 2) * swell(clock(.6), .01, .05, .5)), at + .05, .3, .5)
        t.add(rush(1.1, 50, 2600, rng, False) * swell(clock(1.1), .02, .2, .85), at, .5, .9)
        for k in range(12): m = 74 + SCALE[int(rng.integers(0, 8))]; t.add(shard(m + 12 * (k % 2), 1.2, rng, .9), at + .35 + .22 * k * rng.uniform(.8, 1.2), .20, 1.6)
        return t.add(glass((74, 81, 86, 90), 3.4, rng) * swell(clock(3.4), .5, .9, 1.9), at + .35, .6, 1.8, .6).add(chime(50, 2.6, rng, 1.5), at + .02, .4, 1.4), 5.2, 1.2
    if key == 'mend':                                                                                                            # boom again, and all the way back through, quicker
        t = Take(5.).add(drop(rng, 2.4, 1.), 0, 1.9, .5).add(shatter(rng, 1.8, 240), .01, 1.05, 1.2).add(gust(1., 90, 4200, rng, .8), .01, .7, 1.)
        for k in range(6): t.add(by(debris(1., 40, rng, 1800, 9000, 0, 1., .9), .6, .22 + .02 * k, .07), .06 + .07 * k, .7 - .05 * k, 1.4)
        for x, at, g, w in flight(rng, 2.45, (74, 69, 78, 62, 81, 66)): t.add(x, .26 + at, g * .56, w)
        for k, n in enumerate((50, 57, 62, 66, 69, 76)): t.add(chime(n, 2., rng, 1.1), 2.62 + .012 * k, .45, 1.2)
        return t.add(pop(260, 1300, .10, .05), 2.62, .5, .9).add(row(1.4, np.arange(3) * .5 + .4, rng, lambda u: 1.2), 2.62, .4, .8), 4.9, 1.1
    if key == 'rewind':
        t = Take(1.5).add(rush(1.05, 160, 2600, rng, False) * swell(clock(1.05), .1, .7, .1), 0, .35, .6)
        for k in range(12): t.add(gasp(shard(86 - SCALE[k % 8], .4, rng, .4), .14), .085 * k, .42, .6)
        return t.add(clunk(rng, 1.1), 1.03, .9, .7).add(shard(74, .4, rng, .4), 1.04, .4, 1.), 1.7, .9
    if key == 'message':                                                                                                         # somebody, from another time
        t = Take(1.2).add(later(shard(81, .16, rng, .3)), 0, .5, .5).add(shard(81, .8, rng, .9), .11, 1., 1.1).add(shard(86, .8, rng, .9), .25, .9, 1.2)
        return t.add(pop(420, 1700, .06), .10, .5, .8).add(marble(62, .4, rng, .3), .11, .6, .6), 1.2, .9
    if key == 'still':                                                                                                           # time is in pieces: every piece turns over the same moment, back and forth
        n = 6 * RATE; t = Take(6., True).add(hiss(n, 60, 420, rng, 2, True) * (.4 + .6 * wander(n, .6, rng, True)), 0, .5, .5)
        for k, m in enumerate((62, 74, 81, 86)): f = round(float(hz(m)) * 6) / 6; x = np.arange(n) / RATE; t.add(np.sin(TAU * f * x) * (.55 + .45 * np.sin(TAU * x * (k + 1) / 6 + k)), 0, .13, 1.2)
        for k, at in enumerate((.3, 1.4, 2.1, 3.3, 4.2, 5.1)): x = shard((81, 86, 78, 90, 83, 74)[k], .5, rng, .5); t.add(np.concatenate((gasp(x, .30), x)), at, .20, 1.4)
        return t, 6., .8
    t = Take(3.); x = tick(rng, 1.5, .5); y = tick(rng, 1.3, .4)                                                                # arrive: a clear morning. tick, tock. then it stops
    t.add(x, .06, .8, .9).add(y, .50, .8, .9).add(bell(74, .9, 1.6, rng, 1.), .06, .14, 1.8).add(hiss(round(.9 * RATE), 300, 2400, rng) * swell(clock(.9), .3, .4, .06), 0, .12, 1.2)
    t.add(gasp(choir((62, 69, 74), .8, AH, rng, 2), .50), .42, .5, .6).add(gasp(bell(62, .8, 1.2, rng, 1.), .50), .42, .5, .5)
    v = clock(1.70); q = v / 1.70; t.add(np.sin(TAU * np.cumsum(92 * 2 ** (2.2 * q ** 1.6)) / RATE) * q ** 2 * np.clip((1.70 - v) / .012, 0, 1), 1.0, .32, .9).add(hiss(len(v), 900, 7600, rng) * q ** 3 * np.clip((1.70 - v) / .012, 0, 1), 1.0, .28, 1.2)
    t.add(rumble(1.70, rng, 30, 110) * q * np.clip((1.70 - v) / .012, 0, 1), 1.0, .8, .5).add(gasp(glass((74, 81, 86, 90), 1.6, rng), 1.55), 1.14, .55, .9)
    return t, 2.78, .55


# How loud each is, and where it starts to give way. What breaks may be louder than a button.
LEVELS = {
    'focus': (.0076, .050), 'select': (.0116, .061), 'tick': (.0060, .040), 'lift': (.0085, .060), 'lock': (.0130, .080), 'bell': (.0130, .075),
    'open': (.0130, .080), 'close': (.0130, .080), 'photo': (.0140, .085), 'slip': (.0095, .062), 'crack': (.0190, .110), 'smash': (.0280, .155),
    'appear': (.0080, .050), 'break': (.0240, .135), 'mend': (.0255, .145), 'rewind': (.0130, .080), 'still': (.0060, .036), 'take': (.0230, .130),
    'put': (.0185, .110), 'swing': (.0090, .060), 'slash': (.0210, .120), 'rip': (.0150, .092), 'turn': (.0125, .075), 'snip': (.0190, .110),
    'tear': (.0175, .105), 'coil': (.0185, .110), 'arrive': (.0170, .105), 'click': (.0420, .205), 'message': (.0560, .225),
}
CUES = {'paradox': tuple(k for k in LEVELS if k not in ('click', 'message'))}
MANY = {'focus': 8, 'select': 8, 'slip': 4, 'crack': 3, 'slash': 3}


def ambience():
    """The same eight seconds for ever: a musical box somebody dropped. It sticks, it skips, one bar of it runs backwards."""
    rng = dice('login/paradox'); t = Take(LOOP, True); s = LOOP / 16
    for at, notes in ((0, (38, 45, 54, 57)), (2, (35, 47, 54, 62)), (4, (31, 43, 50, 59)), (6, (33, 45, 52, 61))): t.add(choir(notes, 2.7, OO, rng, 2) * swell(clock(2.7), .7, .9, 1.1), at - .3, .42, 1.6, .5).add(thud(float(hz(notes[0])), .30, rng, .1), at, .6, .6)
    tune = (74, 78, 81, None, 83, 81, 78, 74, 79, 83, 86, None, 85, 81, 76, 73)
    for i, n in enumerate(tune):
        if n is None: continue
        x = tine(n, 1.3, rng, .6, 14); x = x + .35 * fit(shard(n + 12, 1., rng, .5), len(x)); g = .42 if i % 4 else .55
        if i == 2: t.add(stutter(x, s / 4, 4), s * i, g, 1.4)                                                                    # stuck
        elif i in (5, 6): t.add(gasp(x, s * .96), s * i, g, .9)                                                                  # backwards
        elif i == 10: t.add(stutter(x, s / 3, 3, tight=.9), s * i, g, 1.4)
        else: t.add(x, s * i + rng.uniform(0, .010), g, 1.4)
    for k in range(16):
        if k in (3, 11): continue                                                                                                # a missing tick
        t.add(tick(rng, 1.3, .4), s * k, .26 if k % 4 else .4, .9)
    t.add(tick(rng, 1.1, .3), s * 3.25, .2, .7).add(tick(rng, 1.1, .3), s * 3.5, .24, .7).add(lake(rng, .5, 6400, 260, .030, 3), s * 3.5, .30, 1.6).add(lake(rng, .5, 5200, 200, .036, 3), s * 11.6, .24, 1.8).add(debris(.9, 26, rng, 2600, 8200, 0, 2., 1.), s * 11.65, .16, 1.6)
    for at, note in ((0, 50), (2, 47), (4, 43), (6, 45)): t.add(bowed((note, note), 2.3, rng, 2, .35) * swell(clock(2.3), .45, 1.2, .65), at, .26, 1.5)
    return t.add(gasp(glass((74, 81, 86), 1.9, rng) * swell(clock(1.9), .1, .5, 1.3), 1.9), 6.0, .30, 1.5)


def phrase(theme, key, step=0):
    """One cue, as it is stored."""
    take, length, wet = cue(key, step, dice(f'paradox/{key}/{step}'))
    x = placed(take, 'paradox', length, wet)
    if key == 'still':
        # The viewer starts the next one when this one is half way: together they are always equally loud.
        x = finished(x[:round(4.2 * RATE)], *LEVELS[key], .01).astype(float)
        return np.rint(x * np.sin(np.pi * np.arange(len(x)) / len(x)) ** 2).astype('<i2')
    if key == 'close': return finished(x[::-1].copy(), *LEVELS[key], .04)
    return finished(x, *LEVELS[key], min(.6, .42 * length), *((5200,) if key in ('click', 'message') else ()))


def login(theme):
    x = shaped(placed(ambience(), 'paradox', LOOP, 1.), lambda f: 1 / np.sqrt(1 + (32 / f) ** 6) / np.sqrt(1 + (f / 6500) ** 4), True)
    x *= .046 / np.sqrt(np.mean(x * x))
    return np.rint(.24 * np.tanh(x / .24) * 32767).astype('<i2')
