"""The sounds of Thorn, Vesper, Seam and Murmur, built from what makes them.

Bells, iron, reeds, wings, zip teeth and a raven are modelled as objects that
are struck, rubbed or blown, and each theme plays in a room of its own. Nothing
is sampled. All recordings are CC0-1.0. Generator: SPDX-License-Identifier:
LGPL-2.1-only. NumPy is an authoring dependency only.
"""
from functools import lru_cache
from hashlib import sha256

import numpy as np


RATE = 44100
LOOP = 8
TAU = 2*np.pi


def dice(text):
    return np.random.default_rng(int.from_bytes(sha256(text.encode()).digest()[:8], "big"))


def clock(length):
    return np.arange(max(8, round(length*RATE)))/RATE


def hz(midi):
    return 440*2**((np.asarray(midi, float)-69)/12)


def size_for(n):
    return 1 << int(np.ceil(np.log2(max(2, n))))


def curve(t, *points):
    """Straight lines through (time, value)."""
    at, value = zip(*points)
    return np.interp(t, at, value)


def swell(t, rise, hold, fall):
    """Rises like breath, holds, and falls away."""
    up, down = np.clip(t/max(rise, 1e-4), 0, 1), np.clip((rise+hold+fall-t)/max(fall, 1e-4), 0, 1)
    return np.sin(.5*np.pi*up)**2*np.sin(.5*np.pi*down)**2


# ---- tools ------------------------------------------------------------------
def shaped(x, response, wrap=False):
    """The spectrum of x times a response, given as a function of frequency."""
    n = len(x)
    size = n if wrap else size_for(n+4096)
    freq = np.fft.rfftfreq(size, 1/RATE)
    return np.fft.irfft(np.fft.rfft(x, size)*response(np.maximum(freq, 1.)), size)[:n]


def band(low, high, steep=2):
    return lambda f: 1/np.sqrt(1+(low/f)**(2*steep))/np.sqrt(1+(f/high)**(2*steep))


def hiss(n, low, high, rng, steep=2, wrap=False):
    x = shaped(rng.normal(size=n), band(low, high, steep), wrap)
    return x/max(np.std(x), 1e-9)


def wander(n, rate, rng, wrap=False):
    """Smooth random movement from 0 to 1, about `rate` turns a second."""
    count = max(3, round(n/RATE*rate)+2)
    points = rng.uniform(0, 1, count)
    if wrap:
        points[-1] = points[0]
    x = np.linspace(0, count-1, n)
    i = np.minimum(x.astype(int), count-2)
    u = x-i
    u = u*u*(3-2*u)
    return points[i]+(points[i+1]-points[i])*u


def through(x, body, wrap=False):
    """x played through whatever rings with the response `body`."""
    if wrap:
        # Everything that runs past the end comes in again at the start.
        whole = np.zeros(len(x))
        for i in range(0, len(body), len(x)):
            part = body[i:i+len(x)]
            whole[:len(part)] += part
        return np.fft.irfft(np.fft.rfft(x)*np.fft.rfft(whole), len(x))
    size = size_for(len(x)+len(body))
    return np.fft.irfft(np.fft.rfft(x, size)*np.fft.rfft(body, size), size)[:len(x)+len(body)-1]


def modes(rows, length):
    """Damped partials: (frequency, strength, decay in seconds)."""
    t = clock(length)
    out = np.zeros(len(t))
    for freq, gain, decay in rows:
        if 20 < freq < 15000:
            out += gain*np.sin(TAU*freq*t)*np.exp(-t/decay)
    return out


def tap(ms, rng, grit=.25):
    """What strikes it. The shorter the contact, the brighter the ring."""
    n = max(3, round(ms*RATE/1000))
    pulse = np.sin(np.pi*(np.arange(n)+.5)/n)**2
    return pulse/pulse.sum()+grit*rng.normal(size=n)*pulse/pulse.sum()/np.sqrt(n)*3


def struck(rows, length, ms, rng, grit=.25):
    return through(tap(ms, rng, grit), modes(rows, length))


def weight(f):
    """How loud a frequency seems, softened so that the low end keeps its body."""
    f = np.asarray(f, float)
    a = 12194.**2*f**4/((f*f+20.6**2)*np.sqrt((f*f+107.7**2)*(f*f+737.9**2))*(f*f+12194.**2))
    return (1.26*a)**.55


def loudness(x):
    y = shaped(x, weight)
    n = round(.045*RATE)
    if len(y) <= n:
        return max(np.sqrt(np.sum(y*y)/n), 1e-9)
    total = np.concatenate(([0.], np.cumsum(y*y)))
    return max(np.sqrt(np.max(total[n:]-total[:-n])/n), 1e-9)


def even(x):
    """The same sound at one loudness, so that layers can be weighed."""
    return x/loudness(x)


class Take:
    """One recording. Each layer is added at a time and a loudness, with how
    much of it is close (`near`) and how much of it fills the room (`air`)."""
    def __init__(self, length, wrap=False):
        self.close, self.far, self.wrap = np.zeros(round(length*RATE)), np.zeros(round(length*RATE)), wrap

    def add(self, sound, at=0., level=1., air=1., near=1.):
        s = even(sound)*level
        start = round(at*RATE)
        n = len(self.close)
        if self.wrap:
            spot = (start+np.arange(len(s))) % n
            np.add.at(self.close, spot, near*s)
            np.add.at(self.far, spot, air*s)
        elif start < n:
            s = s[:n-start]
            self.close[start:start+len(s)] += near*s
            self.far[start:start+len(s)] += air*s
        return self


# ---- rooms ------------------------------------------------------------------
ROOMS = {
    # seconds to fade, how high it stays bright, first walls in ms, how much of it is heard
    "thorn": (1.75, 2300, (19, 31, 47, 68, 83), .52),      # a nave, stone and very tall
    "vesper": (.62, 3100, (6, 11, 17, 23, 34), .34),       # a parlour with heavy curtains
    "seam": (.42, 2600, (5, 9, 14, 22), .26),              # a brick stairwell
    "murmur": (1.15, 1900, (57, 96, 143, 171, 229), .40),  # bare trees, far apart
}


@lru_cache(None)
def room(theme):
    fade, bright, walls, _ = ROOMS[theme]
    rng = dice("room/"+theme)
    t = clock(fade*1.1)
    out = np.zeros(len(t))
    for low, high, share, sustain in ((170, 460, .50, 1.05), (460, 1500, .80, 1.), (1500, bright*1.7, .46, .55)):
        out += share*hiss(len(t), low, high, rng)*np.exp(-6.9*t/(fade*sustain))
    build = .012 if theme != "murmur" else .06
    out *= (1-np.exp(-t/build))
    out /= np.sqrt(np.sum(out*out))
    for i, ms in enumerate(walls):
        echo = shaped(np.concatenate((np.zeros(round(ms*RATE/1000)), [1.], np.zeros(256))), band(190, bright, 1))
        echo *= (.30 if theme != "murmur" else .17)*(-1)**i/(1+.45*i)/max(np.sqrt(np.sum(echo*echo)), 1e-9)
        out[:len(echo)] += echo[:len(out)]
    return out


def placed(take, theme, length, wet=1.):
    """The sound in its room, and no longer than `length`."""
    out = np.zeros(round(length*RATE))
    for part, gain in ((take.close, 1.), (through(take.far, room(theme), take.wrap), ROOMS[theme][3]*wet)):
        n = min(len(out), len(part))
        out[:n] += gain*part[:n]
    return out


def finished(x, loud, peak, fade=.18, soft=8200):
    """Level, headroom and a clean start and end."""
    x = shaped(x, lambda f: 1/np.sqrt(1+(34/f)**6)/np.sqrt(1+(f/soft)**4))
    x = x*(loud/loudness(x))
    x = peak*np.tanh(x/peak)
    t = np.arange(len(x))/RATE
    x *= np.minimum(1, t/.0016)*np.sin(.5*np.pi*np.clip((t[-1]-t)/min(fade, .5*t[-1]), 0, 1))**2
    out = np.rint(np.clip(x, -1, 1)*32767).astype("<i2")
    out[0] = out[-1] = 0
    return out


# ---- iron, bells and glass ---------------------------------------------------
def bell(note, length, size, rng, clapper=1.1):
    """A cast bell: hum, prime, tierce, quint, nominal and what is above.
    No bell is quite round, so every partial is a pair that beats."""
    rows = []
    for ratio, gain, decay in ((.5, .62, 1.), (1, .5, .66), (1.183, .66, .58), (1.506, .30, .36), (2., .85, .46), (2.514, .26, .27),
                               (2.662, .24, .25), (3.011, .34, .21), (4.166, .24, .13), (5.433, .14, .09), (6.796, .09, .065), (8.215, .05, .045)):
        freq, split = hz(note)*ratio, rng.uniform(.18, .75)
        rows += [(freq-split, .56*gain, decay*size), (freq+split, .44*gain, decay*size*.92)]
    return struck(rows, length, clapper, rng, .35)


def iron(note, length, rng, ring=1., ms=.35):
    """A forged latch, a bar or a hinge plate."""
    base = hz(note)
    rows = [(base*r*rng.uniform(.985, 1.015), g, d*ring) for r, g, d in (
        (1, .9, .075), (1.47, .8, .058), (2.09, .62, .046), (2.83, .7, .037), (3.61, .42, .028), (4.67, .36, .021), (6.02, .24, .014), (7.71, .13, .009))]
    return struck(rows, length, ms, rng, .5)


def thud(freq, decay, rng, dirt=.5):
    """Something heavy. The pitch drops as it gives."""
    t = clock(7*decay)
    phase = TAU*freq*(t+.9*.016*(1-np.exp(-t/.016)))
    body = np.sin(phase)*np.exp(-t/decay)+.35*np.sin(2.03*phase)*np.exp(-t/(.5*decay))
    return body*(1-np.exp(-t/.0012))+dirt*hiss(len(t), 90, 700, rng)*np.exp(-t/(.22*decay))*.35


def chain(links, length, rng, note=92, tight=1.):
    """Links that fall on each other, in clusters."""
    out = np.zeros(round((length+.12)*RATE))
    at = 0.
    for _ in range(links):
        at += rng.exponential(length/links*tight) if rng.random() < .62 else rng.uniform(.004, .016)
        if at > length:
            break
        base = hz(note+rng.uniform(-9, 9))
        link = struck([(base*r, g, d*rng.uniform(.6, 1.4)) for r, g, d in ((1, 1, .016), (1.43, .8, .013), (2.17, .7, .010), (2.94, .35, .007))],
                      .09, .22, rng, .5)
        start = round(at*RATE)
        n = min(len(out)-start, len(link))
        out[start:start+n] += link[:n]*rng.uniform(.25, 1)**1.6
    return out


def creak(length, rates, rows, rng, jitter=.16):
    """Two surfaces that stick and slip: each slip knocks on what they are
    part of. `rates` is slips a second over the length."""
    n = round(length*RATE)
    t = np.arange(n)/RATE
    rate = np.interp(t/length, np.linspace(0, 1, len(rates)), rates)
    pushes, at = np.zeros(n), 0.
    force = wander(n, 9, rng)
    while at < n-1:
        i = int(at)
        pushes[i] += (.35+.65*force[i])*rng.uniform(.55, 1)
        at += RATE/rate[i]*max(.3, 1+jitter*rng.normal())
    out = through(pushes, modes(rows, .16))
    return out[:n+round(.1*RATE)]


HINGE = ((187, .9, .030), (311, .8, .026), (538, .9, .021), (862, .75, .016), (1390, .5, .011), (2210, .25, .007), (3480, .10, .004))
BOUGH = ((92, 1., .050), (148, .9, .040), (263, .8, .028), (447, .6, .019), (790, .35, .012), (1330, .14, .007))
LEATHER = ((168, .8, .018), (402, .9, .013), (731, .7, .009), (1240, .5, .006), (2050, .3, .004))


# ---- air, wings and cloth -----------------------------------------------------
def gust(length, low, high, rng, shape=2., grain=11):
    """Air pushed past something."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    return hiss(n, low, high, rng)*np.sin(np.pi*u**.8)**shape*(.62+.38*wander(n, grain/length if length < 1 else grain, rng))


def feather(length, rng):
    """A vane drawn past: many barbs, each a very small sound."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    barbs = np.abs(shaped(rng.normal(size=n), band(120, 640)))
    barbs /= barbs.max()
    return hiss(n, 640, 4300, rng, 1)*barbs*np.sin(np.pi*u**.7)**2


def wings(beats, rng, size=1., rustle=.30):
    """Beats of (time, strength). A downstroke is a thump of air with the
    feathers in it. Going up, only the feathers are heard."""
    last = max(at for at, _ in beats)+.36*size
    out = np.zeros(round(last*RATE))
    for at, strength in beats:
        n = round(.120*size*RATE)
        u = np.linspace(0, 1, n)
        press = np.clip(u/.24, 0, 1)**1.5*np.exp(-4.6*np.maximum(0, u-.24))*(1-u**6)
        down = hiss(n, 74/size, 520/size, rng)*press
        down += rustle*hiss(n, 850, 3900, rng, 1)*np.clip(u/.34, 0, 1)**2*np.exp(-7*np.maximum(0, u-.34))*(.35+.65*wander(n, 150, rng))
        m = round(.080*size*RATE)
        up = .20*hiss(m, 260/size, 1900, rng, 1)*np.sin(np.pi*np.linspace(0, 1, m))**2.4
        for sound, start in ((down, at), (up, at+.118*size)):
            i = round(start*RATE)
            k = min(len(out)-i, len(sound))
            out[i:i+k] += strength*sound[:k]
    return out


def flutter(length, rate, rng, low=210, high=1900, size=1.):
    """Dry, thin wings, too quick to count."""
    n = round(length*RATE)
    t = np.arange(n)/RATE
    speed = rate*(1+.10*np.sin(TAU*3.1*t)+.10*(wander(n, 7, rng)-.5))
    phase = np.cumsum(speed)/RATE
    beat = np.sin(np.pi*(phase % 1)**.6)**5
    return (hiss(n, low, high, rng, 1)*beat+.5*size*hiss(n, 60, 260, rng)*beat)*np.sin(np.pi*np.linspace(0, 1, n)**.7)**1.2


def cloth(length, rng, low=150, high=1500, folds=9):
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    return hiss(n, low, high, rng, 1)*wander(n, folds/length, rng)**2.2*np.sin(np.pi*u**.6)


def paper(length, rng, grains=120, low=750, high=4700):
    """Fibres that give one by one, over the sheet they are in."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    ticks = np.zeros(n)
    for at in rng.uniform(0, 1, max(3, round(grains*length*3))):
        ticks[min(n-1, int(at*n))] += rng.lognormal(-1.1, .85)*np.sin(np.pi*at**.7)*rng.choice((-1, 1))
    crackle = shaped(through(ticks, modes(((1150, .7, .0022), (2300, 1, .0015), (3900, .6, .0009)), .02))[:n], band(low, high))
    sheet = hiss(n, 420, 2300, rng, 1)*wander(n, 16/length, rng)**2*np.sin(np.pi*u)**1.3
    return crackle/max(np.std(crackle), 1e-9)+.34*sheet


def breath(length, vowel, rng, shape=2.):
    """Air through a throat without a voice."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    air = hiss(n, 130, 5200, rng, 1)*np.sin(np.pi*u**.75)**shape*(.8+.2*wander(n, 21, rng))
    return throat(air, vowel)[:n]


# ---- throats ------------------------------------------------------------------
def throat(x, vowel):
    """Resonances of (frequency, width, strength)."""
    return through(x, sum(modes(((f, g, 1/(np.pi*w)),), .06) for f, w, g in vowel))


AH = ((610, 90, 1.), (1030, 110, .62), (2450, 170, .22), (3300, 260, .10))
OO = ((290, 70, 1.), (720, 90, .34), (2250, 190, .07))
DEEP = ((118, 46, .9), (264, 62, 1.), (570, 96, .75), (1080, 170, .40), (2050, 300, .15))
BEAK = ((720, 170, .55), (1240, 210, 1.), (1980, 290, .72), (3050, 430, .30))


def pulses(freq, rng, jitter=.02, shimmer=.25, open_=.22, double=0.):
    """A voice before the mouth: one push of air for every turn of `freq`."""
    n = len(freq)
    rough = freq*(1+jitter*(2*wander(n, 60, rng)-1))
    phase = np.cumsum(rough)/RATE
    turn = phase.astype(int)
    strength = rng.uniform(1-shimmer, 1, turn.max()+2)
    if double:
        strength[1::2] *= 1-double
    p = phase-turn
    push = np.where(p < open_, np.sin(np.pi*p/open_)**2*np.exp(-2.2*p/open_), 0.)
    return (push-.06)*strength[turn]


def caw(length, notes, rng, size=1., rattle=.55, noise=.35):
    """A raven or a crow. The syrinx breaks up as it is pushed, so half its
    turns fall short, and the call rattles."""
    n = round(length*RATE)
    t = np.arange(n)/RATE
    u = t/length
    freq = np.interp(u, np.linspace(0, 1, len(notes)), notes)/size
    voice = pulses(freq, rng, .05, .5, .30, .45)
    roll = .5+.5*np.sin(TAU*np.cumsum(np.interp(u, (0, .5, 1), (64, 52, 41)))/RATE/size**.3+.8*wander(n, 30, rng))
    air = hiss(n, 500, 4200, rng, 1)*(.35+.65*(voice > .1))
    x = (voice/max(np.std(voice), 1e-9)+noise*air)*(1-rattle+rattle*roll**1.5)
    x *= np.clip(t/.022, 0, 1)**1.5*np.clip((length-t)/(.24*length), 0, 1)**1.2*(1-.25*u)
    return np.tanh(.9*even(throat(x, tuple((f/size**.8, w, g) for f, w, g in BEAK))))


def tok(note, rng, decay=.030):
    """The other thing a raven says: a knock on a hollow bell."""
    t = clock(8*decay)
    f = hz(note)
    phase = TAU*f*(t+.020*.14*(1-np.exp(-t/.020)))
    ring = np.sin(phase)*np.exp(-t/decay)+.38*np.sin(2.76*phase)*np.exp(-t/(.35*decay))+.2*np.sin(.5*phase)*np.exp(-t/(1.2*decay))
    return ring*(1-np.exp(-t/.0014))+.05*hiss(len(t), 900, 3000, rng)*np.exp(-t/.004)


def growl(length, notes, rng, wet=.3, vowel=DEEP):
    """Something large, close, that breathes through a wet throat."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    freq = np.interp(u, np.linspace(0, 1, len(notes)), notes)
    voice = pulses(freq, rng, .10, .55, .20, .35)
    voice /= max(np.std(voice), 1e-9)
    air = hiss(n, 180, 3600, rng, 1)*(.35+.65*np.clip(voice, 0, 1.5))
    x = (voice+.42*air)*np.sin(np.pi*u**.7)**1.1*(.72+.28*wander(n, 13, rng))
    out = np.tanh(1.1*even(throat(x, vowel)))
    if wet:
        # Small bubbles where the lips part.
        for at in np.sort(rng.uniform(.03, .9, round(9*length))):
            pop = drip(rng.uniform(330, 900), rng.uniform(.004, .010), rng, 0)
            i = round(at*length*RATE)
            k = min(len(out)-i, len(pop))
            out[i:i+k] += wet*rng.uniform(.3, 1)*pop[:k]
    return out


def choir(notes, length, vowel, rng, singers=4, vibrato=17):
    """Several people on each note, none of them quite together."""
    t = clock(length)
    out = np.zeros(len(t))
    for note in notes:
        for _ in range(singers):
            cents = rng.normal(0, 6)+vibrato*np.sin(TAU*rng.uniform(4.3, 5.7)*t+rng.uniform(0, TAU))*np.clip(t/.5, 0, 1)
            freq = hz(note)*2**(cents/1200)
            phase = TAU*np.cumsum(freq)/RATE+rng.uniform(0, TAU)
            base = float(hz(note))
            for k in range(1, max(2, int(3600/base))):
                f = k*base
                gain = sum(g/(1+((f-c)/(1.1*w))**2) for c, w, g in vowel)+.012
                out += gain/k**.55*np.sin(k*phase)
    return out+.05*hiss(len(t), 600, 3200, rng)*np.std(out)


# ---- reeds, pipes and tines -----------------------------------------------------
def organ(notes, length, rng, bright=.5):
    """Flue pipes at three pitches. The upper partials speak first."""
    t = clock(length)
    out = np.zeros(len(t))
    for note in notes:
        for shift, gain in ((-12, .62), (0, 1.), (12, .34*bright+.1), (19, .20*bright)):
            f = float(hz(note+shift))*2**(rng.normal(0, 2.2)/1200)
            phase = TAU*f*t+rng.uniform(0, TAU)+.010*np.sin(TAU*4.9*t+rng.uniform(0, 6))
            for k, share in enumerate((1, .46, .34, .15, .13, .06, .05, .03), 1):
                if k*f < 5200:
                    out += gain*share*(1 if k == 1 else .35+.65*bright)*np.sin(k*phase)*(1-np.exp(-t/(.085/k**.7)))
            pipe = shaped(rng.normal(size=len(t)), lambda q, f=f: 1/(1+((q-2*f)/(.05*f+18))**2))
            out += gain*.045*pipe/max(np.std(pipe), 1e-9)*(.3+1.7*np.exp(-t/.05))
    return out


def reeds(notes, length, rng, sour=1.3):
    """A harmonium: two brass reeds for each key, a little apart."""
    t = clock(length)
    out = np.zeros(len(t))
    for note in notes:
        for shift, gain, off in ((0, 1, 0), (0, .8, sour), (-12, .55, -.4)):
            f = float(hz(note+shift))+off
            phase = TAU*f*t+rng.uniform(0, TAU)
            for k in range(1, min(16, int(3400/f))):
                out += gain/k**.95*np.sin(k*phase+.3*k)*(1-np.exp(-t/(.10+.02*k)))
    wind = .88+.12*np.sin(TAU*2.1*t+rng.uniform(0, 6))
    return shaped(out*wind, lambda f: (1+1.2/(1+((f-480)/190)**2)+.8/(1+((f-1150)/300)**2))/np.sqrt(1+(f/1900)**4))


BOX = ((206, .5, .030), (418, .5, .022), (771, .4, .014), (1310, .2, .008))


def tine(note, length, rng, decay=.42, old=16):
    """One steel tooth of a musical box, with its worn neighbour."""
    f = float(hz(note))
    rows = []
    for g, cents in ((1, 0), (.42, -old)):
        q = f*2**(cents/1200)
        rows += [(q, g, decay), (2*q, .05*g, .4*decay), (6.27*q, .13*g, .15*decay), (17.5*q, .04*g, .03)]
    ring = struck(rows, length, .7, rng, .15)
    ring /= np.max(np.abs(ring))
    case = struck(BOX, .14, .5, rng, .6)
    out = ring.copy()
    out[:len(case)] += .30*case/np.max(np.abs(case))
    return out


def string(note, length, rng, decay=.5, pick=.13):
    """A wound string."""
    t = clock(length)
    f = float(hz(note))
    out = np.zeros(len(t))
    for k in range(1, min(40, int(5200/f))):
        q = k*f*np.sqrt(1+.00018*k*k)
        out += np.sin(np.pi*k*pick)/k**.8*np.sin(TAU*q*(t+.004*.03*(1-np.exp(-t/.03))))*np.exp(-t/(decay/(1+.10*k)))
    return out*(1-np.exp(-t/.0011))


def pushed(x, drive):
    """Into a small amplifier that is far too loud for its box."""
    n, size = len(x), size_for(len(x))
    spectrum = np.fft.rfft(x/np.max(np.abs(x)), size)
    # Four times the rate, so that what breaks off does not fold back down.
    wide = np.zeros(2*size+1, complex)
    wide[:len(spectrum)] = spectrum
    y = np.tanh(drive*4*np.fft.irfft(wide, 4*size)+.18)
    out = np.fft.irfft(np.fft.rfft(y)[:size//2+1], size)[:n]/4
    return shaped(out-out.mean(), lambda q: band(74, 3000)(q)*(1+.9/(1+((q-860)/340)**2))*(1-.35/(1+((q-430)/160)**2)))


def riff(notes, length, rng, decay=.5, drive=5., strum=.007):
    """A chord goes through the amplifier as one, and grinds."""
    out = np.zeros(round(length*RATE))
    for i, note in enumerate(notes):
        s = string(note, length-i*strum, rng, decay)
        out[len(out)-len(s):] += s
    return pushed(out, drive)


BODY = ((105, 40, .7), (196, 60, 1.), (415, 130, .8), (930, 260, .5), (2100, 600, .16))


def bowed(path, length, rng, players=3, press=.5):
    """Low strings. `path` holds the notes the hand slides through."""
    t = clock(length)
    u = t/length
    out = np.zeros(len(t))
    for _ in range(players):
        note = np.interp(u, np.linspace(0, 1, len(path)), path)+rng.normal(0, .06)
        note = note+.16*np.sin(TAU*rng.uniform(4.4, 5.4)*t+rng.uniform(0, 6))*np.clip(t/.8, 0, 1)*(1-press)
        f = hz(note)
        phase = TAU*np.cumsum(f)/RATE+rng.uniform(0, TAU)
        for k in range(1, min(26, int(3600/f.max()))):
            out += np.sin(k*phase)/k*sum(g/(1+((k*f.mean()-c)/w)**2) for c, w, g in BODY)
    scrape = hiss(len(t), 700, 3400, rng, 1)*(.5+.5*wander(len(t), 24, rng))
    return out+.05*press*np.std(out)*scrape


def glass(notes, length, rng):
    """Wet fingers on the rims of glasses that were never tuned."""
    n = round(length*RATE)
    t = np.arange(n)/RATE
    out = np.zeros(n)
    for note in notes:
        f = float(hz(note))
        rub = shaped(rng.normal(size=n), lambda q, f=f: 1/(1+((q-f)/9)**2)+.25/(1+((q-2.72*f)/26)**2))
        tone = sum(np.sin(TAU*f*2**(c/1200)*t+rng.uniform(0, TAU)+.35*np.sin(TAU*rng.uniform(2.6, 4.2)*t)) for c in (-6, 5))
        out += (even(rub)+.45*even(tone))*(.12+wander(n, 2.3, rng)**1.6)
    return out


# ---- fire, wax and water ----------------------------------------------------------
def ignite(length, rng):
    """A wick catches: a soft push of air that sinks, and a few sparks."""
    n = round(length*RATE)
    t = np.arange(n)/RATE
    out = np.zeros(n)
    for low, high, at, decay, gain in ((500, 1900, .000, .045, .55), (240, 900, .018, .10, 1.), (90, 380, .035, .16, 1.)):
        s = np.maximum(t-at, 0)
        out += gain*hiss(n, low, high, rng)*(1-np.exp(-s/.014))*np.exp(-s/decay)
    for _ in range(5):
        i = round(rng.uniform(.02, .75*length)*RATE)
        spark = struck(((1900, 1, .002), (3300, .7, .0014)), .012, .12, rng, 1.)
        k = min(n-i, len(spark))
        out[i:i+k] += rng.uniform(.6, 2.2)*spark[:k]/np.max(np.abs(spark))
    return out*(.75+.25*wander(n, 19, rng))


def snuff(rng):
    """The cup comes down, the flame goes, and the wick smokes."""
    n = round(.42*RATE)
    t = np.arange(n)/RATE
    out = np.zeros(n)
    cup = struck(((1180, .8, .10), (1912, 1, .075), (3120, .6, .045), (4390, .3, .024)), .40, .5, rng, .3)
    out[:min(n, len(cup))] += .8*even(cup)[:n]
    s = np.maximum(t-.022, 0)
    return out+.62*even(hiss(n, 900, 3900, rng, 1)*(1-np.exp(-s/.005))*np.exp(-s/.055)*(t > .022)+.18*hiss(n, 200, 900, rng)*np.exp(-t/.09))


def crack(count, length, rng, low=420, high=2600):
    """Something brittle that goes in several places."""
    out = np.zeros(round((length+.05)*RATE))
    for at in np.sort(rng.uniform(0, 1, count)**1.7*length):
        base = rng.uniform(low, high)
        bit = struck(((base, 1, .0055), (1.63*base, .8, .004), (2.7*base, .5, .0025)), .04, .16, rng, .8)
        i = round(at*RATE)
        k = min(len(out)-i, len(bit))
        out[i:i+k] += rng.uniform(.3, 1)*bit[:k]/np.max(np.abs(bit))
    return out


def drip(freq, decay, rng, tail=1):
    """A bubble closes, and its note climbs as it shrinks."""
    t = clock(9*decay+.01)
    out = np.sin(TAU*freq*(t+3.4*t*t))*np.exp(-t/decay)*(1-np.exp(-t/.0010))
    if tail:
        i = round(.031*RATE)
        t2 = t[:max(0, len(t)-i)]
        out[i:i+len(t2)] += .34*np.sin(TAU*1.62*freq*(t2+4.5*t2*t2))*np.exp(-t2/(.55*decay))
    return out


def lids(rng, wet=1.):
    """A large eye shuts and opens."""
    out = np.zeros(round(.24*RATE))
    for at, f, d, g in ((0, 410, .012, 1.), (.014, 690, .007, .5), (.075, 540, .008, .55), (.092, 880, .006, .45), (.108, 1240, .004, .25)):
        pop = drip(f*rng.uniform(.94, 1.06), d, rng, 0)
        i = round(at*RATE)
        k = min(len(out)-i, len(pop))
        out[i:i+k] += g*pop[:k]
    n = round(.13*RATE)
    out[:n] += .10*wet*hiss(n, 700, 3300, rng, 1)*np.sin(np.pi*np.linspace(0, 1, n))**2*wander(n, 90, rng)
    return out


# ---- the jacket --------------------------------------------------------------------
TOOTH = ((236, .50, .0100), (540, .45, .0060), (1510, .75, .0034), (2480, 1., .0026), (3720, .72, .0018), (5300, .34, .0012))


def teeth(length, rates, rng, slider=.12):
    """A brass zip. Each tooth is a sound, and together they are a note that
    follows the hand."""
    n = round(length*RATE)
    u = np.linspace(0, 1, n)
    rate = np.interp(u, np.linspace(0, 1, len(rates)), rates)
    place = np.cumsum(rate)/RATE
    hits = np.flatnonzero(np.diff(place.astype(int)))
    train = np.zeros(n)
    train[hits] = rng.uniform(.62, 1, len(hits))*np.where(np.arange(len(hits)) % 2, .72, 1.)
    speed = rate/max(rates)
    train *= .35+.65*speed
    out = through(train, modes(TOOTH, .05))[:n]
    out /= max(np.std(out), 1e-9)
    return (out+slider*hiss(n, 1400, 5200, rng, 1)*speed)*np.minimum(1, np.minimum(u, 1-u)*length/.012)


def stud(rng, note=86, gap=.013):
    """A press stud: it gives, then it holds."""
    out = np.zeros(round(.16*RATE))
    base = float(hz(note))
    for at, g, f in ((0, .45, 1.22), (gap, 1., 1.)):
        click = struck(((base*f, 1, .0085), (1.58*base*f, .8, .006), (2.41*base*f, .55, .004), (3.4*base*f, .28, .0026)), .06, .2, rng, .6)
        i = round(at*RATE)
        out[i:i+len(click)] += (g*click/np.max(np.abs(click)))[:len(out)-i]
    body = thud(172, .020, rng, .6)
    i = round(gap*RATE)
    k = min(len(out)-i, len(body))
    out[i:i+k] += .85*body[:k]
    return out


def blade(length, rng, note=93, rise=5):
    """A long edge drawn off a stone."""
    n = round(length*RATE)
    t = np.arange(n)/RATE
    u = t/length
    out = np.zeros(n)
    for r, g in ((1, 1), (1.33, .7), (1.78, .8), (2.41, .5), (3.07, .3)):
        f = float(hz(note))*r*2**(rise*np.minimum(1, 1.6*u)/12)
        out += g*np.sin(TAU*np.cumsum(f)/RATE+rng.uniform(0, 6))*(.45+.55*wander(n, 55, rng))
    scrape = hiss(n, 1700, 5600, rng, 1)
    return out*(np.clip(u/.22, 0, 1)**2)*np.exp(-np.maximum(0, t-.22*length)/(.30*length))+.75*scrape*np.sin(np.pi*np.clip(u/.36, 0, 1))**2


def rumble(length, rng, low=38, high=130):
    n = round(length*RATE)
    return hiss(n, low, high, rng, 3)*np.sin(np.pi*np.linspace(0, 1, n)**.8)**1.4


def drone(notes, length, rng, dark=420):
    """Many low strings that do not agree."""
    t = clock(length)
    out = np.zeros(len(t))
    for note in notes:
        for cents in (-9, -2, 5, 11):
            f = float(hz(note))*2**((cents+rng.normal(0, 1))/1200)
            phase = TAU*f*t+rng.uniform(0, TAU)
            for k in range(1, min(14, int(1800/f)+2)):
                out += np.sin(k*phase)/k
    return shaped(out, lambda f: 1/np.sqrt(1+(f/dark)**4))


# ---- the cues ---------------------------------------------------------------------
# Steps of the eight `select` sounds, in semitones.
STEPS = {
    "thorn": (0, 1, 3, 5, 7, 8, 10, 12),
    "vesper": (0, 2, 3, 5, 7, 8, 11, 12),
    "seam": (0, 1, 3, 5, 6, 7, 10, 12),
    "murmur": (0, 1, 3, 5, 6, 8, 10, 12),
}
# What every one of these themes needs, and what only one of them has.
SHARED = ("focus", "select", "open", "close", "on", "off", "apply", "reset", "snap", "send", "travel", "arrive", "needle")
CUES = {"thorn": SHARED, "vesper": SHARED+("hush", "wake"), "seam": SHARED+("unleash",), "murmur": SHARED+("land", "blink")}
# How loud each is (as `loudness` hears it), and where it starts to give way.
LEVELS = {
    "focus": (.0052, .042), "select": (.0145, .080), "open": (.0195, .096), "close": (.0195, .096), "on": (.0165, .080), "off": (.0165, .080),
    "apply": (.0250, .099), "reset": (.0165, .088), "snap": (.0185, .098), "send": (.0185, .092), "travel": (.0200, .098), "needle": (.0235, .099),
    "arrive": (.0245, .099), "hush": (.0190, .092), "wake": (.0195, .092), "unleash": (.0245, .099), "land": (.0300, .099), "blink": (.0165, .086),
    "click": (.0420, .205), "message": (.0560, .225),
}
OWN = {
    "thorn_select": (.0130, .080), "thorn_travel": (.0225, .099), "vesper_needle": (.0125, .075), "vesper_apply": (.0270, .099),
    "vesper_message": (.0610, .225), "seam_needle": (.0115, .075), "murmur_needle": (.0300, .099), "murmur_send": (.0215, .099), "murmur_apply": (.0225, .099),
}


def thorn(key, step, rng):
    """A nave with something nailed up in it: iron, candles, pipes, one bell."""
    if key == "click":
        t = Take(.21).add(iron(72, .12, rng, .55, .2), 0, 1., .35).add(iron(86, .07, rng, .4, .14), .009, .42, .3).add(thud(118, .016, rng), .001, .75, .2)
        return t, .21, .5
    if key == "message":
        t = Take(1.35).add(bell(69, 1.2, .40, rng, 1.3), .004, 1.).add(bell(65, 1.1, .46, rng, 1.3), .185, 1.1).add(breath(.5, OO, rng), .03, .16)
        return t, 1.35, .8
    if key == "focus":
        t = Take(.20).add(iron(91, .10, rng, .45, .2), 0, 1., .5).add(thud(196, .010, rng), 0, .3, .3).add(crack(4, .07, rng, 1500, 3400), .02, .34, .4)
        return t, .24, .8
    if key == "select":
        note = 62+STEPS["thorn"][step]
        t = Take(.80).add(iron(74, .22, rng, .7), 0, .60, .4).add(thud(92, .030, rng), .004, .34, .2).add(bell(note, .78, .32, rng), .006, 1.)
        return t, .80, .8
    if key == "open":
        t = Take(1.35).add(iron(66, .30, rng, 1.), 0, .72).add(creak(.62, (17, 44, 63, 38, 20), HINGE, rng), .06, .90, .8)
        t.add(organ((38, 45, 51), 1.2, rng, .45)*swell(clock(1.2), .55, .1, .55), .12, .55)
        return t, 1.35, .9
    if key == "close":
        t = Take(1.05).add(creak(.16, (30, 58, 74), HINGE, rng), 0, .42, .5).add(thud(62, .09, rng, .8), .17, .72, .5).add(iron(50, .5, rng, 1.5, .9), .17, 1.)
        t.add(iron(69, .2, rng, .8), .215, .52).add(chain(9, .30, rng, 90), .23, .26, .7)
        return t, 1.05, 1.
    if key == "on":
        t = Take(1.0).add(ignite(.55, rng), 0, .95, .35).add(bell(69, .9, .30, rng, 1.6), .10, .45)
        t.add(choir((57, 64), .85, OO, rng, 3)*swell(clock(.85), .34, .06, .45), .12, .40, 1.3, .6)
        return t, 1.0, .8
    if key == "off":
        t = Take(.95).add(snuff(rng), 0, .9, .4).add(bell(63, .8, .30, rng, 1.8), .05, .42).add(bell(62, .8, .34, rng, 1.8), .17, .5)
        return t, .95, .8
    if key == "apply":
        t = Take(1.75)
        for i in range(6):
            t.add(iron(83-2*i, .09, rng, .5, .2), .016*i, .34+.05*i, .4)
        t.add(thud(66, .08, rng, .7), .105, .62, .4).add(iron(57, .4, rng, 1.2, .6), .105, .85)
        t.add(organ((38, 45, 50, 53, 56), 1.55, rng, .9)*swell(clock(1.55), .16, .35, .95), .10, 1., .8)
        return t, 1.75, 1.
    if key == "reset":
        t = Take(1.15).add(chain(26, .50, rng, 88), 0, .80, .6).add(iron(62, .25, rng, 1.), .52, .70).add(thud(64, .07, rng), .52, .55, .5)
        t.add(breath(.55, OO, rng), .46, .35, 1.4, .5)
        return t, 1.15, .8
    if key == "snap":
        t = Take(.62).add(iron(80, .16, rng, .6, .16), 0, .80, .4).add(iron(67, .32, rng, 1.1, .3), .019, 1.).add(thud(80, .036, rng), .019, .42, .3)
        return t, .62, .7
    if key == "send":
        t = Take(1.3).add(breath(.78, AH, rng, 1.4), 0, .8, .7).add(gust(.7, 160, 1000, rng), 0, .40, .5)
        t.add(bell(74, 1., .32, rng, 1.8), .22, .46, 1.4, .7).add(choir((62, 63), .95, AH, rng, 3)*swell(clock(.95), .25, .1, .55), .06, .34, 1.6, .4)
        return t, 1.3, 1.
    if key == "travel":
        # The film has run out. Everything breathes out, and the hour strikes.
        t = Take(2.6).add(bell(50, 2.5, .95, rng, 1.2), .10, 1.1).add(iron(62, .3, rng, 1., .5), .10, .24)
        t.add(choir((50, 57, 62, 65), 2., OO, rng, 3)*swell(clock(2.), .20, .45, 1.3), .10, .50, 1.4, .5).add(breath(.9, OO, rng), 0, .30)
        return t, 2.6, 1.
    if key == "needle":
        # A clockwork is wound by hand, held, and let go.
        t = Take(1.65)
        at, gap = 0., .105
        while at < .74:
            t.add(iron(77+rng.uniform(-1, 1), .08, rng, .45, .2), at, .46, .5).add(iron(64, .10, rng, .5, .3), at+.012, .36, .4)
            at, gap = at+gap, max(.026, gap*.855)
        t.add(creak(.74, (9, 24, 58, 91), HINGE, rng), 0, .38, .6)
        t.add(iron(59, .4, rng, 1.3, .4), .80, 1.).add(thud(62, .08, rng, .7), .80, .55, .5)
        t.add(choir((50, 51, 57), 1.1, AH, rng, 3)*swell(clock(1.1), .40, .05, .6), .50, .46, 1.4, .5)
        return t, 1.65, .9
    # arrive: chains run out, the lanterns drop into them one by one, the bell
    # strikes over the pipes, and at 1.15 seconds the eye opens.
    t = Take(4.0).add(chain(46, .95, rng, 86), 0, .50, .7)
    for i, at in enumerate((.40, .54, .68, .82, .96, 1.10)):
        t.add(iron(56-(2*i)%5, .45, rng, 1.1, .7), at, .62-.05*i, .9).add(thud(74-3*i, .05, rng, .6), at, .30, .4)
    t.add(bell(38, 3.8, 1.45, rng, 1.2), .10, 1.05).add(bell(50, 3., .8, rng, 1.), .10, .46)
    t.add(organ((38, 45, 50, 51, 56, 62), 3.2, rng, .85)*swell(clock(3.2), 1.0, .35, 1.7), .30, .95, .8).add(organ((26,), 3., rng, .3)*swell(clock(3.), 1., .3, 1.6), .30, .26, .3)
    t.add(choir((62, 63, 68), 2.6, AH, rng, 3)*swell(clock(2.6), .85, .1, 1.5), .45, .46, 1.5, .5)
    t.add(lids(rng), 1.13, .62, .6)
    return t, 4.0, 1.


def vesper(key, step, rng):
    """A house in mourning: a harmonium, a worn musical box, wax, and a moth."""
    if key == "click":
        t = Take(.21).add(struck(BOX, .10, .7, rng, .6), 0, 1., .3).add(tine(81, .18, rng, .045), .002, .55, .4).add(paper(.045, rng, 200), 0, .30, .2)
        return t, .21, .5
    if key == "message":
        t = Take(1.35).add(flutter(.30, 27, rng, 260, 2300), 0, .28, .4)
        for note, at, g in ((76, .004, .8), (72, .125, .85), (69, .262, 1.)):
            t.add(tine(note, 1.0, rng, .36), at, g)
        return t, 1.35, 1.
    if key == "focus":
        return Take(.17).add(flutter(.16, 41, rng), 0, 1., .4), .20, 1.
    if key == "select":
        note = 69+STEPS["vesper"][step]
        t = Take(.95).add(tine(note, .9, rng, .33), .003, 1.).add(tine(note-12, .8, rng, .22), .003, .28).add(paper(.07, rng, 160), 0, .22, .3)
        return t, .95, 1.
    if key == "open":
        t = Take(1.2).add(paper(.42, rng, 150), 0, .85, .4).add(crack(4, .03, rng), .01, .46, .4)
        t.add(reeds((45, 57, 60), 1.05, rng)*swell(clock(1.05), .30, .12, .55), .12, .74).add(chain(5, .18, rng, 96), .05, .18, .5)
        return t, 1.2, .9
    if key == "close":
        t = Take(.85).add(paper(.20, rng, 190), 0, .66, .4).add(thud(128, .028, rng, .8), .15, .55, .4).add(struck(BOX, .2, 1., rng, .5), .15, .85)
        t.add(tine(57, .65, rng, .30), .165, .60)
        return t, .85, .9
    if key == "on":
        t = Take(.95).add(ignite(.40, rng), 0, .85, .35).add(tine(76, .8, rng, .26), .06, .55).add(tine(81, .8, rng, .30), .165, .62)
        return t, .95, .9
    if key == "off":
        t = Take(.90).add(snuff(rng), 0, .85, .35).add(tine(72, .7, rng, .24), .05, .52).add(tine(71, .7, rng, .30), .165, .60)
        return t, .90, .9
    if key == "hush":
        # The harmonium is let down, the cup goes over the flame at .52, the
        # wings fold, and what is left is one low string of the box.
        n = clock(.62)
        t = Take(1.75).add(np.interp(n+.26*n*n, n, reeds((57, 60, 63), .62, rng))*swell(n, .05, .10, .47), 0, .62)
        t.add(snuff(rng), .505, 1., .5).add(flutter(.42, 23, rng, 150, 1200, 1.6), .60, .46, .5).add(cloth(.45, rng, 120, 900, 5), .66, .30, .4)
        t.add(tine(45, 1., rng, .55), .88, .85).add(tine(57, .9, rng, .40), .88, .26)
        return t, 1.75, 1.
    if key == "wake":
        t = Take(1.45).add(flutter(.55, 26, rng, 150, 1500, 1.5), 0, .60, .5).add(ignite(.50, rng), .29, .95, .4)
        t.add(reeds((45, 57, 60, 64), 1.05, rng)*swell(clock(1.05), .42, .08, .5), .30, .56)
        t.add(tine(69, .8, rng, .3), .42, .44).add(tine(76, .8, rng, .34), .56, .50)
        return t, 1.45, 1.
    if key == "apply":
        # The shriek. The real animal does it through its tongue.
        n = clock(.72)
        note = np.interp(n/.72, (0, .08, .35, .7, 1), (1500, 2350, 2050, 2260, 1480))
        cry = pulses(note/np.interp(n/.72, (0, 1), (9., 12.5)), rng, .06, .5, .30, .3)
        cry = through(cry, sum(modes(((f, g, 1/(np.pi*w)),), .05) for f, w, g in ((1180, 260, .5), (2140, 260, 1.), (2960, 380, .55))))[:len(n)]
        cry = even(cry)+.60*even(np.sin(TAU*np.cumsum(note)/RATE)*(.5+.5*np.sin(TAU*np.cumsum(np.interp(n/.72, (0, 1), (96, 61)))/RATE)))
        cry *= np.minimum(1, n/.018)*np.clip((.72-n)/.20, 0, 1)
        t = Take(2.1).add(cry, .02, 1., 1.1).add(growl(.95, (92, 71, 52), rng, 0), .03, .50, .6)
        t.add(wings([(.10*i+.006*i*i, 1.-.055*i) for i in range(11)], rng, .85, .55), .05, .80, .35)
        t.add(chain(24, 1.1, rng, 91), .08, .28, .6).add(reeds((44, 45, 51), 1.5, rng, 2.6)*swell(clock(1.5), .12, .2, 1.1), .10, .46)
        return t, 2.1, 1.
    if key == "reset":
        # The box runs down.
        t = Take(1.75)
        for note, at in ((76, 0), (72, .16), (71, .37), (68, .66), (69, 1.05)):
            t.add(tine(note, .7, rng, .26), at, .70)
        for at in np.cumsum(.030*1.085**np.arange(24)):
            t.add(struck(((2100, 1, .002), (3700, .5, .001)), .012, .12, rng, .6), min(at, 1.6), .15, .4)
        return t, 1.75, .9
    if key == "snap":
        # Warm wax under a cold seal.
        t = Take(.46).add(thud(136, .026, rng, .9), 0, .75, .4).add(drip(265, .012, rng, 0), .004, .36, .5).add(crack(8, .065, rng, 520, 2100), .018, .80, .5)
        t.add(paper(.09, rng, 150), .01, .36, .3)
        return t, .46, .8
    if key == "send":
        beats = [(.02+.118*i, 1.-.095*i) for i in range(8)]
        t = Take(1.35).add(wings(beats, rng, .82, .5), 0, 1., .35).add(paper(.34, rng, 90), .02, .42, .4).add(flutter(1., 25, rng, 240, 1700), .05, .22, .4)
        return t, 1.35, 1.
    if key == "travel":
        t = Take(2.3).add(bell(57, 2.2, .75, rng, 1.4), .06, 1.05).add(gust(1.5, 130, 900, rng), 0, .36, .6)
        t.add(wings([(.10, .7), (.29, .9), (.49, .6), (.70, .35)], rng, 1., .4), .1, .50, .3).add(reeds((45, 52), 1.6, rng)*swell(clock(1.6), .5, .1, .9), .2, .30)
        return t, 2.3, 1.1
    if key == "needle":
        t = Take(.72).add(flutter(.60, 29, rng, 190, 2200, 1.4), 0, 1., .4)
        n = clock(.13)
        chirp = np.sin(TAU*np.cumsum(np.interp(n/.13, (0, .4, 1), (1500, 2050, 1650)))/RATE)*(.5+.5*np.sin(TAU*83*n))*np.sin(np.pi*n/.13)**2
        t.add(chirp, .05, .36).add(chirp, .21, .24)
        return t, .72, .8
    # arrive: chains are let down, the shelf settles into them, a bell far off,
    # the moth comes down between .85 and 1.95, and the candle takes at 1.6.
    t = Take(4.2).add(chain(40, .85, rng, 90), 0, .46, .6)
    for at, freq, g in ((.25, 108, .80), (.32, 150, .46), (.50, 132, .50), (.70, 164, .40), (.86, 178, .32)):
        t.add(thud(freq, .030, rng, .8), at, .7*g, .5).add(struck(BOX, .2, 1.1, rng, .5), at, .8*g, .6)
    t.add(bell(52, 3.6, 1.05, rng, 1.8), .30, .60, 1.7, .5)
    t.add(reeds((45, 48, 52, 57), 3.3, rng)*swell(clock(3.3), 1.15, .5, 1.6), .55, .80).add(reeds((33,), 3.1, rng)*swell(clock(3.1), 1.1, .5, 1.5), .55, .30, .4)
    t.add(wings([(.90+.142*i, .45+.09*i) for i in range(8)], rng, .95, .45), 0, .85, .35).add(flutter(.45, 25, rng, 200, 1900, 1.4), 1.97, .50, .4)
    t.add(ignite(.5, rng), 1.60, .66, .4)
    for note, at, g in ((69, 2.22, .52), (72, 2.44, .50), (71, 2.72, .46), (68, 3.05, .50)):
        t.add(tine(note, 1.05, rng, .42), at, g)
    return t, 4.2, 1.


def seam(key, step, rng):
    """A jacket that is worn by something. Brass teeth, studs, thread, low
    strings through a broken amplifier, and a breath that is not yours."""
    if key == "click":
        return Take(.21).add(stud(rng, 84), 0, 1., .4).add(cloth(.05, rng, 300, 2400, 2), 0, .16, .2), .21, .5
    if key == "message":
        t = Take(1.15).add(stud(rng, 88), 0, .42, .4).add(riff((52, 59), .40, rng, .22, 3.2), .004, .92).add(riff((51, 58), .95, rng, .42, 3.2), .165, 1.)
        return t, 1.15, .8
    if key == "focus":
        return Take(.17).add(cloth(.13, rng, 260, 2600, 6), 0, 1., .4).add(iron(97, .06, rng, .35, .14), .022, .46, .4), .19, .7
    if key == "select":
        note = 40+STEPS["seam"][step]
        t = Take(.60).add(stud(rng, 86+step%3), 0, .80, .4).add(riff((note, note+7), .55, rng, .17, 3.6), .010, 1., .7)
        return t, .60, .7
    if key == "open":
        t = Take(.82).add(teeth(.62, (70, 250, 410, 395, 300, 170, 80), rng), 0, 1., .5).add(cloth(.34, rng, 160, 1300, 5), .42, .48, .4).add(stud(rng, 84), 0, .36, .4)
        return t, .82, .8
    if key == "close":
        t = Take(.80).add(teeth(.54, (90, 210, 330, 430, 505), rng), .02, 1., .5).add(stud(rng, 81, .016), .565, .92, .6).add(cloth(.18, rng, 170, 1400, 5), .55, .42, .4)
        t.add(chain(4, .12, rng, 93), .58, .22, .6)
        return t, .80, .8
    if key == "unleash":
        t = Take(2.35).add(growl(1.75, (41, 58, 72, 63, 48, 36), rng, .22), 0, 1., .5).add(breath(1.1, DEEP, rng, 1.6), 1.05, .55, .8)
        t.add(bowed((38, 37.4, 39, 36), 1.9, rng, 2, 1.2)*swell(clock(1.9), .5, .3, 1.1), .1, .34, .8).add(lids(rng), .30, .36, .5).add(lids(rng), .74, .30, .5)
        at = .35
        while at < 1.5:
            t.add(struck(((820, 1, .004), (1490, .8, .003), (2650, .5, .002)), .03, .2, rng, .7), at, rng.uniform(.06, .18), .5)
            at += rng.uniform(.018, .11)
        return t, 2.35, 1.1
    if key == "on":
        # A pin: the point is pressed down, the point is caught.
        t = Take(.42).add(struck(((3300, .8, .004), (2250, 1, .006), (5100, .4, .002)), .05, .14, rng, .5), 0, .55, .4)
        t.add(iron(94, .2, rng, .9, .16), .062, 1.).add(thud(210, .010, rng), .062, .30, .3)
        return t, .42, .7
    if key == "off":
        t = Take(.50).add(struck(((2900, 1, .004), (4300, .6, .003)), .04, .14, rng, .5), 0, .70, .4)
        n = clock(.22)
        spring = np.sin(TAU*np.cumsum(1240-260*n/.22+90*np.sin(TAU*34*n))/RATE)*np.exp(-n/.05)
        t.add(spring, .012, .75).add(iron(90, .2, rng, .7, .16), .012, .55)
        return t, .50, .7
    if key == "apply":
        t = Take(1.65).add(blade(.85, rng), 0, .85, .7).add(lids(rng), .30, .50, .5).add(riff((28, 40, 47, 52), 1.45, rng, .85, 6., .011), .050, 1., .7)
        return t, 1.65, .9
    if key == "reset":
        back = riff((40, 47), .56, rng, .30, 4.)[::-1]
        t = Take(1.0).add(blade(.60, rng, 90, -6)[::-1], 0, .64, .6).add(back*np.linspace(0, 1, len(back)), 0, .56, .5).add(stud(rng, 80, .015), .585, .98, .6)
        return t, 1.0, .8
    if key == "snap":
        t = Take(.40).add(stud(rng, 80, .017), 0, 1., .5).add(iron(76, .2, rng, .9, .2), .017, .60).add(chain(3, .10, rng, 95), .04, .18, .5)
        return t, .40, .7
    if key == "send":
        t = Take(.72).add(cloth(.30, rng, 200, 2500, 4), 0, .95, .4).add(gust(.34, 180, 1500, rng), 0, .55, .5).add(chain(7, .22, rng, 94), .10, .32, .6)
        return t, .72, .8
    if key == "travel":
        # A steel door at the bottom of the stairs.
        t = Take(1.95).add(creak(.55, (14, 31, 46, 27), HINGE, rng), 0, .62, .8).add(thud(60, .11, rng, .9), .60, .60, .6).add(iron(47, .7, rng, 1.9, .8), .60, 1., 1.3)
        t.add(riff((28, 35), 1.3, rng, .8, 4.), .60, .52)
        return t, 1.95, 1.5
    if key == "needle":
        # A stitch is pulled, and whatever it held draws back.
        t = Take(.30).add(string(74+rng.uniform(-3, 3), .24, rng, .05, .31), .003, .80, .4).add(lids(rng, .5), .01, .62, .4).add(cloth(.12, rng, 260, 2000, 4), 0, .42, .3)
        return t, .30, .5
    # arrive: it is thrown over your shoulders. Buckles, one low chord, and a
    # breath from inside before the zip runs.
    t = Take(3.0).add(cloth(.42, rng, 110, 1500, 5), 0, .85, .4).add(thud(84, .06, rng, 1.), .05, .58, .4).add(cloth(.30, rng, 150, 1800, 5), .26, .50, .4)
    t.add(chain(30, .75, rng, 87), .20, .52, .6).add(iron(64, .3, rng, 1.1, .3), .40, .62).add(iron(71, .25, rng, .9, .3), .46, .44)
    t.add(riff((28, 34, 40, 46), 2.6, rng, 1.25, 7., .012), .38, 1., .9).add(breath(1.35, DEEP, rng, 1.7), 1.20, .55, .8)
    t.add(bowed((40, 39.6, 41, 40), 2.4, rng, 2, 1.)*swell(clock(2.4), .9, .2, 1.3), .3, .34)
    return t, 3.0, 1.


def crow(length, note, rng):
    """One of many, over the fields."""
    return shaped(caw(length, (note*.9, note, .93*note, .74*note), rng, .8, .4, .45), band(330, 2300, 1))


def murmur(key, step, rng):
    """A dead tree, a raven that is not one, its crows, bones and black water."""
    if key == "click":
        base = float(hz(71))
        knock = struck(((base, 1, .026), (2.76*base, .6, .011), (5.40*base, .3, .005), (.5*base, .5, .018)), .15, .6, rng, .4)
        return Take(.21).add(knock, 0, 1., .4).add(crack(3, .02, rng, 900, 2900), 0, .45, .3), .21, .5
    if key == "message":
        t = Take(1.25).add(tok(74, rng, .040), .003, .85).add(tok(74, rng, .040), .125, .9).add(tok(68, rng, .062), .262, 1.1)
        t.add(feather(.22, rng), .06, .22, .4).add(drip(float(hz(80)), .030, rng), .46, .40, 1.5)
        return t, 1.25, 1.
    if key == "focus":
        t = Take(.19).add(feather(.15, rng), 0, 1., .3).add(struck(((910, 1, .008), (2300, .5, .004)), .05, .4, rng), .03, .32, .4)
        return t, .20, .5
    if key == "select":
        # Knocked bone, and a drop that falls from it.
        base = float(hz(67+STEPS["murmur"][step]))
        knock = struck(((base, 1, .040), (2.76*base, .55, .017), (5.40*base, .24, .008), (.5*base, .4, .030)), .26, .8, rng, .35)
        t = Take(.80).add(knock, 0, 1., .7).add(thud(112, .016, rng), 0, .22, .3).add(drip(base*1.5, .021, rng), .105, .44, 1.4)
        return t, .80, .9
    if key == "blink":
        t = Take(.62).add(lids(rng, 1.2), 0, 1., .5).add(growl(.40, (96, 74), rng, 0), .03, .42, .4).add(drip(300, .022, rng), .16, .32, 1.2)
        return t, .62, .8
    if key == "open":
        t = Take(1.15).add(creak(.30, (26, 52, 70, 44), LEATHER, rng), 0, .80, .5)
        for i in range(5):
            t.add(paper(.10, rng, 110), .16+.062*i+.012*i*i, .56-.05*i, .4)
        t.add(struck(BOX, .2, 1.5, rng, .5), 0, .45, .5).add(bowed((38, 39, 38), .98, rng, 3)*swell(clock(.98), .38, .08, .5), .13, .48)
        return t, 1.15, .9
    if key == "close":
        t = Take(.80).add(paper(.12, rng, 150), 0, .62, .4).add(thud(94, .040, rng, 1.), .10, .62, .5).add(struck(BOX, .2, 1.2, rng, .5), .10, .95, .7).add(gust(.22, 160, 1200, rng), .10, .40, .5)
        return t, .80, .9
    if key == "on":
        t = Take(.72).add(tok(76, rng), .002, .85).add(tok(81, rng, .036), .115, 1.).add(feather(.14, rng), .05, .24, .4)
        return t, .72, 1.
    if key == "off":
        t = Take(.78).add(tok(79, rng), .002, .85).add(tok(73, rng, .042), .130, 1.).add(feather(.16, rng), .06, .24, .4)
        return t, .78, 1.
    if key == "apply":
        # The crows all go up at once with what they hold.
        t = Take(2.2)
        for n in range(8):
            # Each bird starts by itself, and gets away.
            start, rate = rng.uniform(0, .34), rng.uniform(.088, .118)
            t.add(wings([(start+rate*i, (1-.075*i)) for i in range(11)], rng, rng.uniform(.5, .66), .7), 0, rng.uniform(.30, .62), .3+.05*n, 1-.06*n)
        for at, note, far, g in ((.06, 560, .30, .70), (.33, 505, .27, .50), (.47, 610, .24, .44), (.86, 530, .30, .34), (1.12, 580, .25, .24)):
            t.add(crow(far, note, rng), at, g, 1.+at, 1.-.6*at)
        t.add(creak(.42, (20, 41, 26), BOUGH, rng), .02, .40, .5)
        return t, 2.2, 1.
    if key == "needle":
        # The cry, and the whole tree goes down into the ground.
        t = Take(2.7).add(caw(.86, (350, 455, 430, 410, 300), rng, 1.05, .55, .42), .03, 1.15, 1.1).add(growl(.80, (91, 104, 83, 60), rng, 0), .04, .50, .5)
        t.add(wings([(.03, 1.), (.25, .9), (.49, .6)], rng, 1.3, .5), 0, .70, .35).add(creak(1.10, (16, 33, 47, 30, 13), BOUGH, rng), .68, .88, .6)
        t.add(bowed((50, 49, 44, 38), 1.7, rng, 3, .8)*swell(clock(1.7), .45, .1, 1.1), .60, .62).add(rumble(1.4, rng, 52, 170), .66, .34, .2)
        return t, 2.7, 1.
    if key == "send":
        # Called back. It is heard leaving, then all of it rises.
        t = Take(2.5).add(caw(.24, (300, 345, 280), rng, 1.1, .7, .35), 0, .66, .9).add(wings([(.10+.158*i, .55+.45*np.sin(.5*i)) for i in range(8)], rng, 1.12, .5), 0, 1., .35)
        t.add(creak(1.05, (12, 28, 45, 34, 19), BOUGH, rng), .16, .66, .6).add(bowed((38, 44, 49, 50), 2., rng, 3, .8)*swell(clock(2.), .85, .1, 1.), .30, .58)
        return t, 2.5, 1.
    if key == "land":
        # All its weight comes down on the bough, and then it says so.
        t = Take(1.75).add(thud(84, .050, rng, .9), 0, .60, .5).add(creak(.36, (52, 33, 18), BOUGH, rng), .01, .90, .6).add(struck(BOX, .2, 1.4, rng, .6), 0, .60, .7)
        t.add(wings([(0, 1.), (.21, .8), (.44, .5)], rng, 1.2, .5), 0, .70, .35)
        t.add(caw(.84, (335, 430, 415, 385, 285), rng, 1.08, .55, .42), .11, 1.1, 1.1).add(growl(.7, (84, 97, 70), rng, 0), .12, .42, .5)
        return t, 1.75, 1.
    if key == "reset":
        t = Take(1.05)
        for i, at in enumerate((0, .055, .098, .170, .215, .305, .42)):
            base = float(hz(70-rng.uniform(0, 9)))
            t.add(struck(((base, 1, .022), (2.76*base, .6, .010), (5.4*base, .3, .005)), .12, .5, rng, .4), at, .9-.08*i, .7)
        t.add(drip(520, .024, rng), .50, .58, 1.4).add(feather(.3, rng), .1, .24, .4)
        return t, 1.05, .9
    if key == "snap":
        # Claws close on bark.
        t = Take(.46).add(crack(6, .05, rng, 700, 2600), 0, .80, .4).add(struck(((420, 1, .020), (1010, .7, .012), (1900, .5, .007)), .10, .6, rng, .5), .036, 1., .6)
        t.add(thud(126, .018, rng), .036, .34, .3).add(creak(.10, (90, 130), BOUGH, rng), .04, .38, .4)
        return t, .46, .8
    if key == "travel":
        t = Take(2.6).add(gust(2., 110, 900, rng, 1.6), 0, .72, .7).add(gust(1.6, 700, 2800, rng, 2.), .2, .24, .8).add(bell(55, 2.2, .7, rng, 1.8), .16, .46, 1.7, .5)
        for at, note, g in ((.40, 520, .30), (.78, 470, .22)):
            t.add(crow(.28, note, rng), at, g, 2., .5)
        t.add(wings([(.2+.18*i, .8-.08*i) for i in range(8)], rng, 1.1, .45), 0, .62, .35)
        return t, 2.6, 1.2
    # arrive: low strings that slide apart, crows thrown out of the dark, the
    # tree comes up, and the raven gets close. Its landing has its own sound.
    t = Take(3.4).add(bowed((38, 38, 37), 3.2, rng, 3, .7)*swell(clock(3.2), .9, .3, 1.9), 0, .72).add(bowed((44, 45, 49, 50), 3.2, rng, 3, .7)*swell(clock(3.2), 1.1, .2, 1.8), 0, .66)
    for n in range(6):
        start, rate = rng.uniform(0, .22), rng.uniform(.088, .115)
        t.add(wings([(start+rate*i, (1-.09*i)) for i in range(9)], rng, rng.uniform(.5, .64), .7), 0, rng.uniform(.26, .50), .4, .9)
    for at, note, g in ((.05, 590, .62), (.24, 520, .46), (.52, 625, .36)):
        t.add(crow(.27, note, rng), at, g, 1.+at, 1.-.6*at)
    t.add(creak(.95, (13, 31, 48, 36, 22), BOUGH, rng), .10, .74, .6).add(wings([(.34+.165*i, .35+.16*i) for i in range(5)], rng, 1.25, .5), 0, .95, .35)
    t.add(glass((79, 85, 86, 91), 2.6, rng)*swell(clock(2.6), 1.1, .1, 1.3), .2, .24, 1.6, .5).add(rumble(2.2, rng, 48, 160), 0, .28, .2)
    return t, 3.4, 1.


THEMES = {"thorn": thorn, "vesper": vesper, "seam": seam, "murmur": murmur}


def phrase(theme, key, step=0):
    """One cue, as it is stored."""
    take, length, wet = THEMES[theme](key, step, dice(f"{theme}/{key}/{step}"))
    loud, peak = OWN.get(f"{theme}_{key}", LEVELS[key])
    return finished(placed(take, theme, length, wet), loud, peak, min(.45, .42*length))


# ---- the login screen: eight seconds that never end ----------------------------------
def pads(chords, voice, rise, hold, fall):
    """Chords of (time, notes) under one another."""
    for at, notes in chords:
        length = rise+hold+fall
        yield at, voice(notes, length)*swell(clock(length), rise, hold, fall)


def login(theme):
    rng = dice("login/"+theme)
    t = Take(LOOP, True)
    if theme == "thorn":
        # A lament over a pedal. The second chord is the one that was forbidden.
        for at, sound in pads(((-.7, (38, 50, 53, 57)), (3.3, (38, 51, 55, 58))), lambda n, l: organ(n, l, rng, .35), 1.3, 2.1, 1.7):
            t.add(sound, at, .80, .9)
        for at, sound in pads(((-.4, (57, 62, 65)), (3.6, (58, 63, 67))), lambda n, l: choir(n, l, OO, rng, 3), 1.4, 1.8, 1.8):
            t.add(sound, at, .50, 1.4, .5)
        # One voice comes down by half steps.
        for at, note, length in ((1.0, 69, 1.5), (2.2, 68, 1.4), (3.3, 67, 2.1), (5.0, 66, 1.4), (6.1, 65, 2.4)):
            t.add(choir((note,), length, AH, rng, 2, 14)*swell(clock(length), .45, length-1.2, .75), at, .40, 1.8, .4)
        t.add(bell(38, 6.2, 1.9, rng, 1.8), .06, .66, 1.6, .6).add(bell(50, 4., 1.1, rng, 2.2), 4.06, .30, 2., .4)
        t.add(chain(14, .9, rng, 88), 6.55, .16, 2., .4)
        for at in rng.uniform(0, LOOP, 26):
            t.add(crack(2, .02, rng, 1300, 3300), at, rng.uniform(.03, .10), .8)
        rms = .056
    elif theme == "vesper":
        # A waltz for one, on what is left of a musical box.
        beat = LOOP/12
        for at, sound in pads(((-.25, (45, 57, 60)), (1.75, (50, 57, 62)), (3.75, (40, 56, 59, 62)), (5.75, (45, 52, 60))), lambda n, l: reeds(n, l, rng), .55, 1.25, .75):
            t.add(sound, at, .66, .9)
        tune = ((0, 76, 1.), (2, 72, .7), (3, 77, .95), (4, 76, .6), (5, 74, .75), (6, 74, .9), (7, 68, .75), (8, 71, .7), (9, 72, .95), (11, 69, .8))
        for i, note, g in tune:
            # The spring is weak, so some teeth are late.
            t.add(tine(note, 1.6, rng, .50, 19), .30+i*beat+rng.uniform(0, .030), .56*g, 1.4)
        for i in range(12):
            if i % 3:
                t.add(tine(57 if i in (1, 2, 10, 11) else 62 if i in (4, 5) else 59, .9, rng, .26), .30+i*beat+rng.uniform(0, .02), .17)
            t.add(struck(BOX, .15, .5, rng, .6), .30+i*beat, .10 if i % 2 else .14, .7)
        t.add(wings([(.17*i, .5+.5*np.sin(.55*i)) for i in range(7)], rng, .9, .5), 6.35, .28, 1.4, .5).add(flutter(.5, 25, rng, 240, 1700), 4.62, .10, 1.2)
        rms = .037
    elif theme == "seam":
        # Two chords in a stairwell, and something under them with a pulse.
        for at, notes in ((0, (28, 40, 47)), (4., (31, 36, 48))):
            t.add(riff(notes, 4.6, rng, 2.4, 3.4, .016)*swell(clock(4.6), .5, 1.5, 2.6), at, .56, 1.6, .6)
        for i, note in enumerate((40, 47, 52, 55, 54, 55, 59, 54, 48, 55, 59, 64, 63, 59, 55, 51)):
            t.add(pushed(string(note, 2.4, rng, 1.1, .21), .8), .10+.5*i+rng.uniform(-.008, .012), .50 if i % 8 else .66, 1.6)
        for bar in range(4):
            for at, g in ((0, 1.), (.31, .7)):
                t.add(thud(62, .075, rng, .15), .10+2*bar+at, .34*g, .5)
        t.add(breath(1.8, DEEP, rng, 1.8), 5.3, .20, 1.2, .7).add(chain(6, .4, rng, 94), 3.2, .07, 1.4).add(bowed((52, 51.5, 52), 5., rng, 2, .6)*swell(clock(5.), 2., .4, 2.6), 1.6, .20, 1.6, .5)
        rms = .050
    else:
        # Low strings that lean on each other, wind, and a rite far off.
        for at, path, length, g in ((-.8, (38, 38, 37.6, 37), 5.4, .70), (3.4, (37, 37.3, 38, 38), 5.4, .70), (.3, (50, 49.6, 49, 49), 4.6, .52), (4.1, (45, 44.4, 44, 45), 4.7, .52)):
            t.add(bowed(path, length, rng, 3, .7)*swell(clock(length), 1.6, length-3.4, 1.8), at, g, .9)
        air = clock(LOOP)
        wind = shaped(rng.normal(size=len(air)), band(150, 1300, 1), True)
        t.add(wind*(.45+.35*np.cos(TAU*air/LOOP-2.2)+.20*np.cos(2*TAU*air/LOOP+.7)), 0, .30, .5)
        for at, g in ((0, 1.), (3.0, .62), (3.5, .8), (4.0, 1.), (7.0, .62), (7.5, .8)):
            base = float(hz(59))
            t.add(struck(((base, 1, .050), (2.76*base, .5, .02), (.5*base, .6, .05)), .3, 1.4, rng, .3), at+.05, .26*g, 1.8, .6).add(thud(74, .10, rng, .2), at+.05, .26*g, .7)
        for at, note, g in ((1.62, 500, .15), (1.98, 480, .12), (5.80, 540, .13)):
            t.add(crow(.34, note, rng), at, g, 3., .25)
        for at, note, g in ((.92, 74, .20), (2.55, 81, .16), (4.72, 79, .18), (6.38, 73, .20)):
            t.add(drip(float(hz(note)), .040, rng), at, g, 2.)
        t.add(creak(.8, (9, 17, 24, 14), BOUGH, rng), 5.0, .16, 1.4, .6)
        t.add(glass((74, 80, 81, 86), 4.8, rng)*swell(clock(4.8), 2.2, .2, 2.4), 1.8, .15, 1.8, .5)
        rms = .060
    x = shaped(placed(t, theme, LOOP), lambda f: 1/np.sqrt(1+(36/f)**6)/np.sqrt(1+(f/7000)**4), True)
    x *= rms/np.sqrt(np.mean(x*x))
    return np.rint(.24*np.tanh(x/.24)*32767).astype("<i2")
