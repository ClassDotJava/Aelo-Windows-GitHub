"""Meridian and Papercraft: clockwork, gold, harp and long bells; and paper, koto, bamboo and a fox.

Nothing is sampled. Every recording is worked out here from what makes it, and is CC0-1.0.
Generator: SPDX-License-Identifier: LGPL-2.1-only. Imported by generate_aelo_theme_audio.py.
"""
import numpy as np
import aelo_trio_audio as trio
from aelo_trio_audio import R, RATE, TAU, add, band, hz, loop, puff, saw, slowly, spring, ting, tt, wet

rng = lambda n: np.random.default_rng(sum(map(ord, n)) + 7)
Z = lambda L: np.zeros(round(L * R))


def string(m, L=2.2, soft=.5, bend=0., pos=.18):       # a plucked string: every overtone dies at its own speed
    t = tt(L); f = hz(m) * (1 + bend * np.exp(-t / .05)); p = TAU * np.cumsum(f) / R; x = np.zeros(len(t))
    for k in range(1, 15):
        if hz(m) * k < 15000: x += np.sin(k * p + k * .3) * np.sin(np.pi * k * pos) / k ** (1 + soft) * np.exp(-t * (.9 + .55 * k) * (hz(m) / 330) ** .35)
    return x * np.clip(t / .0015, 0, 1)
def tubular(m, L=4.5):                                 # a long bell
    t = tt(L); f = hz(m); return sum(a * np.sin(TAU * f * q * t + q) * np.exp(-t / d) for q, a, d in ((.5, .35, 2.6), (1, .8, 2.2), (1.19, .35, 1.3), (1.5, .3, 1.1), (2., .55, 1.2), (2.74, .3, .7), (3.76, .2, .4), (5.4, .12, .2))) * np.clip(t / .002, 0, 1)
def click(r, f=2600, d=.004, body=420): t = tt(.09); return band(r.normal(size=len(t)), f * .6, min(f * 2.4, 15000)) * np.exp(-t / d) + .5 * np.sin(TAU * body * t) * np.exp(-t / .012) + .35 * np.sin(TAU * f * 1.31 * t) * np.exp(-t / .02)
def gears(L, a, b, r, g=.5):                           # teeth going by, from a to b in a second
    x = Z(L + .1); at = 0.
    while at < L - .1: v = a * (b / a) ** (at / L); add(x, click(r, r.uniform(1900, 3300), .003, r.uniform(300, 520)), at, g * r.uniform(.5, 1)); at += 1 / v
    return x


def meridian(n):
    r = rng(n)
    if n == 'touch': return ting(88, .5) * .6 + np.pad(click(r, 3800, .002, 700), (0, 99999))[:len(ting(88, .5))] * .3
    if n == 'pluck_': return spring(string(72, 1.6, .55) + .22 * ting(84, 1.6)[:round(1.6 * R)], .16, 1.1)
    if n == 'harp': x = Z(2.4); [add(x, string(m, 1.7, .5), .045 * k, .5 + .03 * k) for k, m in enumerate((62, 66, 69, 73, 74, 78, 81, 85, 86, 90))]; return spring(x, .3, 1.8)
    if n == 'open':
        x = Z(1.6); add(x, click(r, 2300, .005, 330), 0, .9); add(x, puff(.5, 900, 6000, r, .5), .02, .22); [add(x, ting(m, 1.2), .06 + .05 * k, .35) for k, m in enumerate((74, 78, 81, 86))]; add(x, string(50, 1.4, .8), .05, .6); return spring(x, .22, 1.4)
    if n == 'shut': x = Z(1.1); add(x, puff(.3, 700, 4200, r, 1.4), 0, .25); [add(x, ting(m, .7), .03 * k, .25) for k, m in enumerate((86, 81, 74))]; add(x, click(r, 1700, .006, 240), .24, 1.); add(x, string(45, .8, .9), .24, .6); return spring(x, .18, 1.1)
    if n == 'grab': x = Z(.4); [add(x, click(r, f, .004, 380), a, g) for f, a, g in ((2100, 0, .7), (2900, .05, 1.), (2300, .085, .5))]; return x
    if n == 'letgo': x = Z(1.4); add(x, click(r, 1500, .007, 190), 0, 1.); [add(x, click(r, 2600, .003, 420), .06 + .05 * k, .5 / (k + 1)) for k in range(4)]; add(x, tubular(74, 1.3), .01, .16); return spring(x, .2, 1.2)
    if n == 'tick': return click(r, 3100, .0028, 520)
    if n == 'lift':                                    # the great wheel wakes behind the mountains
        L = 2.6; t = tt(L); u = t / L; x = Z(3.2); add(x, band(r.normal(size=len(t)), 40, 170) * np.sin(np.pi * np.clip(u * 1.3, 0, 1)) ** 1.2, 0, 1.4); add(x, gears(1.5, 9, 26, r, .28), .05)
        for k, m in enumerate((38, 45, 50, 57, 62, 66, 69)): q = tt(2.3); add(x, saw(hz(m), q, 7) * np.sin(np.pi * q / 2.3) ** 1.3, .1 + .07 * k, .13)
        [add(x, ting(m, 1.4), .5 + .11 * k, .15) for k, m in enumerate((78, 81, 85, 86, 90, 93))]; return spring(x, .4, 2.4)
    if n == 'chime': x = Z(5.5); add(x, tubular(62, 5), 0, .9); add(x, tubular(69, 4.5), .02, .35); add(x, tubular(74, 4), .42, .55); [add(x, ting(m, 1.8), .5 + .07 * k, .14) for k, m in enumerate((86, 90, 93, 98))]; return spring(x, .35, 2.6)
    if n == 'moonrise': x = Z(4.2); [add(x, wet(hz(m), 3.2, r) * np.sin(np.pi * tt(3.2) / 3.2) ** .9, .16 * k, .32) for k, m in enumerate((57, 64, 69, 73, 76, 80))]; [add(x, ting(m, 1.6), .4 + .17 * k, .22) for k, m in enumerate((88, 85, 92, 80, 97))]; add(x, tubular(57, 3.6), 0, .3); return spring(x, .45, 2.6)
    if n == 'sunrise':
        x = Z(4.2)
        for k, m in enumerate((50, 57, 62, 66, 69, 74)): q = tt(3.4); add(x, saw(hz(m), q, 10, 1 + .004 * np.sin(TAU * 5.1 * q)) * np.sin(np.pi * (q / 3.4) ** .7), .1 * k, .22)
        [add(x, string(m, 1.5), 1.0 + .07 * k, .35) for k, m in enumerate((74, 78, 81, 86, 90))]
        for k in range(5): q = tt(.13); add(x, np.sin(TAU * np.cumsum(3100 + 900 * np.sin(TAU * (9 + k) * q) + k * 160) / R) * np.sin(np.pi * q / .13), 1.5 + .19 * k + .05 * (k % 2), .09)
        return spring(x, .35, 2.2)
    if n == 'bell': return spring(tubular(81, 2.2), .25, 1.6)
    if n == 'ring': x = Z(2.2); [add(x, ting(m, 1.7), a, .4) for m, a in ((86, 0), (93, .05), (98, .11))]; return spring(x, .35, 1.8)
    if n == 'coin': x = Z(1.4); [add(x, ting(m, 1.), a, g) for m, a, g in ((88, 0, 1), (93, .09, 1), (95, .3, .3), (93, .38, .2))]; [add(x, click(r, 4200, .002, 900), a, .3) for a in (0, .09, .3)]; return spring(x, .15, 1.)
    if n == 'shoot': L = 1.4; t = tt(L); u = t / L; x = Z(2.2); add(x, np.sin(TAU * np.cumsum(2300 * 2 ** (-1.7 * u)) / R) * np.sin(np.pi * u) ** 1.2, 0, .16); add(x, band(r.normal(size=len(t)), 1800, 9000) * np.sin(np.pi * u ** .8) ** 2, 0, .4); [add(x, ting(int(r.integers(84, 100)), .6), r.uniform(.1, 1.2), .14) for _ in range(16)]; return spring(x, .35, 1.7)
    if n == 'shutter': x = Z(.6); add(x, click(r, 2400, .006, 260), 0, 1); add(x, puff(.09, 1500, 8000, r), .02, .35); add(x, click(r, 1800, .007, 210), .12, .85); [add(x, click(r, 3300, .002, 700), .2 + .03 * k, .22) for k in range(6)]; return x
    if n == 'warp':                                    # two days in a breath: the clockwork runs away, and the sky opens
        x = Z(4.6); t = tt(3.2); u = t / 3.2; add(x, gears(1.9, 8, 85, r, .4), 0); add(x, band(r.normal(size=len(t)), 60, 420) * u ** 1.6 * np.clip((3.2 - t) / .15, 0, 1), 0, 1.5); add(x, band(r.normal(size=len(t)), 700, 7000) * np.exp(-((t - 2.35) / .55) ** 2) * (.7 + .3 * np.sin(TAU * np.cumsum(4 + 14 * u) / R)), 0, .6)
        for k, m in enumerate((38, 45, 50, 57, 62, 69)): add(x, sum(np.sin(h * TAU * np.cumsum(hz(m) * 2 ** (np.clip(u - .3, 0, 1) * 10 / 12)) / R + h) / h for h in range(1, 9)) * np.sin(np.pi * u ** 1.5) ** 1.2, 0, .16)
        [add(x, tubular(m, 2.), a, .22) for m, a in ((86, .15), (81, .55), (86, .88), (81, 1.14), (86, 1.35), (81, 1.5))]; add(x, tubular(50, 2.2), 1.55, .8); [add(x, string(m, 1.4), 1.6 + .055 * k, .3) for k, m in enumerate((62, 66, 69, 74, 78, 81, 86, 90, 93, 98))]; return spring(x, .35, 2.2)
    if n == 'arrive':
        x = Z(5.6); add(x, tubular(50, 5), 0, .75); add(x, tubular(62, 4), .02, .4); add(x, puff(1.8, 300, 5000, r, .4), 0, .3)
        for k, m in enumerate((38, 50, 57, 62, 66, 69, 74)): q = tt(4.4); add(x, saw(hz(m), q, 9, 1 + .004 * np.sin(TAU * 4.9 * q)) * np.clip(q / .5, 0, 1) * np.exp(-q / 1.7), .05 * k, .17)
        [add(x, string(m, 1.8), .25 + .08 * k, .4) for k, m in enumerate((62, 69, 74, 78, 81, 86, 90))]; return spring(x, .4, 2.6)
    if n == 'day':                                     # a lake in the afternoon: water on stone, birds, and a slow harp
        L = 24.; m = round((L + 1) * R); x = band(r.normal(size=m), 90, 700) * slowly(m, .5, r) * .30 + band(r.normal(size=m), 400, 2400) * slowly(m, 1.3, r) ** 2.4 * .28
        for _ in range(17):
            a = r.uniform(.3, L - 1.5); f = r.uniform(2500, 4200); g = r.uniform(.02, .07)
            for k in range(int(r.integers(2, 6))): q = tt(.10); add(x, np.sin(TAU * np.cumsum(f * (1 + .16 * np.sin(np.pi * q / .10 * r.uniform(.6, 1.7)))) / R) * np.sin(np.pi * q / .10) ** 1.5, a + k * r.uniform(.11, .17), g)
        for at, ms in ((0, (50, 57, 62, 66)), (6, (47, 54, 62, 66)), (12, (43, 55, 59, 66)), (18, (45, 57, 61, 64))):
            for k, z in enumerate(ms): q = tt(6.8); add(x, saw(hz(z), q, 6) * np.sin(np.pi * q / 6.8) ** 1.1, at, .10)
            [add(x, string(z + 12, 2.4), at + .5 + .75 * k, .26) for k, z in enumerate((ms[0], ms[2], ms[3], ms[1] + 12, ms[3], ms[2] + 12))]
        return loop(spring(x, .35, 2.2)[:m], 1.)
    if n == 'night':                                   # crickets a long way off, glass, and one bell that never quite ends
        L = 24.; m = round((L + 1) * R); x = band(r.normal(size=m), 70, 480) * slowly(m, .4, r) * .28; t = np.arange(m) / R
        for f, rt, g in ((4300, 2.1, .018), (4720, 1.7, .012), (3900, 2.6, .010)): x += np.sin(TAU * f * t) * (np.sin(TAU * 34 * t) > 0) * np.clip(np.sin(TAU * rt * t) * 3 - 1.2, 0, 1) * g
        for at, ms in ((0, (45, 57, 64, 69, 73)), (6, (42, 54, 61, 69, 73)), (12, (38, 57, 62, 66, 73)), (18, (40, 56, 62, 66, 71))):
            for k, z in enumerate(ms): q = tt(7.); add(x, wet(hz(z), 7., r) * np.sin(np.pi * q / 7.) ** 1.1, at, .17 / (1 + .1 * k))
        for at, z in ((1.2, 85), (3.1, 81), (4.4, 88), (7.6, 85), (9.8, 78), (13.2, 90), (15.1, 85), (16.3, 81), (19.4, 83), (21.6, 80)): add(x, ting(z, 1.9), at, .15); add(x, string(z - 12, 2.), at + .02, .12)
        return loop(spring(x, .5, 2.8)[:m], 1.)
    if n == 'space':                                   # the wheel itself, turning
        L = 9.; m = round((L + 1) * R); t = np.arange(m) / R; x = band(r.normal(size=m), 45, 160) * .55 * (.7 + .3 * np.sin(TAU * .75 * t))
        for z, g in ((38, .22), (45, .18), (50, .14), (57, .09), (62, .06)): x += saw(hz(z), t, 6) * g * (.75 + .25 * np.sin(TAU * t / 3 + z))
        for k in range(20): add(x, click(r, 2300 if k % 2 else 1900, .004, 330), k * .5, .16)
        for k in range(14): add(x, ting(int(r.choice([86, 90, 93, 98, 102])), 1.2), r.uniform(0, L - .5), .05)
        return loop(x, 1.)


def crackle(L, dens, r, lo=1400, hi=9500, shape=None):  # a sheet of paper: hundreds of tiny breaks
    m = round(L * R); x = np.zeros(m); u = np.linspace(0, 1, m); e = np.sin(np.pi * u) ** .8 if shape is None else shape(u)
    for _ in range(int(dens * L)): i = int(r.integers(0, max(1, m - 400))); d = int(r.integers(30, 300)); x[i:i + d] += r.normal(size=d) * np.exp(-np.arange(d) / (d * .28)) * r.uniform(.1, 1) ** 2.2 * e[i]
    return band(x, lo, hi) + band(r.normal(size=m), lo, hi * .7) * e ** 1.6 * .10
def flap(r, d=.07, lo=300, hi=4200): t = tt(d * 2.2); return band(r.normal(size=len(t)), lo, hi) * np.exp(-((t - d * .5) / (d * .32)) ** 2)
def koto(m, L=2., b=.012): return string(m, L, .22, b, .10) + .25 * np.pad(crackle(.02, 900, np.random.default_rng(m)), (0, 9999999))[:round(L * R)][:len(tt(L))]
def wood(f=780, L=.22): t = tt(L); return (np.sin(TAU * f * t) * np.exp(-t / .035) + .5 * np.sin(TAU * f * 2.42 * t) * np.exp(-t / .014) + .25 * np.sin(TAU * f * 4.1 * t) * np.exp(-t / .006)) * np.clip(t / .0008, 0, 1)
def fur(m, L=2.4): t = tt(L); f = hz(m); return (np.sin(TAU * f * t) * np.exp(-t / .8) + .5 * np.sin(TAU * f * 2.71 * t) * np.exp(-t / .35) + .25 * np.sin(TAU * f * 5.2 * t) * np.exp(-t / .12)) * np.clip(t / .001, 0, 1)   # the little glass bell in the window
def yelp(seq, L, r, air=.12):                          # a fox made of paper still sounds like a fox
    t = tt(L); f = np.interp(t, [a for a, _ in seq], [b for _, b in seq]); p = TAU * np.cumsum(f * (1 + .012 * np.sin(TAU * 21 * t))) / R; src = sum(np.sin(k * p) / k ** .9 for k in range(1, 12)); x = 1.1 * band(src, 700, 1700) + .8 * band(src, 2100, 3600) + .25 * src; return (x + air * band(r.normal(size=len(t)), 1200, 6000)) * np.sin(np.pi * np.clip(t / L, 0, 1) ** .6) ** 1.2
SAKURA = (69, 71, 72, 76, 77, 81, 83, 84)


def papercraft(n):
    r = rng(n)
    if n == 'touch': return crackle(.09, 900, r, 2200, 9500) + .25 * np.pad(wood(1500, .06), (0, 99999))[:round(.09 * R)]
    if n == 'tick': return wood(1350, .10)
    if n == 'pluck': return spring(koto(69, 1.7), .18, 1.2)
    if n == 'fold': x = Z(.7); add(x, crackle(.30, 1100, r), 0, 1.); t = tt(.10); add(x, band(r.normal(size=len(t)), 900, 7000) * np.exp(-t / .016), .27, .9); add(x, wood(420, .12), .28, .35); return x
    if n == 'unfold': x = Z(1.3); [add(x, flap(r, .05, 500, 6000), .06 * k, .5 + .1 * k) for k in range(5)]; add(x, crackle(.55, 1300, r), .02, .9); [add(x, koto(m, 1.), .10 + .06 * k, .34) for k, m in enumerate((69, 76, 81))]; return spring(x, .14, 1.)
    if n == 'fan':                                     # ribs opening one after the other
        x = Z(1.3); [add(x, wood(620 + 45 * k, .08), .035 * k, .5) for k in range(9)]; [add(x, flap(r, .035, 700, 7000), .035 * k, .6) for k in range(9)]; add(x, puff(.4, 250, 2400, r, .7), .16, .5); add(x, koto(76, .9), .33, .4); return spring(x, .12, .9)
    if n == 'flip': x = Z(.9); add(x, puff(.35, 300, 3600, r, .8), 0, .6); add(x, crackle(.35, 1000, r), .05, .9); add(x, flap(r, .06), .33, .9); add(x, wood(560, .1), .36, .4); return x
    if n == 'book': x = Z(1.2); add(x, crackle(.5, 1500, r), 0, 1.); add(x, puff(.5, 200, 2500, r, .8), .05, .5); add(x, flap(r, .10, 80, 1600), .52, 1.); add(x, wood(190, .2), .55, .8); return x
    if n == 'pop': x = Z(.7); add(x, flap(r, .05, 200, 3500), 0, .9); add(x, crackle(.16, 1500, r), .01, .7); add(x, wood(700, .15), .03, .5); add(x, koto(81, .6), .04, .35); return x
    if n == 'peel': L = .9; return crackle(L, 1900, r, 1200, 9000, lambda u: np.clip(u * 6, 0, 1) * (1 - u) ** .5 * (.55 + .45 * np.sin(u * 40) ** 2)) + .35 * np.pad(puff(.7, 180, 1500, r, .8), (0, 99999))[:round(L * R)]
    if n == 'rub': t = tt(.5); return band(r.normal(size=len(t)), 900, 5200) * (.35 + .65 * np.abs(np.sin(TAU * 6 * t))) * np.sin(np.pi * t / .5)
    if n == 'stamp': x = Z(1.1); t = tt(.3); add(x, np.sin(TAU * np.cumsum(150 * np.exp(-t / .05) + 62) / R) * np.exp(-t / .07), 0, 1.); add(x, wood(310, .2), 0, .8); add(x, crackle(.08, 1400, r), .01, .5); add(x, koto(57, .9), .02, .3); return spring(x, .12, .9)
    if n == 'puff': return puff(.55, 250, 4200, r, .5) + .3 * crackle(.55, 500, r)[:len(tt(.55))]
    if n == 'coin': x = Z(1.4); [add(x, fur(m, 1.2), a, g) for m, a, g in ((93, 0, .8), (98, .1, .8), (100, .34, .25))]; add(x, wood(1100, .08), 0, .3); return spring(x, .15, 1.)
    if n == 'bell': return spring(fur(88, 2.6) + .4 * fur(95, 2.6), .3, 1.7)
    if n == 'lantern': x = Z(1.5); add(x, puff(.35, 120, 1500, r, .5), 0, .6); t = tt(.9); add(x, np.sin(TAU * np.cumsum(220 + 90 * np.clip(t / .3, 0, 1)) / R) * np.sin(np.pi * t / .9) ** 1.4, .04, .22); add(x, koto(64, 1.2), .08, .5); add(x, fur(88, 1.2), .16, .16); return spring(x, .25, 1.4)
    if n == 'shutter': x = Z(.6); add(x, wood(900, .1), 0, .9); add(x, crackle(.12, 2200, r), .02, .6); add(x, wood(660, .12), .13, .8); add(x, flap(r, .05), .15, .5); return x
    if n == 'yip': x = Z(.75); add(x, yelp(((0, 620), (.05, 1150), (.13, 720)), .15, r), 0, 1.); add(x, yelp(((0, 700), (.05, 1320), (.14, 760)), .16, r), .21, .8); return spring(x, .14, .9)
    if n == 'howl': return spring(yelp(((0, 420), (.35, 820), (.95, 860), (1.35, 640), (1.7, 440)), 1.7, r, .08), .4, 2.)
    if n == 'paw': x = Z(.3); add(x, flap(r, .04, 120, 1500), 0, .9); add(x, crackle(.05, 1500, r), 0, .5); return x
    if n == 'fly': x = Z(1.3); [add(x, flap(r, .05 + .008 * k, 250, 3600), .115 * k, .9 - .1 * k) for k in range(8)]; add(x, puff(1., 400, 3000, r, .6), .1, .28); return x
    if n == 'flight':                                  # the whole screen is folded, thrown, and lands somewhere else
        x = Z(5.2)
        for k, a in enumerate((0, .42, .80, 1.12)): add(x, crackle(.34, 1700, r), a, 1.); t = tt(.12); add(x, band(r.normal(size=len(t)), 700, 6500) * np.exp(-t / .02), a + .30, 1.); add(x, wood(330 + 60 * k, .14), a + .31, .5); add(x, koto((57, 64, 69, 76)[k], 1.4), a + .31, .55)
        t = tt(2.6); u = t / 2.6; add(x, band(r.normal(size=len(t)), 180, 1500) * np.sin(np.pi * u ** .6) ** 1.5 * (.8 + .2 * np.sin(TAU * 3 * t)), 1.5, 1.1); add(x, band(r.normal(size=len(t)), 1500, 7000) * np.sin(np.pi * u ** .5) ** 3, 1.5, .3)
        [add(x, koto(m, 1.6), 1.62 + .10 * k, .42) for k, m in enumerate((69, 71, 72, 76, 77, 81, 83, 84, 88, 89, 93))]; add(x, crackle(.8, 1500, r), 3.9, .8); add(x, fur(93, 1.2), 4.1, .2); return spring(x, .25, 1.6)
    if n == 'arrive': x = Z(4.2); add(x, crackle(.8, 1300, r), 0, .7); [add(x, flap(r, .05), .08 * k, .5) for k in range(6)]; [add(x, koto(m, 2.4), .35 + .13 * k, .6) for k, m in enumerate((57, 64, 69, 71, 72, 76, 81, 84))]; add(x, fur(93, 2.2), 1.45, .3); add(x, wood(420, .2), .3, .5); return spring(x, .32, 2.)
    if n == 'day':                                     # wind in paper leaves, a bamboo spout, and a koto that takes its time
        L = 26.; m = round((L + 1) * R); x = band(r.normal(size=m), 120, 900) * slowly(m, .45, r) ** 1.3 * .32; add(x, crackle(L, 26, r, 2500, 9000, lambda u: np.ones_like(u)), 0, .16)
        for at in (4.2, 17.6): add(x, wood(330, .3), at, .55); add(x, wood(520, .2), at + .12, .18)
        for at, z, g in ((.4, 57, .5), (.9, 69, .5), (1.6, 71, .45), (2.3, 72, .5), (3.6, 76, .5), (6.2, 77, .5), (6.6, 76, .4), (7.4, 72, .45), (8.3, 71, .5), (10.0, 64, .5), (10.6, 69, .4), (13.0, 53, .5), (13.4, 72, .45), (14.0, 76, .45), (14.7, 77, .5), (16.0, 81, .5), (18.8, 76, .45), (19.3, 77, .4), (19.8, 76, .4), (20.6, 72, .45), (21.6, 71, .5), (23.0, 69, .5), (23.05, 57, .4)): add(x, koto(z, 2.8, .008), at, g * .62)
        for at in (5.3, 11.8, 15.4, 22.2): add(x, fur(int(r.choice([93, 96, 100])), 2.), at, .07)
        for at, z in ((2, 81), (9, 76), (16.8, 77), (21.8, 76)): q = tt(3.2); fr = hz(z) * (1 + .010 * np.sin(TAU * 5.2 * q) * np.clip(q - .8, 0, 1)) * (1 - .03 * np.exp(-q / .08)); add(x, (np.sin(TAU * np.cumsum(fr) / R) + .15 * band(r.normal(size=len(q)), 1200, 4200)) * np.sin(np.pi * (q / 3.2) ** .6) ** 1.4, at, .10)
        return loop(spring(x, .35, 2.2)[:m], 1.)
    if n == 'night':
        L = 26.; m = round((L + 1) * R); t = np.arange(m) / R; x = band(r.normal(size=m), 80, 520) * slowly(m, .4, r) * .30
        for f, rt, g in ((3500, 1.4, .020), (4150, 2.2, .012)): x += np.sin(TAU * f * t) * (.5 + .5 * np.sin(TAU * 27 * t)) * np.clip(np.sin(TAU * rt * t) * 3 - 1.4, 0, 1) * g
        for at, z in ((.6, 57), (1.3, 64), (2.2, 69), (4.8, 72), (5.6, 71), (8.2, 64), (9.4, 65), (10.2, 64), (13.2, 53), (14.0, 60), (15.0, 69), (17.4, 71), (18.6, 72), (19.6, 71), (22.2, 64), (23.4, 57)): add(x, koto(z, 3.2, .008), at, .34)
        for at, z in ((3.2, 76), (11.4, 72), (16.2, 77), (20.8, 76)): q = tt(3.8); fr = hz(z) * (1 + .011 * np.sin(TAU * 4.8 * q) * np.clip(q - .9, 0, 1)); add(x, (np.sin(TAU * np.cumsum(fr) / R) + .16 * band(r.normal(size=len(q)), 900, 3600)) * np.sin(np.pi * (q / 3.8) ** .6) ** 1.4, at, .13)
        for at in (4.0, 12.4, 18.0, 24.0): add(x, fur(93, 2.2), at, .07)
        return loop(spring(x, .42, 2.6)[:m], 1.)


PEAKS = {
    'meridian': dict(touch=.26, pluck_=.42, harp=.42, open=.46, shut=.42, grab=.42, letgo=.5, tick=.20, lift=.52, chime=.6, moonrise=.42, sunrise=.46, bell=.36, ring=.34, coin=.42, shoot=.42, shutter=.6, warp=.72, arrive=.62, day=.42, night=.40, space=.42),
    'papercraft': dict(touch=.26, tick=.24, pluck=.44, fold=.5, unfold=.5, fan=.52, flip=.5, book=.55, pop=.48, peel=.42, rub=.30, stamp=.66, puff=.36, coin=.40, bell=.34, lantern=.44, shutter=.55, yip=.42, howl=.38, paw=.36, fly=.42, flight=.72, arrive=.60, day=.42, night=.40),
}
STEPS = [2 ** (n / 12) for n in (0, 2, 4, 7, 9, 12, 14, 16, 19, 21)]
ROW = [2 ** (n / 12) for n in (0, 2, 4, 7, 9)]
# Papercraft counts in the scale its koto is tuned to.
LEAVES = [2 ** (n / 12) for n in (12, 9, 7, 2, 0)]
PLAY = {
    # A medallion is a harp string. The watch is brass, and the wheel in the sky is very large.
    'meridian': {
        'focus': [[('pluck_', q, .60)] for q in STEPS],
        'graze': [[('pluck_', q * 1.5, .40)] for q in STEPS[:7]],
        'touch': [[('touch', .7, .8)]],
        'press': [[('touch', .8, .9), ('grab', 1.2, .25)]],
        'select': [[('open', 1, .75), ('harp', 1, .55)]],
        'grab': [[('grab', 1, .7)]],
        'lift': [[('lift', 1, .8)]],
        'turn': [[('tick', 1, .9)], [('tick', 1.35, 1)]],
        'tick': [[('tick', .8 + .15 * i, .6)] for i in range(5)],
        'letgo': [[('letgo', 1, .8), ('harp', 1, .6)]],
        'home': [[('letgo', 1, .8), ('chime', 1, .6)]],
        'noon': [[('chime', 1, 1)]], 'midnight': [[('moonrise', 1, 1)]],
        'sunrise': [[('sunrise', 1, .7)]], 'moonrise': [[('moonrise', 1, .45)]],
        'open': [[('open', 1, .9), ('ring', 1, .4)]], 'close': [[('shut', 1, .8)]],
        'wake': [[('open', 1, .8), ('ring', 1, .5)]], 'sleep': [[('shut', 1, .8), ('ring', .84, .4)]],
        'row': [[('pluck_', q, .55)] for q in ROW],
        'star': [[('pluck_', 1 + .09 * i, .8)] for i in range(7)],
        'chart': [[('bell', 1.4, .5)]], 'bell': [[('bell', 1, .7)]],
        'mail': [[('shoot', 1, .8)]], 'land': [[('harp', 1, .5), ('bell', 1, .5)]],
        'fall': [[('shoot', 1.2, .7)]], 'pay': [[('coin', 1, .9)]], 'send': [[('coin', .84, .7)]],
        'shutter': [[('shutter', 1, .9)]],
        'on': [[('ring', 1, .5)]], 'off': [[('ring', .75, .5)]], 'none': [[('touch', .6, .8)]],
        'travel': [[('warp', 1, 1)]], 'arrive': [[('arrive', 1, 1)]], 'sign': [[('harp', 1, .8)]], 'chime': [[('chime', 1, .8)]],
    },
    # Paper folds, wood answers, silk strings sing, and a fox has opinions.
    'papercraft': {
        'focus': [[('pluck', q * k, .55)] for k in (1, 1.335) for q in LEAVES],
        'graze': [[('touch', .85 + .07 * i, .8)] for i in range(8)],
        'row': [[('pluck', 2 ** (n / 12), .6)] for n in (0, 2, 5, 7, 9)],
        'select': [[('fold', 1.1, .6), ('pluck', q * .5, .5)] for q in LEAVES],
        'press': [[('touch', 1.1, .8), ('tick', .9, .4)]],
        'tick': [[('tick', .8 + .15 * i, .6)] for i in range(5)],
        'fan': [[('fan', 1, .9)], [('fan', .86, .9)]],
        'fold': [[('fold', 1, .8)]], 'unfold': [[('unfold', 1, .8)]],
        'open': [[('unfold', 1, .9)]], 'close': [[('fold', .94, .75)]],
        'flip': [[('flip', 1, .9)]], 'book': [[('book', 1, 1)]],
        'pop': [[('pop', .9 + .07 * i, .7)] for i in range(6)],
        'peel': [[('peel', .9, 1)]], 'curl': [[('peel', 1.25, .7)]], 'rub': [[('rub', 1, .35)], [('rub', 1.12, .35)]],
        'stamp': [[('stamp', 1, 1)]], 'puff': [[('puff', 1, .5)]],
        'pay': [[('coin', 1, .9)]], 'send': [[('coin', .84, .7)]],
        'bell': [[('bell', 1, .7)]], 'lantern': [[('lantern', 1, .8)]], 'shutter': [[('shutter', 1, .9)]],
        'yip': [[('yip', 1 + .08 * i, .7)] for i in range(4)], 'howl': [[('howl', 1, .5)]], 'paw': [[('paw', q, .4)] for q in (.9, 1, 1.1)],
        'fly': [[('fly', 1, .7)], [('fly', 1.4, .5)]],
        'wake': [[('fan', 1, .8), ('yip', 1.2, .3)]], 'sleep': [[('fold', .9, .8)]],
        'on': [[('pluck', 1.5, .7)]], 'off': [[('pluck', .89, .7)]], 'none': [[('touch', .7, .8)]],
        'travel': [[('fly', 1, .6), ('pluck', 1, .5)]], 'flight': [[('flight', 1, 1)]], 'arrive': [[('arrive', 1, .9)]],
    },
}
LOOPS = {'meridian': ('day', 'night', 'space'), 'papercraft': ('day', 'night')}
for theme, make in (('meridian', meridian), ('papercraft', papercraft)):
    trio.PLAY[theme] = PLAY[theme]; trio.SOURCE[theme] = (make, PEAKS[theme]); trio.CUES[theme] = tuple(PLAY[theme])
    trio.MANY.update({(theme, key): len(takes) for key, takes in PLAY[theme].items()})
phrase = trio.phrase


def loops(theme):
    """What goes on behind a theme: parts of one length, one after the other, at half the usual rate."""
    make, peaks = trio.SOURCE[theme]; made = [np.asarray(make(name), float) for name in LOOPS[theme]]; long = max(map(len, made)); n = round(long * RATE / 2 / R); out = []
    for name, x in zip(LOOPS[theme], made):
        if len(x) != long: x = np.tile(x, max(1, round(long / len(x))))      # a shorter part goes round a whole number of times
        f = np.fft.rfft(x); g = np.zeros(n // 2 + 1, complex); k = min(len(f), len(g)); g[:k] = f[:k] * (n / len(x)); x = np.fft.irfft(g, n); out.append(x / np.abs(x).max() * peaks[name])
    return np.rint(np.concatenate(out) * 32767).astype('<i2')
