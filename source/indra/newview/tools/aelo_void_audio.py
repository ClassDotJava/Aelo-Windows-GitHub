"""The sounds of Void: a pane that breaks, heals and is knocked on, and something very large behind it.

Nothing is sampled. All recordings are CC0-1.0. Generator: SPDX-License-Identifier: LGPL-2.1-only.
"""
import numpy as np
import aelo_night_audio as night
from aelo_night_audio import (DEEP, LOOP, OO, RATE, TAU, Take, choir, clock, crack, dice, drone, even, finished, glass, gust, hiss, hz, placed,
                              rumble, shaped, struck, swell, thud, wander)
from aelo_troupe_audio import voiced

night.ROOMS['void'] = (2.7, 1700, (41, 73, 118, 176, 251), .46)     # no walls that anybody has found
SCALE = (0, 2, 3, 7, 8, 12, 14, 15)


def marble(note, length, rng, hard=.35, ring=1.):
    """Thick glass touched by something small and hard."""
    f = float(hz(note))
    return struck([(f * r, g, d * ring) for r, g, d in ((1, 1, .16), (1.012, .5, .13), (2.71, .5, .06), (5.15, .26, .026), (8.3, .12, .012), (.5, .28, .05))], length, hard, rng, .2)


def sink(length, top, low, rng, bend=2.2):
    """Gravity: many tones fall together and never quite arrive."""
    t = clock(length); u = t / length; out = np.zeros(len(t))
    for k in range(6):
        at = (k / 6 + (1 - (1 - u) ** bend) * .5) % 1
        f = top * (low / top) ** at
        out += np.sin(TAU * np.cumsum(f) / RATE + rng.uniform(0, TAU)) * np.sin(np.pi * at) ** 2
    return out * np.sin(np.pi * u ** .55) ** 1.2


def pull(length, rng, high=2600):
    """Air dragged towards one point, faster and faster, until it is cut off."""
    n = round(length * RATE); u = np.linspace(0, 1, n)
    x = sum(hiss(n, lo, hi, rng) * g for lo, hi, g in ((90, 420, 1.), (420, 1300, .6), (1300, high, .32)))
    t = np.arange(n) / RATE; f = 60 * 2 ** (3.2 * u ** 3)
    return (.8 * even(x) * (.7 + .3 * wander(n, 26, rng)) + .7 * np.sin(TAU * np.cumsum(f) / RATE)) * u ** 3.2 * np.clip((length - t) / .008, 0, 1)


def debris(length, count, rng, low=1700, high=7200, start=.0, fast=3.2, ring=1.):
    """A pane in many pieces: every piece rings once, most of them at the start."""
    n = round(length * RATE); out = np.zeros(n + RATE)
    for at, f, g in zip(start + (length - start - .05) * rng.beta(1, fast, count), low * (high / low) ** rng.uniform(0, 1, count), rng.uniform(.15, 1, count) ** 2):
        x = struck(((f, 1, .030 * ring), (f * 1.71, .55, .020 * ring), (f * 2.63, .30, .012 * ring), (f * .53, .25, .024 * ring)), .22 * ring + .05, .10 + .25 * rng.random(), rng, .5)
        i = round(at * RATE); out[i:i + len(x)] += g * x[:len(out) - i] / max(np.abs(x).max(), 1e-9)
    return out[:n]


def splinter(length, rng, dark=.0):
    """The moment itself: a dry hard crack through thick glass."""
    n = round(length * RATE); t = np.arange(n) / RATE
    x = hiss(n, 1500, 9500, rng, 1) * np.exp(-t / .016) + .8 * hiss(n, 400, 2600, rng) * np.exp(-t / .034)
    for at in (.0, .011, .019, .037, .052): i = round(at * RATE); x[i:] += .7 * rng.uniform(.4, 1) * hiss(n - i, 2200, 9000, rng, 1) * np.exp(-t[:n - i] / .005)
    return x * np.clip(t / .0006, 0, 1)


def rap(rng, f=1.):
    """A knuckle on the far side of a big pane."""
    return struck([(q * f, g, d) for q, g, d in ((92, 1., .075), (171, .8, .055), (263, .45, .04), (418, .30, .024), (790, .16, .012), (1530, .10, .007), (2900, .05, .004))], .5, 1.4, rng, .35)


def call(length, notes, rng, rough=.02):
    """Something the size of a town, a long way down."""
    return voiced(length, notes, tuple((f * .52, w, g) for f, w, g in OO), rng, rough, .10)


def cue(key, i, rng):
    n_ = SCALE[i]
    if key == 'focus':
        return Take(.55).add(glass((81 + n_,), .5, rng) * swell(clock(.5), .012, .03, .42), 0, .8, 1.2, .5).add(marble(81 + n_, .3, rng, .15, .6), 0, .5, 1.1, .7), .6, 1.
    if key == 'select':
        t = Take(1.5).add(marble(69 + n_, .9, rng, .25, 1.4), 0, 1., 1.1).add(marble(76 + n_, .6, rng, .2), .045, .35, 1.4).add(gust(.34, 200, 2600, rng, 1.6), .02, .45, .6)
        return t.add(sink(.45, 700, 90, rng), .04, .30, 1.), 1.5, 1.
    if key == 'shatter':
        t = Take(2.4).add(rap(rng, .7), 0, .9, .4).add(splinter(.25, rng), .085, 1.5, .5).add(thud(54, .10, rng, .6), .085, 1.1, .4).add(debris(1.35, 90, rng), .09, 1.25, .8)
        return t.add(debris(1.0, 14, rng, 900, 2600, ring=2.4), .10, .5, 1.2).add(gust(.8, 120, 1500, rng, 2.), .22, .55, .8).add(rumble(1.2, rng, 32, 95), .08, .45, .3), 2.6, 1.1
    if key == 'crack':
        return Take(1.3).add(splinter(.22, rng), 0, 1.3, .6).add(thud(62, .08, rng, .5), 0, .8, .4).add(debris(.8, 26, rng, 1800, 7000), .02, .8, .9).add(crack(22, .35, rng, 700, 4200), .02, .5, .6), 1.5, 1.1
    if key == 'mend':
        return Take(.9).add(debris(.42, 22, rng, 1600, 6500)[::-1], 0, .9, .8).add(splinter(.06, rng), .42, .4, .4).add(marble(79, .4, rng, .2), .43, .35, 1.2), 1., .9
    if key == 'swallow':                                                                                                         # 4.2 s until the last piece is gone
        t = Take(6.).add(rap(rng, .6), 0, 1.1, .6).add(call(3.4, (45, 41, 38, 33, 28), rng), .10, .75, 1.2).add(pull(4.0, rng, 3200), .12, 1.25, .6).add(sink(4.0, 900, 27, rng, 1.25), .1, 1.0, .9)
        for q in range(9): t.add(splinter(.2, rng), .55 + .37 * q + rng.uniform(-.05, .05), .55 + .05 * q, .8).add(debris(.9, 34, rng, 1300, 6800), .56 + .37 * q, .55 + .06 * q, .9)
        t.add(rumble(3.6, rng, 28, 90) * swell(clock(3.6), 1.8, 1.2, .3), .4, .9, .4).add(thud(27, .8, rng, .1), 4.12, 1.9, .9)
        return t.add(choir((33, 40, 45, 52), 2.6, OO, rng, 3) * swell(clock(2.6), .7, .4, 1.5), 4.25, .45, 1.9, .5), 7., 1.3
    if key == 'giveback':                                                                                                        # 3.3 s, everything lands at once
        t = Take(4.6).add(debris(2.9, 210, rng, 1200, 7000, fast=2.4)[::-1], .25, 1.5, .8).add(sink(2.9, 34, 700, rng, 1.6), .2, .8, 1.).add(pull(3.0, rng, 3400), .2, .9, .5)
        return t.add(splinter(.22, rng), 3.22, 1.2, .6).add(thud(52, .22, rng, .5), 3.22, 1.5, .5).add(marble(69, 1.2, rng, .25, 1.5), 3.24, .5, 1.5).add(marble(76, 1.2, rng, .2, 1.5), 3.30, .4, 1.6), 5.2, 1.15
    if key == 'sink':
        t = Take(2.2).add(debris(.45, 30, rng, 1500, 6000)[::-1], 0, .45, .6).add(sink(1.6, 640, 34, rng, 1.7), .05, 1., 1.).add(pull(.5, rng, 1800), 0, .5, .5)
        return t.add(thud(41, .20, rng, .1), .95, .7, .8).add(glass((69, 76), 1.1, rng) * swell(clock(1.1), .3, .1, .7), .7, .16, 1.6, .5), 2.4, 1.1
    if key == 'knock':
        return Take(1.).add(rap(rng), 0, 1.4, .9).add(thud(58, .06, rng, .3), 0, .8, .5).add(debris(.35, 9, rng, 2600, 7000), .015, .30, .9), 1.2, 1.2
    if key == 'look':
        t = Take(4.).add(call(2.7, (41, 47, 44, 39, 36), rng), .05, 1., 1.3).add(call(2.2, (82, 97, 90, 77), rng, .01), .35, .35, 1.6)
        return t.add(drone((22, 34, 41), 3.2, rng, 170) * swell(clock(3.2), .9, .5, 1.6), 0, .8, .8), 4.4, 1.3
    if key == 'deep':
        t = Take(5.).add(splinter(.3, rng), 0, 1.1, .8).add(thud(31, .55, rng, .15), 0, 1.6, .9).add(debris(1.8, 80, rng, 1200, 6500), .02, .8, 1.1).add(sink(2.4, 500, 26, rng, 1.4), 0, .8, 1.1)
        return t.add(choir((33, 40, 45, 48), 3.6, OO, rng, 3) * swell(clock(3.6), 1.1, .7, 1.7), .5, .55, 1.7, .4).add(call(2.8, (36, 43, 39, 33), rng), 1.3, .8, 1.5), 5.4, 1.3
    if key == 'lift':
        return Take(.6).add(debris(.3, 9, rng, 2200, 6500), 0, .7, .8).add(gust(.3, 300, 2200, rng), 0, .35, .5), .7, .8
    if key == 'click':                                                                                                           # a fingernail on the pane
        return Take(.2).add(marble(74, .16, rng, .12, .34), 0, 1., .4).add(thud(150, .014, rng, .8), 0, .9, .2), .20, .22
    if key == 'message':                                                                                                         # two knocks from outside, and the glass answers
        t = Take(1.).add(rap(rng, 1.15), 0, 1.2, .5).add(rap(rng, 1.3), .15, .9, .6)
        return t.add(marble(62, .8, rng, .12, 1.5), .15, .8, 1.1).add(marble(69, .7, rng, .12, 1.4), .30, .5, 1.3), 1.15, .8
    if key == 'tick':
        return Take(.16).add(struck(((2300, 1, .006), (5200, .4, .003), (1130, .4, .008)), .05, .22, rng), 0, 1., .6), .22, .7
    t = Take(6.)                                                                                                                     # arrive
    t.add(splinter(.35, rng), 0, 2., .7).add(thud(36, .42, rng, .3), 0, 1.7, .8).add(thud(68, .10, rng, .7), 0, 1.2, .5).add(debris(2.2, 170, rng, 1300, 7200, fast=3.8), .01, 1.5, .9)
    t.add(debris(1.8, 26, rng, 700, 2300, ring=2.8), .03, .6, 1.2).add(sink(2.6, 900, 30, rng, 1.6), .05, .8, 1.1).add(gust(1.6, 90, 1300, rng, 2.), .10, .7, .9)
    t.add(choir((33, 40, 45, 52), 3.8, OO, rng, 3) * swell(clock(3.8), .9, .8, 1.9), .7, .45, 1.7, .5).add(call(3., (34, 41, 44, 37, 32), rng), 2.2, .85, 1.5)
    for q in range(8): t.add(marble(69 + SCALE[q], 1., rng, .2, 1.4), 1.75 + .09 * q, .30, 1.6)
    return t, 6.4, 1.25


# How loud each is, and where it starts to give way. A pane that breaks may be louder than a button.
LEVELS = {
    'focus': (.0076, .050), 'select': (.0118, .062), 'shatter': (.0215, .099), 'crack': (.0180, .099), 'mend': (.0110, .070), 'sink': (.0180, .092),
    'knock': (.0230, .099), 'look': (.0180, .092), 'deep': (.0240, .125), 'swallow': (.0280, .155), 'giveback': (.0230, .135), 'lift': (.0085, .060),
    'tick': (.0060, .040), 'arrive': (.0270, .145), 'click': (.0420, .205), 'message': (.0560, .225),
}
CUES = {'void': tuple(k for k in LEVELS if k not in ('click', 'message'))}


def ambience():
    """Eight seconds that never end: a dark floor, single pieces of glass that turn in the light, and a far voice."""
    rng = dice('login/breach'); t = Take(LOOP, True)
    for at, notes in ((-.6, (24, 36, 43, 51)), (3.4, (20, 32, 39, 48))): t.add(drone(notes, 5.2, rng, 240) * swell(clock(5.2), 1.5, 1.9, 1.8), at, .9, .9)
    for at, notes in ((.2, (60, 67)), (4.2, (56, 63))): t.add(choir(notes, 4.4, OO, rng, 3) * swell(clock(4.4), 1.6, .8, 2.), at, .34, 1.8, .4)
    for i, (n, g) in enumerate(((84, 1.), (87, .5), (91, .7), (86, .4), (84, .8), (79, .6), (80, 1.), (84, .5), (87, .7), (91, .4), (86, .6), (79, .5))):
        t.add(marble(n, 1.6, rng, .18, 1.8), .12 + i * LOOP / 12 + rng.uniform(0, .03), .40 * g, 1.9)
    for at, notes in ((1.6, (43, 50, 48, 41)), (5.7, (39, 44, 43, 36))): t.add(call(2.1, notes, rng), at, .30, 1.9, .6)
    for k in range(4): t.add(thud(39, .16, rng, .1), .1 + 2 * k, .55 if k % 2 == 0 else .32, .7)
    return t


def phrase(theme, key, step=0):
    """One cue, as it is stored."""
    take, length, wet = cue(key, step, dice(f'breach/{key}/{step}'))
    return finished(placed(take, 'void', length, wet), *LEVELS[key], min(.6, .42 * length), 5200 if key in ('click', 'message') else 7000)


def login(theme):
    x = shaped(placed(ambience(), 'void', LOOP, 1.), lambda f: 1 / np.sqrt(1 + (32 / f) ** 6) / np.sqrt(1 + (f / 6500) ** 4), True)
    x *= .046 / np.sqrt(np.mean(x * x))
    return np.rint(.24 * np.tanh(x / .24) * 32767).astype('<i2')
