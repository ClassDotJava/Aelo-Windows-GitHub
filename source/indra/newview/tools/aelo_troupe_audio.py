"""The sounds of Wildcard, Graffiti and Switchboard: three casts who play them.

Wildcard is card stock, coins and a small court band by candle light. Graffiti
is a spray can, a marker and a crew that is also a drum machine. Switchboard is
an operator's desk: cords, brass, bakelite and relays in a quiet panelled office,
with a small hotel trio on hold. Nothing is sampled. All recordings are CC0-1.0. Generator:
SPDX-License-Identifier: LGPL-2.1-only. NumPy is an authoring dependency only.
"""
import numpy as np

import aelo_night_audio as night
from aelo_night_audio import (
    AH, LOOP, OO, RATE, TAU, Take, band, bell, bowed, breath, clock, cloth, creak, dice, drip, even, finished, flutter,
    glass, growl, gust, hiss, hz, ignite, iron, modes, pads, paper, placed, pulses, reeds, rumble, shaped, snuff,
    string, struck, swell, tap, thud, throat, through, tine, wander,
)

night.ROOMS.update({
    "wildcard": (.95, 2900, (8, 15, 23, 34, 46), .30),      # a panelled card room
    "graffiti": (.50, 3300, (21, 43, 67, 92), .24),         # an alley, one wall answers
    "switchboard": (.55, 3000, (7, 13, 22, 35, 51), .20),   # a panelled office after hours
})

EE = ((300, 60, 1.), (2150, 150, .46), (2900, 210, .26))
EH = ((520, 80, 1.), (1720, 130, .55), (2480, 190, .25))
OH = ((430, 80, 1.), (840, 100, .55), (2400, 200, .10))


def joined(length, parts):
    """Sounds at their times, before they are weighed as one layer."""
    out = np.zeros(round(length*RATE))
    for at, sound, gain in parts:
        start = round(at*RATE)
        n = min(len(out)-start, len(sound))
        if n > 0:
            out[start:start+n] += gain*even(sound)[:n]
    return out


def ratchet(rows, length, rates, rng, air=.15, low=1200, high=4400):
    """Something with teeth, turned at `rates` teeth a second."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    rate = np.interp(u, np.linspace(0, 1, len(rates)), rates)
    place = np.cumsum(rate*(1+.10*(wander(n, 30, rng)-.5)))/RATE
    hits = np.flatnonzero(np.diff(place.astype(int)))
    train = np.zeros(n)
    train[hits] = rng.uniform(.55, 1, len(hits))
    out = through(train, modes(rows, .06))[:n]
    out /= max(np.std(out), 1e-9)
    return (out+air*hiss(n, low, high, rng, 1)*rate/max(rates))*np.minimum(1, np.minimum(u, 1-u)*length/.008)


# ---- the card room --------------------------------------------------------------
STOCK = ((610, .45, .0060), (1240, 1., .0040), (2130, .85, .0026), (3260, .45, .0017))


def snap(rng, size=1.):
    """Card stock springs flat."""
    return struck([(f*size, g, d) for f, g, d in STOCK], .045, .45, rng, 1.)


def card(take, at, rng, level=1., size=1., flight=.085, felt=.55):
    """One card: the air, the corner, and the cloth it lands on."""
    take.add(gust(flight, 520*size, 2500*size, rng, 2.2, 3), at, .42*level, .8)
    take.add(snap(rng, size), at+flight*.82, .85*level, .7)
    if felt:
        take.add(thud(132*size, .017, rng, .9), at+flight*.86, felt*level, .5)
    return take


def riffle(length, rates, rng):
    return ratchet(STOCK, length, rates, rng, .20, 900, 3600)


def coin(rng, note=97, ring=1.):
    f = float(hz(note+rng.uniform(-1.6, 1.6)))
    return struck([(f*r, g, d*ring) for r, g, d in ((1, 1, .085), (1.53, .55, .070), (2.29, .32, .040), (2.87, .16, .026))], .42*ring, .30, rng, .3)


def coins(count, length, rng, note=95):
    times = np.sort(rng.uniform(0, 1, count)**1.4)*length
    return joined(length+.4, [(at, coin(rng, note+rng.uniform(-3, 4), .8), rng.uniform(.35, 1)) for at in times])


def clay(rng, note=82):
    """A gaming chip."""
    f = float(hz(note))
    return struck([(f*r, g, d) for r, g, d in ((1, 1, .013), (1.61, .8, .010), (2.42, .5, .007), (.5, .5, .014))], .09, .5, rng, .5)


def quill(note, length, rng, decay=.62):
    """A harpsichord: two strings, plucked, and the jack that falls back."""
    out = string(note, length, rng, decay, .105)
    out = out+.34*string(note+12, length, rng, .6*decay, .14)
    knock = struck(((410, .7, .008), (1180, 1, .004)), .03, .5, rng, .8)
    out[:len(knock)] += .10*np.max(np.abs(out))*knock/np.max(np.abs(knock))
    return out


def pizz(note, rng, decay=.17):
    """A plucked cello, with its belly."""
    t = clock(6*decay)
    out = string(note, 6*decay, rng, decay, .31)
    return shaped(out, lambda f: (1+1.2/(1+((f-205)/70)**2))/np.sqrt(1+(f/1500)**2))*np.exp(-t/(2.2*decay))


def roll(notes, step, length, rng, voice, late=0.):
    return joined(length, [(i*step+rng.uniform(0, late), voice(n), .74+.26*i/max(1, len(notes)-1)) for i, n in enumerate(notes)])


def voiced(length, notes, vowel, rng, rough=.02, air=.20):
    """A small throat. `notes` are the pitches it slides through, in Hz."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    x = pulses(np.interp(u, np.linspace(0, 1, len(notes)), notes), rng, rough, .22, .34)
    x = x/max(np.std(x), 1e-9)+air*hiss(n, 700, 4200, rng, 1)
    return throat(x*np.sin(np.pi*u**.65)**1.2, vowel)[:n]


def owl(rng):
    def hoo(length, low, high):
        t = clock(length)
        f = curve_hz(length, (low, high, .97*high, .90*high))
        x = np.sin(TAU*np.cumsum(f)/RATE)+.13*np.sin(2*TAU*np.cumsum(f)/RATE)
        return (x+.10*hiss(len(t), 280, 1100, rng))*swell(t, .035, length-.115, .08)
    return joined(.52, [(0, hoo(.10, 318, 340), .55), (.145, hoo(.30, 326, 352), 1.)])


def curve_hz(length, points):
    n = round(length*RATE)
    return np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(points)), points)


def chuckle(rng, count=3, note=104, step=.135):
    return joined(count*step+.16, [(i*step, voiced(.125, (note*(1.10-.07*i), note*(.92-.07*i)), AH, rng, .05, .45), 1-.17*i) for i in range(count)])


def squeaks(rng):
    def one(a, b, length):
        f = curve_hz(length, (a, b, .86*b))
        p = TAU*np.cumsum(f)/RATE
        return (np.sin(p)+.16*np.sin(2*p))*np.sin(np.pi*np.linspace(0, 1, len(f)))**1.2
    return joined(.30, [(0, one(1650, 2350, .055), .8), (.075, one(1850, 2620, .045), .7), (.165, one(1500, 2180, .075), 1.)])


def mrrp(rng):
    """What a cat says when it jumps onto something of yours."""
    length = .24
    x = voiced(length, (265, 300, 455, 520), EH, rng, .02, .10)
    t = np.arange(len(x))/RATE
    return x*(1-.75*np.clip(1-t/.15, 0, 1)*(.5+.5*np.sin(TAU*27*t)))


def giggle(rng, count=4, top=560, step=.112, vowel=EE):
    """The hare."""
    parts = []
    for i in range(count):
        f = top*(1-.075*i)*rng.uniform(.97, 1.03)
        parts += [(i*step, gust(.035, 900, 3000, rng), .16), (i*step+.022, voiced(.078, (.90*f, f, .82*f), vowel, rng, .015, .28), 1-.13*i)]
    return joined(count*step+.12, parts)


def chitter(rng):
    return joined(.26, [(i*.043, voiced(.032, (640-40*i, 520-30*i), EH, rng, .04, .5), 1-.12*i) for i in range(5)])


def nib(length, rng):
    """A quill pen writes on good paper."""
    n = round(length*RATE)
    strokes = np.clip(np.sin(TAU*np.cumsum(5.5+4*wander(n, 6, rng))/RATE), 0, 1)**.6
    return creak(length, (300, 520, 380, 610), ((1300, .8, .003), (2500, 1, .002)), rng)[:n]*strokes+.5*hiss(n, 900, 3400, rng, 1)*strokes


def gleam(rng, notes=(86, 89, 93, 98), step=.032, length=.9):
    """Light on gold."""
    return joined(length, [(i*step, tine(n, length-i*step, rng, .30, 7), .6+.4*i/len(notes)) for i, n in enumerate(notes)])


COURT = (50, 53, 57, 58, 62, 64, 65, 69, 70, 74)


def wildcard(key, step, rng):
    """A court that plays cards by candle light."""
    if key == "click":
        t = Take(.16)
        t.add(snap(rng, 1.05), .002, 1., .5).add(thud(150, .016, rng, .8), .003, .62, .3).add(clay(rng, 79), .010, .34, .4)
        return t, .16, .6
    if key == "message":
        # A letter on the table, its seal, and two notes that ask you to look.
        t = Take(1.25).add(paper(.13, rng, 90), 0, .30, .6)
        card(t, .03, rng, .55, .9, .07)
        t.add(quill(69, .9, rng, .55), .115, .85, 1.2).add(quill(74, 1., rng, .70), .245, 1., 1.3).add(gleam(rng, (86, 93), .05), .26, .26, 1.6, .7)
        return t, 1.25, 1.
    if key == "focus":
        # The corner of a card is lifted.
        t = Take(.17).add(paper(.075, rng, 70, 600, 2600), 0, .7, .4).add(snap(rng, .82), .045, .5, .5).add(thud(170, .010, rng, .6), .047, .4, .3)
        return t, .19, .6
    if key == "select":
        t = Take(.95)
        card(t, 0, rng, .95, 1.05-.02*step, .070)
        t.add(pizz(COURT[step]-12 if step > 6 else COURT[step], rng), .058, .72, .9)
        if step == 0:                                    # the raccoon and the chest
            t.add(iron(70, .10, rng, .7), .085, .30, .6).add(coins(9, .22, rng), .115, .50, 1.1).add(chitter(rng), .16, .24, .8)
        elif step == 1:                                  # the peacock opens its fan
            t.add(ratchet(((520, .7, .006), (1330, 1, .004), (2300, .5, .002)), .20, (38, 95, 60), rng, .35), .085, .44, .8).add(cloth(.24, rng, 300, 2300, 6), .10, .42, .9)
            t.add(quill(77, .5, rng, .30), .26, .30, 1.2)
        elif step == 2:                                  # the owl and the camera
            t.add(shutter(rng), .085, .62, .7).add(owl(rng), .21, .58, 1.1)
        elif step == 3:                                  # the lion laughs at the letter
            t.add(paper(.14, rng, 130), .08, .40, .7).add(chuckle(rng, 3, 100), .17, .72, .8)
        elif step == 4:                                  # the fox runs on ahead
            t.add(gust(.34, 320, 1900, rng, 1.6, 3), .08, .50, 1.1).add(voiced(.10, (430, 760, 560), EH, rng, .02, .2), .20, .30, .9).add(tine(86, .5, rng, .25, 5), .30, .28, 1.2)
        elif step == 5:                                  # stars between the antlers
            t.add(gleam(rng, (82, 86, 89, 94, 98), .036, .75), .09, .56, 1.5).add(breath(.4, OH, rng), .10, .16, 1.2)
        elif step == 6:                                  # the mice drop their masks
            t.add(squeaks(rng), .10, .42, .8).add(clay(rng, 86), .19, .30, .7).add(quill(81, .4, rng, .22), .25, .26, 1.1)
        elif step == 7:                                  # the badger unfolds the world
            t.add(paper(.26, rng, 210, 500, 3000), .07, .62, .7).add(growl(.17, (96, 82), rng, 0, AH), .27, .36, .7)
        elif step == 8:                                  # the cat finds a rainbow
            t.add(mrrp(rng), .09, .50, .8).add(joined(.6, [(i*.024, tine(n, .5, rng, .2, 4), .5+.1*i) for i, n in enumerate((81, 83, 85, 88, 90))]), .24, .38, 1.4)
        else:                                            # the dealer keeps this one
            t.add(giggle(rng, 3, 540), .10, .60, .8).add(gleam(rng, (85, 89, 94)), .33, .28, 1.4)
        return t, .88, .9
    if key == "open":
        # The cloth rolls out, two fists of chips, and the band.
        t = Take(1.2).add(cloth(.30, rng, 130, 1100, 7), 0, .72, .7).add(thud(92, .05, rng, .7), .20, .80, .7)
        t.add(joined(.3, [(i*.035, clay(rng, 80+i), 1-.12*i) for i in range(4)]), .25, .34, .7)
        t.add(roll((50, 57, 62, 65), .055, .95, rng, lambda n: quill(n, .8, rng, .5)), .22, .80, 1.1)
        return t, 1.15, 1.
    if key == "close":
        t = Take(.95).add(roll((65, 62, 57, 50), .050, .8, rng, lambda n: quill(n, .55, rng, .28)), 0, .74, 1.)
        t.add(cloth(.26, rng, 130, 1000, 6), .10, .60, .6).add(thud(82, .055, rng, .8), .30, .85, .7).add(iron(66, .12, rng, .6), .325, .24, .5)
        return t, .92, .9
    if key == "flick":
        t = Take(.30)
        card(t, 0, rng, 1., 1.02, .095, .65)
        return t, .32, .8
    if key == "throw":
        # The dealer throws it across the table, and it spins where it lands.
        t = Take(.62).add(gust(.15, 600, 3000, rng, 1.8, 2), 0, .60, .9).add(ratchet(STOCK, .13, (62, 48), rng, .3), .01, .34, .8)
        t.add(snap(rng, .92), .150, 1., .7).add(thud(124, .024, rng, .9), .152, .8, .6).add(ratchet(STOCK, .20, (44, 26, 12), rng, .1), .18, .20, .8)
        t.add(pizz(57, rng, .13), .152, .42, .9)
        return t, .60, .9
    if key == "deal":
        t = Take(1.1)
        for i in range(5):
            card(t, .092*i, rng, 1-.05*i, 1.06-.03*i, .072, .5)
            t.add(pizz((50, 57, 62, 65, 69)[i], rng, .13), .092*i+.062, .40+.05*i, 1.)
        return t, 1.05, 1.
    if key == "fold":
        # Swept together, squared on the table, and under the hand.
        t = Take(.95)
        for i in range(5):
            t.add(gust(.06, 480, 2100, rng), .040*i, .30, .7).add(snap(rng, .9-.03*i), .040*i+.046, .50, .6)
        t.add(cloth(.22, rng, 260, 1500, 4), .05, .32, .6)
        for at, g in ((.30, .8), (.385, 1.)):
            t.add(thud(168, .016, rng, .7), at, .62*g, .5).add(riffle(.022, (150, 220), rng), at-.004, .36*g, .5)
        t.add(pizz(45, rng, .20), .39, .55, 1.)
        return t, .92, .9
    if key == "shuffle":
        # Two halves run into each other, the bridge falls, and it is squared.
        t = Take(1.35).add(thud(150, .014, rng, .8), 0, .42, .4).add(riffle(.42, (34, 78, 104, 66), rng), .05, .82, .6)
        t.add(riffle(.24, (70, 165, 120), rng), .53, .72, .6).add(gust(.26, 260, 1200, rng, 1.5), .52, .30, .7)
        for at, g in ((.84, .7), (.93, 1.)):
            t.add(thud(158, .017, rng, .8), at, .70*g, .5).add(snap(rng, .8), at, .36*g, .6)
        return t, 1.25, .8
    if key == "arrive":
        # The court sits down.
        t = Take(2.7).add(riffle(.40, (30, 74, 108, 70), rng), .02, .62, .6).add(riffle(.20, (80, 170, 130), rng), .46, .54, .6)
        for i in range(5):
            card(t, .72+.095*i, rng, .60-.02*i, 1.05-.03*i, .07, .5)
        tune = ((.72, 62), (.815, 65), (.91, 69), (1.005, 74), (1.10, 73), (1.29, 74))
        t.add(joined(1.9, [(at-.72, quill(n, 1.1, rng, .55), .8+.2*(n > 72)) for at, n in tune]), .72, .78, 1.2)
        for at, n in ((.72, 38), (1.10, 45), (1.29, 50)):
            t.add(pizz(n, rng, .24), at, .62, 1.)
        t.add(ignite(.42, rng), .30, .26, .9).add(giggle(rng, 3, 520), 1.62, .30, 1.1)
        return t, 2.6, 1.1
    if key == "chip":
        t = Take(.42)
        for at, n, g in ((0, 81, 1.), (.052, 84, .8), (.088, 79, .5), (.112, 82, .28)):
            t.add(clay(rng, n), at, g, .7)
        t.add(thud(140, .014, rng, .7), .002, .5, .4).add(coin(rng, 93, .7), .055, .22, 1.)
        return t, .42, .8
    if key == "travel":
        t = Take(1.5).add(gust(.75, 240, 1700, rng, 1.7, 4), 0, .66, 1.2).add(riffle(.50, (22, 70, 120), rng), .05, .30, .8)
        t.add(joined(1.2, [(i*.047, string(n, .8, rng, .34, .4), .5+.07*i) for i, n in enumerate((50, 53, 57, 62, 65, 69, 74, 77, 81))]), .12, .80, 1.3)
        card(t, .60, rng, .6, 1., .07)
        t.add(bell(62, .8, .34, rng, 2.), .68, .42, 1.6)
        return t, 1.45, 1.1
    if key == "shutter":
        t = Take(.60).add(shutter(rng), 0, 1., .7).add(gust(.24, 300, 2300, rng, 2.6, 8), .055, .46, 1.).add(tine(93, .5, rng, .20, 4), .07, .20, 1.4)
        return t, .60, .9
    if key == "on":
        t = Take(.62).add(ignite(.34, rng), 0, 1., .8).add(pizz(62, rng, .15), .05, .55, .9).add(pizz(69, rng, .17), .135, .50, 1.)
        return t, .60, .9
    if key == "off":
        t = Take(.62).add(snuff(rng), 0, .85, .8).add(pizz(57, rng, .13), .02, .52, .9).add(pizz(50, rng, .18), .11, .55, 1.)
        return t, .60, .9
    if key == "meld":
        # Two cards become one, and it keeps both faces.
        t = Take(1.7)
        card(t, 0, rng, .7, 1.05, .10, 0)
        card(t, .035, rng, .7, .88, .10, 0)
        t.add(cloth(.16, rng, 500, 2600, 3), .06, .34, .7).add(snap(rng, .72), .200, 1., .7).add(thud(88, .06, rng, .6), .202, 1., .8)
        t.add(gust(.42, 380, 2500, rng, 1.1, 6), .19, .28, 1.3)
        for at, notes in ((.205, (45, 57, 61, 67)), (.52, (50, 57, 65, 74))):
            t.add(joined(1.1, [(i*.014, quill(n, .95, rng, .55), 1.) for i, n in enumerate(notes)]), at, .74, 1.2)
        t.add(gleam(rng, (86, 89, 93, 98, 101), .040, 1.), .56, .32, 1.7)
        return t, 1.62, 1.1
    if key == "sleeve":
        t = Take(.55).add(cloth(.22, rng, 420, 2700, 3), 0, .80, .6).add(riffle(.05, (90, 50), rng), .02, .3, .5).add(snap(rng, .85), .175, .4, .5)
        t.add(pizz(62, rng, .12), .18, .40, .9).add(pizz(68, rng, .14), .26, .40, 1.)
        return t, .55, .8
    if key == "reveal":
        # The wild one. Nobody knows what it is until it is on the table.
        t = Take(1.9).add(riffle(.46, (26, 60, 130, 170), rng), 0, .62, .8).add(joined(.5, [(i*.052, pizz(n, rng, .07), .5+.06*i) for i, n in enumerate((50, 51, 53, 54, 56, 57, 59, 60))]), 0, .52, .9)
        card(t, .46, rng, 1.1, .92, .07, .9)
        for i, n in enumerate((50, 57, 62, 66, 69, 74)):
            t.add(quill(n, 1.2, rng, .60), .55+.012*i, .40, 1.2)
        t.add(gleam(rng, (86, 90, 93, 98, 102), .032, 1.), .58, .34, 1.6).add(giggle(rng, 4, 600), .86, .54, .9)
        return t, 1.85, 1.1
    if key == "laugh":
        t = Take(.80).add(giggle(rng, 5, 610, .105), 0, 1., .8).add(clay(rng, 84), .02, .2, .6).add(pizz(65, rng, .10), .01, .3, .9).add(pizz(70, rng, .10), .21, .3, .9)
        return t, .80, 1.
    if key == "hush":
        n = round(.46*RATE)
        u = np.linspace(0, 1, n)
        t = Take(.62).add(hiss(n, 1500, 3900, rng, 1)*np.clip(u/.18, 0, 1)*np.clip((1-u)/.55, 0, 1)**1.4*(.85+.15*wander(n, 40, rng)), 0, 1., .5)
        t.add(cloth(.16, rng, 200, 1200, 3), 0, .3, .5)
        return t, .60, .7
    if key == "pocket":
        t = Take(.50).add(cloth(.17, rng, 260, 1700, 5), 0, .75, .5).add(riffle(.04, (110, 60), rng), .07, .42, .5).add(thud(104, .028, rng, .8), .15, .80, .4).add(pizz(50, rng, .13), .155, .42, .9)
        return t, .50, .7
    if key == "ink":
        # Written, sanded, sealed.
        t = Take(.78).add(nib(.30, rng), 0, .74, .5).add(thud(112, .030, rng, .8), .36, .85, .5).add(clay(rng, 72), .362, .36, .5).add(quill(69, .4, rng, .28), .37, .32, 1.2)
        return t, .74, .8
    if key == "felt":
        t = Take(.36).add(cloth(.12, rng, 220, 1300, 3), 0, .55, .5).add(thud(118, .024, rng, .9), .055, 1., .5).add(pizz(57, rng, .10), .06, .30, .9)
        return t, .36, .7
    raise KeyError(key)


def shutter(rng):
    """Brass leaves, a spring, brass leaves."""
    leaf = ((880, .6, .007), (1920, 1., .005), (3050, .6, .003))
    return joined(.20, [(0, struck(leaf, .05, .3, rng, .8), 1.), (.012, ratchet(leaf, .05, (260, 120), rng, .3), .45), (.071, struck(leaf, .06, .35, rng, .8), .85),
                        (.073, iron(64, .10, rng, .5), .35)])


# ---- the alley ---------------------------------------------------------------------
CAN = ((760, .5, .016), (1410, .9, .013), (2230, 1., .010), (3320, .55, .006))


def pea(rng, size=1.):
    """The ball inside hits the wall of the can."""
    return struck([(f*size*rng.uniform(.98, 1.02), g*rng.uniform(.7, 1), d) for f, g, d in CAN], .10, .28, rng, .5)


def rattled(times, rng):
    parts = []
    for i, at in enumerate(times):
        parts += [(at, pea(rng, 1.06 if i % 2 else .97), rng.uniform(.75, 1)), (at+rng.uniform(.010, .016), pea(rng, 1.12), .38), (at+rng.uniform(.026, .035), pea(rng, .94), .16)]
    return joined(max(times)+.2, parts)


def spraying(length, rng, fat=1.):
    """Paint and gas through a small hole. The hand is never quite still."""
    n = round(length*RATE)
    t = np.arange(n)/RATE
    x = hiss(n, 1500, 5200/fat, rng, 1)+.55*hiss(n, 420, 1500, rng, 1)
    spit = 1+.9*np.exp(-t/.010)
    return x*spit*(.82+.18*wander(n, 26, rng))*(1-np.exp(-t/.004))*np.clip((length-t)/.030, 0, 1)**1.5


def cap(rng, size=1.):
    """A plastic cap."""
    return struck([(f*size, g, d) for f, g, d in ((520, .7, .010), (1130, 1., .007), (1960, .7, .004), (3010, .3, .0025))], .06, .6, rng, .5)


def marker(length, rng, notes=(880, 1240, 1020)):
    """A wide felt tip squeaks on glazed brick."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    f = np.interp(u, np.linspace(0, 1, len(notes)), notes)*(1+.02*(wander(n, 34, rng)-.5))
    p = TAU*np.cumsum(f)/RATE
    x = np.sin(p+.5*np.sin(p))+.30*np.sin(2*p)
    grip = np.clip(1.7*wander(n, 19, rng)-.45, 0, 1)
    return x*grip*np.sin(np.pi*u)**.6+.30*hiss(n, 700, 2900, rng, 1)*np.sin(np.pi*u)**.7


def lick(rng):
    """A long tongue leaves, arrives and comes back with something."""
    out = gust(.10, 380, 1900, rng, 1.6, 2)
    whip = joined(.36, [(0, drip(260, .012, rng, 0), .5), (.012, out, .55), (.115, thud(210, .012, rng, .8), 1.), (.117, drip(520, .010, rng, 0), .8), (.150, gust(.09, 300, 1500, rng, 1.6, 2), .45), (.235, drip(330, .014, rng, 0), .9), (.262, drip(610, .008, rng, 0), .5)])
    return whip


def kick(rng, deep=47., length=.40):
    t = clock(length)
    f = deep+105*np.exp(-t/.026)+260*np.exp(-t/.0045)
    x = np.sin(TAU*np.cumsum(f)/RATE)*np.exp(-t/(.36*length))
    x = np.tanh(1.9*x)+.10*hiss(len(t), 900, 3200, rng)*np.exp(-t/.004)
    return x*np.clip((length-t)/.04, 0, 1)


def snare(rng, length=.24, bright=1.):
    t = clock(length)
    head = np.sin(TAU*np.cumsum(186+60*np.exp(-t/.010))/RATE)*np.exp(-t/.055)+.6*np.sin(TAU*331*t)*np.exp(-t/.035)
    wires = hiss(len(t), 900, 4600*bright, rng, 1)*(np.exp(-t/.060)+.18*np.exp(-t/.13))
    return np.tanh(1.3*head+.85*wires)*np.clip((length-t)/.03, 0, 1)


def hat(rng, ring=.028):
    t = clock(8*ring)
    metal = sum(np.sign(np.sin(TAU*f*t+rng.uniform(0, 6))) for f in (2053, 3697, 2717, 4229, 5113, 3181))
    return shaped(metal+2.2*rng.normal(size=len(t)), band(3300, 7600, 2))*np.exp(-t/ring)


def clap(rng):
    out = joined(.24, [(at, hiss(round(.012*RATE), 800, 3600, rng)*np.exp(-clock(.012)/.004), g) for at, g in ((0, .8), (.011, .7), (.023, .9))]
                 + [(.031, hiss(round(.17*RATE), 850, 3300, rng)*np.exp(-clock(.17)/.045), 1.)])
    return out


def sub(note, length, rng, slide=0.):
    """A long, round bass, warm enough to be heard on small speakers."""
    t = clock(length)
    f = hz(note+slide*np.clip(t/length*1.6-.6, 0, 1))*(1+.5*np.exp(-t/.010))
    p = TAU*np.cumsum(f)/RATE
    return np.tanh(1.7*np.sin(p)+.30*np.sin(2*p)+.12*np.sin(3*p))*np.exp(-t/(1.1*length))*np.minimum(1, t/.004)*np.clip((length-t)/.05, 0, 1)


def rhodes(note, length, rng, decay=.9, bite=1.):
    """An electric piano: a tine, a tone bar and a tired speaker."""
    t = clock(length)
    f = float(hz(note))*(1+rng.uniform(-.0009, .0009))
    p = TAU*f*t
    x = np.sin(p+1.25*bite*np.exp(-t/(.35*decay))*np.sin(p))*np.exp(-t/decay)+.11*bite*np.sin(7.1*p)*np.exp(-t/.045)
    return np.tanh(1.15*x)*(1+.13*np.sin(TAU*4.7*t+1))*np.minimum(1, t/.0022)*np.clip((length-t)/.06, 0, 1)


def shout(kind, note, rng, length=.17):
    """A chopped word: two vowels, one push."""
    first, second = {"yo": (EE, OH), "hey": (EH, EE), "wah": (OO, AH), "oh": (OH, OO), "ah": (AH, AH)}[kind]
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    f = float(hz(note))*np.interp(u, (0, .2, 1), (.93, 1.03, .88))
    x = pulses(f, rng, .02, .2, .30)
    x = x/np.std(x)+.22*hiss(n, 600, 3800, rng, 1)
    turn = np.clip((u-.18)/.34, 0, 1)
    out = even(throat(x, first)[:n])*(1-turn)+even(throat(x, second)[:n])*turn
    return np.tanh(1.5*out/np.max(np.abs(out)))*np.minimum(1, u*length/.007)*np.clip((1-u)/.28, 0, 1)**1.3


def scratch(moves, rng, step):
    """A hand on a record. `moves` are how far each stroke pushes, in seconds
    of the record, and every stroke takes `step`."""
    word = np.concatenate((hiss(round(.05*RATE), 1400, 4200, rng, 1)*.5, shout("ah", 58, rng, .34)/.4))
    n = round(step*len(moves)*RATE)
    at = np.arange(n)/RATE/step
    i = np.minimum(at.astype(int), len(moves)-1)
    start = np.concatenate(([0.], np.cumsum(moves)))[:-1]
    u = at-i
    place = (start[i]+np.asarray(moves)[i]*(.5-.5*np.cos(np.pi*u)))*RATE+.04*RATE
    speed = np.abs(np.gradient(place))
    out = np.interp(np.clip(place, 0, len(word)-1), np.arange(len(word)), word)
    return shaped(out*np.minimum(1, 1.6*speed)+.10*hiss(n, 900, 3200, rng, 1)*np.minimum(1, speed), band(210, 3900, 1))


def ripped(length, rng):
    """Packing tape."""
    return ratchet(((980, .7, .003), (1900, 1, .002), (3100, .6, .0013)), length, (120, 420, 700), rng, .5, 900, 3800)


def zap(rng, high=2100, low=160, length=.20):
    f = low+(high-low)*np.exp(-clock(length)/(.22*length))
    p = TAU*np.cumsum(f)/RATE
    t = clock(length)
    return np.tanh(1.4*np.sin(p+.8*np.sin(.5*p)))*np.exp(-t/(.5*length))*np.clip((length-t)/.02, 0, 1)


def bonk(note, rng):
    """Two heads."""
    f = float(hz(note))
    t = clock(.17)
    return np.sin(TAU*f*(t+.012*(1-np.exp(-t/.012))))*np.exp(-t/.034)+.35*np.sin(TAU*2.4*f*t)*np.exp(-t/.011)+.05*hiss(len(t), 700, 2400, rng)*np.exp(-t/.004)


CREW = ("bag", "hoodie", "lips", "heads", "camera", "moon", "cloud", "clapper", "photos", "tv", "tape", "glass", "boombox", "sticker")


def graffiti(key, step, rng):
    """The crew on the wall. Each of them is also an instrument."""
    if key == "click":
        t = Take(.17).add(cap(rng, 1.05), .001, 1., .4).add(thud(128, .020, rng, .7), .002, .85, .3).add(pea(rng, .9), .012, .26, .5)
        return t, .17, .5
    if key == "message":
        t = Take(1.2).add(pea(rng), 0, .30, .6).add(spraying(.10, rng), .02, .34, .5)
        t.add(rhodes(72, .8, rng, .40), .085, .85, 1.1).add(rhodes(79, 1., rng, .55), .215, 1., 1.2).add(kick(rng, 52, .20), .085, .45, .4)
        return t, 1.2, .9
    if key == "focus":
        t = Take(.17).add(cap(rng, .88), 0, .8, .5).add(cloth(.05, rng, 400, 2000, 2), 0, .4, .3).add(bonk(62, rng), .006, .30, .5)
        return t, .19, .6
    if key == "select":
        t = Take(.85)
        who = CREW[step]
        t.add(cap(rng, 1.), 0, .38, .4)
        if who == "bag":
            t.add(night.teeth(.12, (90, 260), rng, .1), .004, .42, .5).add(kick(rng, 50, .30), .085, 1., .5).add(pea(rng, .8), .12, .24, .7)
        elif who == "hoodie":
            t.add(cloth(.13, rng, 260, 1900, 4), 0, .46, .5).add(snare(rng), .075, .92, .8).add(breath(.26, OO, rng), .10, .26, 1.)
        elif who == "lips":
            t.add(shout("yo", 57, rng, .20), .012, 1., .8).add(kick(rng, 56, .16), .012, .42, .4)
        elif who == "heads":
            t.add(bonk(64, rng), .008, 1., .7).add(bonk(69, rng), .085, .85, .8).add(hat(rng, .020), .085, .22, .6)
        elif who == "camera":
            t.add(shutter(rng), .004, .82, .7).add(scratch((.10, -.09, .14), rng, .062), .085, .56, .7)
        elif who == "moon":
            t.add(sub(36, .42, rng, -2), .010, .85, .4).add(rhodes(63, .6, rng, .30), .020, .42, 1.1).add(rhodes(67, .6, rng, .30), .055, .42, 1.1)
        elif who == "cloud":
            t.add(clap(rng), .010, .66, .9).add(rumble(.60, rng, 60, 240)*np.exp(-clock(.60)/.20), .018, .92, .8)
        elif who == "clapper":
            t.add(struck(((420, .8, .018), (960, 1., .011), (1830, .7, .006)), .12, .4, rng, .7), .060, 1., .9).add(gust(.06, 400, 1700, rng), 0, .36, .5)
        elif who == "photos":
            t.add(joined(.4, [(i*.062, snap(rng, .92+.08*i), 1.) for i in range(3)]), 0, .72, .7).add(joined(.7, [(i*.062, rhodes(n, .5, rng, .25), 1.) for i, n in enumerate((68, 72, 75))]), .008, .56, 1.)
        elif who == "tv":
            t.add(zap(rng), .006, .80, .8).add(hiss(round(.12*RATE), 900, 3600, rng, 1)*np.exp(-clock(.12)/.04), .05, .32, .6)
        elif who == "tape":
            t.add(ripped(.17, rng), 0, .82, .6).add(thud(160, .016, rng, .8), .175, .62, .5)
        elif who == "glass":
            t.add(marker(.09, rng, (760, 1180)), 0, .62, .6).add(marker(.09, rng, (820, 1320)), .115, .62, .6).add(bonk(76, rng), .21, .34, .8)
        elif who == "boombox":
            t.add(cap(rng, .62), 0, .72, .5).add(joined(.6, [(0, rhodes(n, .55, rng, .30), 1.) for n in (56, 60, 63, 67)]), .055, .72, .9).add(kick(rng, 50, .22), .055, .62, .4)
        else:
            t.add(ripped(.07, rng), 0, .42, .5).add(drip(420, .016, rng, 0), .075, 1., .7).add(bonk(71, rng), .078, .46, .7)
        return t, .80, .9
    if key == "open":
        t = Take(.95).add(rattled((0, .085), rng), 0, .50, .6).add(spraying(.22, rng, 1.2), .16, .52, .7)
        t.add(joined(.8, [(i*.008, rhodes(n, .7, rng, .38), 1.) for i, n in enumerate((53, 56, 60, 63, 67))]), .20, .85, 1.).add(kick(rng, 50, .24), .20, .55, .4)
        return t, .95, .9
    if key == "close":
        # The needle comes off.
        t = Take(.70).add(joined(.5, [(i*.006, rhodes(n, .22, rng, .16), 1.) for i, n in enumerate((67, 63, 60, 53))]), 0, .62, .8)
        t.add(scratch((-.16,), rng, .16), .06, .60, .7).add(cap(rng, .8), .23, .80, .5).add(thud(108, .030, rng, .7), .232, .72, .4)
        return t, .66, .8
    if key == "on":
        t = Take(.55).add(cap(rng, 1.1), 0, .60, .5).add(spraying(.07, rng), .02, .34, .5).add(rhodes(60, .4, rng, .22), .03, .80, 1.).add(rhodes(67, .4, rng, .26), .105, .85, 1.)
        return t, .54, .9
    if key == "off":
        t = Take(.55).add(rhodes(63, .35, rng, .20), 0, .80, 1.).add(rhodes(56, .4, rng, .22), .080, .85, 1.).add(cap(rng, .75), .16, .70, .5)
        return t, .54, .9
    if key == "wake":
        t = Take(.70).add(marker(.13, rng, (620, 1050)), 0, .40, .6).add(bonk(57, rng), .10, .45, .6).add(bonk(64, rng), .16, .45, .6).add(rattled((.25, .335), rng), 0, .50, .7).add(rhodes(65, .4, rng, .25), .25, .5, 1.)
        return t, .70, .9
    if key == "arrive":
        # A shake, a long line, and the crew counts itself in.
        t = Take(2.5).add(rattled((0, .10, .21, .31), rng), 0, .62, .7).add(spraying(.62, rng, 1.1), .46, .52, .7).add(marker(.16, rng, (700, 1180, 900)), 1.02, .24, .7)
        beat = 60/92/2
        for i, sound, g in ((0, kick(rng, 50, .28), .95), (1, hat(rng, .022), .30), (1.5, kick(rng, 52, .18), .60), (2, snare(rng), .80)):
            t.add(sound, 1.18+i*beat, g, .7)
        t.add(joined(1.1, [(i*.010, rhodes(n, 1., rng, .50), 1.) for i, n in enumerate((53, 60, 63, 67, 72))]), 1.18+2*beat, .80, 1.1)
        t.add(shout("yo", 60, rng, .19), 1.18+2*beat+.02, .30, 1.)
        return t, 2.45, 1.
    if key == "spray":
        t = Take(.62).add(cap(rng, 1.15), 0, .40, .4).add(spraying(.42, rng), .012, 1., .5).add(cap(rng, .95), .445, .22, .4)
        return t, .58, .7
    if key == "stamp":
        # Slapped on, and rubbed down with a sleeve.
        t = Take(.52).add(ripped(.075, rng), 0, .44, .5).add(clap(rng), .092, .74, .8).add(kick(rng, 58, .20), .092, .85, .5).add(cloth(.13, rng, 380, 1900, 3), .20, .30, .5)
        return t, .52, .8
    if key == "shake":
        t = Take(.62).add(rattled((0, .082, .176, .255, .345), rng), 0, 1., .8).add(cloth(.36, rng, 200, 900, 5), 0, .22, .4)
        return t, .60, .8
    if key == "tongue":
        t = Take(.55).add(lick(rng), 0, 1., .6).add(bonk(60, rng), .115, .28, .7).add(sub(41, .16, rng, 5), .235, .42, .4)
        return t, .52, .7
    if key == "peel":
        t = Take(.34).add(ripped(.16, rng), 0, 1., .5).add(drip(520, .010, rng, 0), .165, .5, .6)
        return t, .34, .6
    if key == "drop":
        # The needle goes down on the crew.
        t = Take(1.05).add(cap(rng, .7), 0, .52, .5).add(scratch((.16, -.15, .20), rng, .105), .06, .85, .7).add(zap(rng, 130, 900, .22)[::-1], .32, .26, .8)
        t.add(kick(rng, 46, .42), .50, 1.1, .6).add(clap(rng), .50, .34, 1.).add(shout("hey", 60, rng, .20), .50, .42, 1.)
        return t, 1.05, .9
    if key == "stop":
        # Somebody leans on the record.
        n = round(.52*RATE)
        u = np.linspace(0, 1, n)
        chord = sum(rhodes(m, 1.1, rng, .9) for m in (53, 60, 63, 67))+.8*np.resize(kick(rng, 48, .3), round(1.1*RATE))
        spin = np.cumsum((1-u)**1.4)
        t = Take(.72).add(np.interp(spin, np.arange(len(chord)), chord)*np.clip((1-u)/.15, 0, 1), 0, 1., .6).add(cap(rng, .7), .50, .52, .5)
        return t, .70, .7
    raise KeyError(key)


# ---- what the crew plays when it is let off the wall -------------------------------
TEMPO = 92
STEP = 60/TEMPO/4
BAR = 32*STEP
PARTS = ("kick", "snare", "vox", "hats", "scratch", "bass", "keys", "perc")


def stem(part):
    """Two bars of one of the crew. All of them are the same length to the
    sample, so they stay together however they are started and stopped."""
    rng = dice("cypher/"+part)
    t = Take(BAR, True)

    def at(step):
        return step*STEP+(.024 if step % 2 else 0)
    if part == "kick":
        for s, g in ((0, 1.), (3, .72), (10, .92), (16, 1.), (19, .66), (25, .60), (26, .92)):
            t.add(kick(rng, 46, .36), at(s), g, .25)
        rms, wet = .036, .4
    elif part == "snare":
        for s, g in ((4, 1.), (12, 1.), (15, .26), (20, 1.), (23, .20), (28, 1.), (31, .34)):
            t.add(snare(rng, .26 if g > .5 else .12, 1. if g > .5 else .8), at(s)+.004, g, .8)
        rms, wet = .019, .9
    elif part == "hats":
        for s in range(0, 32):
            g = (.95 if s % 4 == 2 else .62) if s % 2 == 0 else (.30 if s % 8 in (3, 7) else 0)
            if g:
                t.add(hat(rng, .085 if s in (14, 30) else .021), at(s)+rng.uniform(0, .004), g, .3)
        for s, n in ((6, 60), (7, 57), (22, 60), (23, 64), (29, 57)):
            t.add(bonk(n, rng), at(s), .62, .8)
        rms, wet = .010, .7
    elif part == "bass":
        for s, n, length, slide in ((0, 29, .40, 0), (3, 29, .28, 0), (6, 32, .24, 0), (10, 34, .36, 1), (14, 36, .26, -1), (16, 37, .42, 0), (19, 37, .26, 0), (22, 36, .24, 0), (26, 34, .26, -3), (29, 31, .18, 0), (30, 28, .26, 1)):
            t.add(sub(n, length, rng, slide), at(s), .9, .12)
        rms, wet = .040, .25
    elif part == "keys":
        for s, notes, length, g in ((0, (53, 56, 60, 63, 67), 1.5, 1.), (11, (56, 60, 63, 67), .30, .62), (16, (49, 56, 60, 63, 65), 1.35, 1.), (26, (52, 58, 63, 68), .70, .80)):
            for i, n in enumerate(notes):
                t.add(rhodes(n, length, rng, .75*length, .8), at(s)+.009*i, .42*g, 1.)
        rms, wet = .022, 1.
    elif part == "vox":
        for s, kind, n, g in ((2, "yo", 60, 1.), (7, "ah", 56, .5), (8, "wah", 63, .85), (14, "hey", 65, .8), (18, "yo", 58, .9), (21, "oh", 56, .55), (24, "wah", 61, .85), (27, "hey", 64, .5), (30, "yo", 68, .95)):
            t.add(shout(kind, n, rng, .19 if g > .6 else .11), at(s), g, 1.)
        rms, wet = .021, 1.
    elif part == "scratch":
        for s, moves, step in ((6, (.10, -.09, .13, -.12), STEP*.5), (13, (.20,), STEP), (22, (.09, -.08, .09, -.08, .16), STEP*.5), (30, (-.16, .18), STEP*.75)):
            t.add(scratch(moves, rng, step), at(s) if s % 2 == 0 else s*STEP, 1., .8)
        for s in (4, 20):
            t.add(shutter(rng), at(s), .55, .8)
        rms, wet = .017, .9
    else:
        for s in (12, 28):
            t.add(clap(rng), at(s), 1., 1.1)
        for s in range(0, 32, 2):
            t.add(pea(rng, 1.05 if s % 4 else .95), at(s)+.5*STEP, .26 if s % 4 else .42, .5)
        t.add(ripped(STEP*2.4, rng), at(29), .50, .7).add(cap(rng, .8), at(5), .5, .6).add(cap(rng, 1.), at(21), .5, .6).add(cap(rng, 1.2), at(22), .4, .6)
        rms, wet = .013, .8
    x = placed(t, "graffiti", BAR, wet)
    x = shaped(x, lambda f: 1/np.sqrt(1+(30/f)**6)/np.sqrt(1+(f/9500)**4), True)
    x *= rms/np.sqrt(np.mean(x*x))
    return np.rint(.22*np.tanh(x/.22)*32767).astype("<i2")


# ---- the exchange -------------------------------------------------------------------
def vibe(note, length, rng, decay=1., soft=1.5):
    """A vibraphone, with its fans turning."""
    f = float(hz(note))
    x = struck(((f, 1., decay), (3.98*f, .26, .22*decay), (9.6*f, .07, .04)), length, soft, rng, .08)
    t = np.arange(len(x))/RATE
    return x*(1+.22*np.sin(TAU*5.1*t+1.1))


def relay(rng, size=1.):
    """An armature drops onto its contact."""
    return struck([(f*size, g, d) for f, g, d in ((390, .6, .012), (920, 1., .008), (1870, .8, .005), (2960, .4, .003))], .07, .5, rng, .5)


def plug(rng, size=1.):
    """A brass tip finds its socket: the sleeve, the spring, the stop."""
    spring = struck([(f*size, g, d) for f, g, d in ((1320, .8, .020), (2140, 1., .014), (3280, .4, .008))], .12, .4, rng, .4)
    return joined(.22, [(0, ratchet(((900, .6, .003), (1900, 1, .002)), .045, (320, 180), rng, .5, 700, 3000), .42), (.040, spring, .62), (.050, relay(rng, .9*size), 1.), (.053, thud(118, .024, rng, .5), .8)])


def dialled(count, rng):
    """The disc is let go, and the governor brings it home."""
    length = count/11.5
    whirr = hiss(round(length*RATE), 500, 1500, rng)*(.6+.4*np.sin(TAU*74*clock(length)))
    return joined(length+.10, [(0, whirr, .22)]+[(i/11.5, relay(rng, 1.12 if i % 2 else 1.04), .8) for i in range(count)]+[(length, relay(rng, .7), 1.)])


def knock(rng, size=1., ring=.02):
    """Bakelite on bakelite."""
    return struck([(f*size, g, d) for f, g, d in ((510, .7, ring), (1130, 1., .6*ring), (2260, .5, .3*ring), (3700, .2, .15*ring))], .14, .5, rng, .5)


def brass(rng, size=1.):
    """A plug touches the collar it stands in."""
    return struck([(f*size, g, d) for f, g, d in ((1480, .6, .05), (2910, 1., .032), (4630, .5, .018))], .20, .4, rng, .25)


def pulley(length, rates, rng):
    """The weight of a cord runs under the shelf."""
    return joined(length+.05, [(0, ratchet(((210, 1, .012), (480, .7, .007), (1050, .3, .004)), length, rates, rng, .22, 250, 1500), 1.), (0, cloth(length, rng, 300, 2200, 3), .42)])


def line(length, rng, notes=(350, 440)):
    """An open line."""
    t = clock(length)
    return sum(np.sin(TAU*f*t+i) for i, f in enumerate(notes))*swell(t, .012, .3*length, .35*length)


def filament(rng, note):
    """A lamp comes up."""
    return vibe(note, .7, rng, .26, .9)


def buzzer(length, rng):
    t = clock(length)
    x = np.sign(np.sin(TAU*120*t))*(.8+.2*np.sin(TAU*31*t))
    return shaped(x, band(260, 1500, 2))*np.minimum(1, t/.006)*np.clip((length-t)/.02, 0, 1)


LAMPS = (60, 64, 67, 72, 74, 69, 62, 76)   # one note for each lamp on the board


def switchboard(key, step, rng):
    """The operator's board."""
    if key == "click":
        return Take(.16).add(knock(rng, 1.25, .010), 0, .8, .4).add(relay(rng, 1.1), .012, .6, .4), .120, .4
    if key == "press":
        return Take(.16).add(knock(rng, 1.15, .010), 0, .8, .4).add(relay(rng, 1.15), .012, .55, .4), .16, .4
    if key == "message":
        t = Take(1.1).add(relay(rng), 0, .6, .5).add(vibe(76, 1., rng, .45), .01, .8, 1.1).add(vibe(72, 1., rng, .6), .16, .85, 1.2)
        return t.add(relay(rng, 1.2), .16, .35, .5), 1.05, .9
    if key == "focus":
        return Take(.16).add(struck(((2350, 1, .020), (4100, .4, .010)), .12, .6, rng, .15), 0, .5, .6).add(relay(rng, 1.35), 0, .35, .4), .18, .6
    if key == "select":
        t = Take(.95).add(knock(rng, .95, .016), 0, .85, .5).add(relay(rng, .95), .030, 1., .5).add(thud(104, .03, rng, .5), .030, .55, .4)
        return t.add(filament(rng, LAMPS[step]), .045, .44, 1.1), .85, .8
    if key == "on":
        t = Take(.60).add(knock(rng, 1.05, .013), 0, .8, .5).add(relay(rng, 1.), .022, .85, .5)
        return t.add(filament(rng, 72), .035, .50, 1.1), .55, .7
    if key == "off":
        t = Take(.60).add(knock(rng, .85, .015), 0, .85, .5).add(relay(rng, .78), .020, .9, .5)
        return t.add(vibe(60, .5, rng, .14, 1.4), .015, .50, 1.), .50, .7
    if key == "mark":
        # A bookmark is pushed under its clip.
        t = Take(.90).add(cloth(.09, rng, 500, 2800, 3), 0, .30, .5).add(relay(rng, 1.05), .070, .8, .5).add(knock(rng, .9, .016), .072, .5, .5)
        return t.add(filament(rng, 72), .085, .42, 1.1).add(filament(rng, 79), .175, .40, 1.2), .85, .8
    if key == "wake":
        # The desk comes up on its counterweight.
        t = Take(.95).add(pulley(.34, (26, 60, 34), rng), 0, .50, .5).add(thud(82, .06, rng, .5), .350, .95, .5).add(knock(rng, .62, .024), .353, .6, .6)
        return t.add(relay(rng, .9), .43, .55, .5).add(filament(rng, 64), .44, .26, 1.1).add(filament(rng, 71), .50, .24, 1.1), .92, .8
    if key == "pull":
        return Take(.42).add(brass(rng, 1.), 0, .62, .6).add(pulley(.24, (18, 46, 30), rng), .02, .62, .5), .42, .6
    if key == "patch":
        t = Take(.95).add(pulley(.13, (60, 26), rng), 0, .40, .5).add(plug(rng, .94), .085, 1., .5).add(knock(rng, .7, .022), .132, .75, .5)
        return t.add(relay(rng, .8), .21, .8, .5).add(line(.42, rng), .235, .20, .7), .85, .8
    if key == "unplug":
        t = Take(.80).add(plug(rng, 1.1)[::-1], 0, .42, .4).add(relay(rng, 1.1), .02, .8, .5).add(pulley(.30, (40, 120, 150), rng), .05, .78, .5)
        return t.add(thud(88, .05, rng, .6), .345, 1., .5).add(brass(rng, .86), .348, .55, .7).add(knock(rng, .6, .02), .42, .28, .6), .75, .7
    if key == "lever":
        t = Take(.34).add(ratchet(((740, .8, .004), (1640, 1, .003)), .05, (70, 140), rng, .1, 600, 2400), 0, .36, .4).add(knock(rng, 1.1, .013), .050, 1., .5)
        return t.add(relay(rng, .88), .066, .9, .5).add(relay(rng, 1.2), .115, .42, .6), .32, .6
    if key == "lift":
        t = Take(.75).add(knock(rng, .62, .03), 0, .9, .5).add(knock(rng, .86, .02), .07, .5, .5).add(relay(rng, .8), .10, .8, .5)
        return t.add(hiss(round(.4*RATE), 700, 2600, rng)*swell(clock(.4), .02, .1, .25), .12, .10, .5).add(line(.34, rng), .14, .16, .6), .70, .6
    if key == "hang":
        t = Take(.80).add(knock(rng, .55, .034), 0, 1., .5).add(thud(92, .05, rng, .5), 0, .8, .4).add(knock(rng, .7, .02), .075, .55, .5)
        return t.add(struck(((1568, 1, .22), (1976, .7, .2), (4300, .12, .05)), .6, .8, rng, .1), .012, .16, 1.2), .75, .7
    if key == "wind":
        return Take(.40).add(ratchet(((720, .8, .005), (1500, 1, .003), (2600, .4, .002)), .26, (20, 44, 38), rng, .16, 600, 2000), 0, .7, .5).add(relay(rng, .8), .27, .8, .5), .38, .5
    if key == "dial":
        return Take(1.05).add(dialled(6, rng), 0, 1., .5), .85, .6
    if key == "call":
        t = Take(.85).add(relay(rng, .9), 0, .8, .5).add(buzzer(.15, rng), .02, .52, .6).add(buzzer(.22, rng), .25, .52, .6)
        return t.add(relay(rng, 1.1), .46, .5, .5).add(filament(rng, 76), .05, .26, 1.), .80, .7
    if key == "open":
        t = Take(.60).add(cloth(.18, rng, 300, 2600, 3), 0, .5, .5).add(creak(.16, (40, 70), ((300, .8, .014), (720, 1, .010)), rng), .01, .28, .5)
        return t.add(knock(rng, .8, .02), .175, .8, .5).add(relay(rng, .9), .19, .5, .5), .55, .6
    if key == "close":
        return Take(.50).add(cloth(.13, rng, 300, 2200, 3), 0, .45, .5).add(thud(98, .05, rng, .5), .115, .9, .5).add(knock(rng, .7, .02), .118, .7, .5), .48, .6
    if key == "party":
        # Two plugs go in, and the lamps agree on a chord.
        t = Take(1.7)
        for at, s in ((0, .94), (.24, 1.02)):
            t.add(plug(rng, s), at, .9, .5).add(knock(rng, .7, .02), at+.045, .6, .5)
        t.add(relay(rng, .8), .42, .8, .5)
        for i, n in enumerate((60, 67, 72, 76)):
            t.add(vibe(n, 1.1, rng, .6), .46+.075*i, .5, 1.1)
        return t, 1.6, .9
    if key == "clear":
        t = Take(1.3)
        for i in range(6):
            t.add(pulley(.16, (60, 150), rng), .085*i, .42, .5).add(thud(84+4*i, .045, rng, .6), .15+.085*i, .8, .5).add(brass(rng, .82+.05*i), .152+.085*i, .36, .6)
        return t.add(knock(rng, .5, .03), .72, .7, .6), 1.2, .8
    if key == "arrive":
        # The mains, a row of relays, the lamps, and the first two plugs.
        t = Take(2.6).add(relay(rng, .5), 0, 1., .6).add(thud(66, .09, rng, .5), .004, 1., .5)
        hum = clock(1.9)
        t.add((np.sin(TAU*60*hum)+.6*np.sin(TAU*120*hum)+.22*np.sin(TAU*180*hum))*swell(hum, .5, .4, .9), .05, .30, .4)
        for i in range(16):
            t.add(relay(rng, .8+.03*i), .30+.044*i, .42+.02*i, .6)
        for i, n in enumerate((48, 60, 64, 67, 72, 76)):
            t.add(vibe(n, 1.5, rng, .9), 1.02+.05*i, .36, 1.2)
        return t.add(plug(rng), 1.36, .5, .5).add(plug(rng, 1.05), 1.55, .5, .5), 2.5, .9
    raise KeyError(key)


# ---- levels ---------------------------------------------------------------------------
CUES = {
    "wildcard": ("focus", "select", "open", "close", "flick", "throw", "deal", "fold", "shuffle", "arrive", "chip", "travel", "shutter",
                 "on", "off", "meld", "sleeve", "reveal", "laugh", "hush", "pocket", "ink", "felt"),
    "graffiti": ("open", "close", "on", "off", "focus", "select", "wake", "arrive", "spray", "stamp", "shake", "tongue", "peel", "drop", "stop"),
    "switchboard": ("open", "close", "on", "off", "focus", "select", "press", "wake", "arrive", "pull", "patch", "unplug", "lever", "lift",
                    "hang", "wind", "dial", "call", "mark", "party", "clear"),
}
STEPS = {"wildcard": len(COURT), "graffiti": len(CREW), "switchboard": len(LAMPS)}
THEMES = {"wildcard": wildcard, "graffiti": graffiti, "switchboard": switchboard}
LEVELS = {
    "focus": (.0052, .042), "select": (.0165, .080), "open": (.0200, .096), "close": (.0190, .096), "on": (.0165, .080), "off": (.0165, .080),
    "arrive": (.0230, .099), "click": (.0400, .205), "message": (.0540, .225),
    "flick": (.0150, .090), "throw": (.0200, .098), "deal": (.0200, .098), "fold": (.0200, .098), "shuffle": (.0200, .098), "chip": (.0180, .092),
    "travel": (.0210, .098), "shutter": (.0180, .092), "meld": (.0240, .099), "sleeve": (.0160, .088), "reveal": (.0240, .099), "laugh": (.0165, .088),
    "hush": (.0130, .070), "pocket": (.0170, .092), "ink": (.0165, .090), "felt": (.0150, .088),
    "wake": (.0160, .088), "spray": (.0170, .094), "stamp": (.0220, .098), "shake": (.0180, .094), "tongue": (.0200, .098), "peel": (.0150, .088),
    "drop": (.0260, .099), "stop": (.0210, .098),
}
# The board is quiet wood and brass, heard close by.
BOARD = {
    "press": (.0150, .090), "focus": (.0070, .060), "select": (.0188, .092), "pull": (.0150, .085), "patch": (.0230, .110), "unplug": (.0220, .110),
    "lever": (.0200, .105), "lift": (.0200, .100), "hang": (.0220, .105), "wind": (.0170, .090), "dial": (.0190, .095), "call": (.0190, .092),
    "open": (.0180, .095), "close": (.0190, .098), "on": (.0170, .092), "off": (.0170, .092), "mark": (.0180, .095), "wake": (.0180, .095),
    "party": (.0220, .100), "clear": (.0230, .105), "arrive": (.0230, .105),
}


def phrase(theme, key, step=0):
    """One cue, as it is stored."""
    board = theme == "switchboard"
    take, length, wet = THEMES[theme](key, step, dice(f"{'board' if board else theme}/{key}/{step}"))
    loud, peak = (BOARD if board and key in BOARD else LEVELS)[key]
    if theme == "graffiti":
        # Low voices need a little more to carry, and six of the crew may talk at once.
        loud, peak = {"message": (.0620, peak), "select": (.88*loud, .88*peak)}.get(key, (loud, peak))
    return finished(placed(take, theme, length, wet), loud, peak, min(.45, .42*length))


# ---- the login screen -------------------------------------------------------------------
def login(theme):
    rng = dice("login/board" if theme == "switchboard" else "login/"+theme)
    t = Take(LOOP, True)
    if theme == "wildcard":
        # A minuet after midnight: four bars, three in each, and cards between them.
        beat = LOOP/12
        for at, notes in ((-.12, (38, 50, 57)), (2., (43, 50, 58)), (4., (45, 52, 55)), (6., (38, 50, 53))):
            t.add(bowed((notes[0],), 2.5, rng, 3, .25)*swell(clock(2.5), .35, 1.4, .7), at, .40, 1.)
            t.add(bowed((notes[2],), 2.4, rng, 2, .2)*swell(clock(2.4), .45, 1.2, .7), at+.08, .26, 1.2)
        for bar, (low, mid) in enumerate(((38, (53, 57)), (43, (55, 58)), (45, (55, 61)), (38, (53, 57)))):
            t.add(pizz(low, rng, .30), .06+3*bar*beat, .72, .9)
            for i in (1, 2):
                for n in mid:
                    t.add(pizz(n, rng, .13), .06+(3*bar+i)*beat, .30, 1.)
        tune = ((0, 74, 1.), (1, 69, .7), (1.5, 70, .6), (2, 72, .7), (3, 70, .9), (4, 67, .7), (4.5, 69, .6), (5, 70, .7),
                (6, 69, .9), (6.5, 67, .6), (7, 65, .7), (7.5, 64, .6), (8, 61, .8), (9, 62, 1.), (10, 69, .55), (11, 65, .55))
        for at, n, g in tune:
            t.add(quill(n, 1.5, rng, .62), .06+at*beat+rng.uniform(0, .010), .62*g, 1.3)
        card(t, 5.35, rng, .20, 1., .09)
        card(t, 5.60, rng, .16, .9, .09)
        t.add(riffle(.34, (30, 80, 110, 60), rng), 7.10, .13, .9).add(owl(rng), 3.30, .13, 2.4, .3)
        for at in rng.uniform(0, LOOP, 18):
            t.add(night.crack(2, .02, rng, 1300, 3000), at, rng.uniform(.02, .06), .8)
        rms = .046
    elif theme == "graffiti":
        # Half time, late, one lamp. Somebody is still painting.
        beat = LOOP/16
        for at, notes in ((0, (41, 53, 56, 60, 63)), (4*beat, (37, 53, 56, 60, 63)), (8*beat, (46, 53, 56, 61, 65)), (12*beat, (36, 52, 58, 63, 67))):
            for i, n in enumerate(notes):
                t.add(rhodes(n, 2.6, rng, 1.3, .7), .05+at+.012*i, .34, 1.2)
        for bar in range(4):
            t.add(kick(rng, 44, .42), .05+4*bar*beat, .95, .3).add(snare(rng, .30, .9), .05+(4*bar+2)*beat, .62, 1.2)
            t.add(kick(rng, 46, .30), .05+(4*bar+(2.75 if bar % 2 else 1.75))*beat, .60, .3)
            for i in range(8):
                t.add(hat(rng, .020), .05+(4*bar+i*.5)*beat+(.022 if i % 2 else 0), .15 if i % 2 else .22, .5)
        for at, n, length in ((0, 29, .9), (1.75, 29, .4), (4, 25, .9), (6.75, 32, .4), (8, 34, .9), (9.75, 34, .4), (12, 24, .9), (14.75, 28, .45)):
            t.add(sub(n+12, length, rng), .05+at*beat, .70, .15)
        for at, n, g in ((1, 75, .5), (2.5, 72, .4), (5, 70, .5), (6.5, 68, .4), (9, 72, .5), (10, 75, .45), (13, 70, .5), (14.5, 67, .4)):
            t.add(rhodes(n, .9, rng, .4), .05+at*beat, g, 1.6)
        t.add(spraying(.55, rng, 1.2), 3.30, .16, 1.).add(rattled((0, .09, .19), rng), 2.85, .16, 1.).add(spraying(.32, rng, 1.2), 6.72, .13, 1.)
        n = round(LOOP*RATE)
        t.add(hiss(n, 300, 3200, rng, 1, True)*.6+np.where(rng.random(n) < 9/RATE, rng.normal(size=n)*22, 0), 0, .055, .3)
        rms = .050
    else:
        # Hold music: a small hotel trio, vibraphone, bass and brushes.
        beat = LOOP/16
        for bar, (low, notes) in enumerate(((36, (60, 64, 67, 71)), (33, (60, 64, 67, 69)), (38, (60, 65, 69, 72)), (31, (59, 65, 69, 71)))):
            for i, n in enumerate(notes):
                t.add(vibe(n-12 if n > 69 else n, 2.4, rng, 1.2, 2.2), .05+4*bar*beat+.02*i, .24, 1.2)
            for i, k in enumerate((0, 7, 12, 10 if bar % 2 else 9)):
                t.add(pizz(low+k, rng, .30), .05+(4*bar+i)*beat, .80, .6)
            for i in range(4):
                for off, g in ((0, .10), (.66, .05)):
                    t.add(hiss(round(.16*RATE), 1200, 4200, rng, 1)*swell(clock(.16), .03, .02, .10), .05+(4*bar+i+off)*beat, g*(1.5 if i % 2 and not off else 1), .6)
        for at, n, g in ((0, 76, .7), (1, 79, .5), (1.66, 76, .5), (2.66, 72, .6), (4, 74, .7), (4.66, 76, .5), (5.66, 72, .6), (8, 77, .7), (9, 76, .5), (9.66, 74, .5),
                         (10.66, 72, .6), (12, 71, .7), (12.66, 74, .5), (13.66, 79, .7), (15, 77, .4)):
            t.add(vibe(n, 1.4, rng, .55), .05+at*beat+rng.uniform(0, .008), .62*g, 1.2)
        rms = .036
    x = shaped(placed(t, theme, LOOP), lambda f: 1/np.sqrt(1+(36/f)**6)/np.sqrt(1+(f/7600)**4), True)
    x *= rms/np.sqrt(np.mean(x*x))
    return np.rint(.24*np.tanh(x/.24)*32767).astype("<i2")


def loop_sheet():
    """The crew's eight parts one after another at half the rate: nothing in them lies above 11 kHz."""
    parts = []
    for part in PARTS:
        x = stem(part).astype(float)
        n = (len(x)+1)//2
        s = np.fft.rfft(x)[:n//2+1]
        edge = len(s)//30
        s[-edge:] *= np.linspace(1, 0, edge)
        parts.append(np.clip(np.rint(np.fft.irfft(s, n)*n/len(x)), -32767, 32767))
    return np.concatenate(parts).astype("<i2")
