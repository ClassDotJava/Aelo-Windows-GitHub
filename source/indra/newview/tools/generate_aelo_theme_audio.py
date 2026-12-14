"""Original, locally synthesized premium UI cues and seamless login music.

All WAV recordings are CC0-1.0. Generator: SPDX-License-Identifier: LGPL-2.1-only.
Each score describes the actual materials and rhythms of an illustrated theme.
NumPy is an authoring dependency only. Run with --audition DIR for a listening room.
"""
import argparse
from dataclasses import dataclass
from hashlib import sha256
import html
import io
import json
from pathlib import Path
import uuid
import wave

import numpy as np


ROOT = Path(__file__).resolve().parents[1]
RATE = 44100
LOOP = 8
NAMESPACE = uuid.UUID("ac894511-cea0-4a71-86df-5116c1c95fe6")


@dataclass(frozen=True)
class Theme:
    label: str
    detail: str
    click: str
    message: str
    lead: str
    root: int
    harmony: tuple
    score: str
    room: str


# UI scores: start in milliseconds, voice, MIDI note, level, decay in milliseconds.
# Login scores: start in seconds, semitones relative to root, relative level.
THEMES = {
    "lofi_afterhours": Theme("Lo-Fi Afterhours", "A felted deck switch, dusty electric-piano pickup and a swung late-night chord loop.",
        "0 deck 54 .9 24; 14 felt 62 .28 36", "0 deck 48 .19 30; 18 rhodes 62 .9 125; 161 rhodes 65 .63 168",
        "rhodes", 48, (0,3,7,10,14), ".18 19 .72; .90 15 .44; 1.83 14 .61; 3.35 10 .34; 4.20 17 .65; 5.46 14 .44; 6.87 10 .48", "vinyl"),
    "crimson_court": Theme("Crimson Court", "A velvet-damped brass seal and two notes on court strings.",
        "0 wood 46 .77 24; 8 brass 65 .36 42", "0 harp 62 .85 115; 97 brass 69 .54 144",
        "harp", 45, (0,3,7,12), ".24 12 .7; 1.10 19 .56; 2.62 15 .63; 4.08 10 .60; 5.55 17 .43; 6.48 12 .55", "hall"),
    "gothic_eclipse": Theme("Gothic Eclipse", "A muted bronze strike and a distant chapel bell answering the glass.",
        "0 bronze 53 .83 52; 3 wood 43 .28 26", "0 bronze 57 .85 145; 160 bell 64 .31 195",
        "organ", 42, (0,7,12,15), ".4 12 .57; 2.0 15 .47; 3.17 14 .38; 4.95 10 .54; 6.36 7 .44", "hall"),
    "sakura_daydream": Theme("Sakura Daydream", "Split bamboo and two plucked silk strings over a light courtyard breeze.",
        "0 bamboo 69 .78 33; 6 silk 70 .18 31", "0 koto 71 .9 112; 115 koto 74 .56 168",
        "koto", 50, (0,5,7,12), ".21 14 .67; 1.25 19 .48; 1.63 21 .35; 3.15 17 .58; 4.80 12 .61; 6.22 14 .43", "breeze"),
    "velvet_senpai": Theme("Velvet Senpai", "A satin ribbon brushing a compact clasp and a soft music-box reply.",
        "0 silk 65 .48 36; 12 pearl 73 .68 37", "0 silk 64 .2 48; 20 celesta 76 .71 130; 150 celesta 71 .48 139",
        "celesta", 53, (0,4,7,11), ".34 16 .65; 1.55 19 .43; 2.26 14 .5; 4.60 12 .59; 5.48 16 .47; 6.90 11 .35", "felt"),
    "static_hearts": Theme("Static Hearts", "A short double pulse, a detuned synth reply and a slow analog bass line.",
        "0 pulse 58 .85 29; 23 pulse 65 .36 25", "0 pulse 65 .68 62; 86 synth 60 .77 103; 193 pulse 67 .41 82",
        "synth", 42, (0,5,7,10), ".14 12 .65; .64 12 .30; 1.82 17 .52; 3.05 15 .44; 4.14 10 .60; 5.8 17 .42; 7.06 14 .44", "current"),
    "seaside_reverie": Theme("Seaside Reverie", "Weathered pier wood, sea-glass pebbles and surf washing under a hollow flute.",
        "0 driftwood 60 .81 34; 15 pearl 76 .31 50", "0 water 71 .56 81; 99 glass 76 .68 165",
        "flute", 50, (0,2,7,9), ".57 16 .57; 2.21 14 .42; 3.68 9 .45; 5.02 12 .61; 6.72 7 .39", "surf"),
    "mecha_pulse": Theme("Mecha Pulse", "A servo latching into its detent and a compact two-step power confirmation.",
        "0 servo 44 .71 31; 22 deck 55 .72 23", "0 servo 51 .50 59; 73 pulse 62 .71 66; 148 pulse 69 .50 82",
        "pulse", 40, (0,5,7,12), ".10 12 .56; .72 19 .32; 1.45 12 .47; 2.92 17 .48; 4.12 7 .58; 5.60 14 .47; 7.05 12 .46", "machine"),
    "cozy_breeze": Theme("Cozy Breeze", "A ceramic cup settling onto wood, with a warm kitchen piano.",
        "0 driftwood 52 .66 30; 6 ceramic 73 .47 53", "0 ceramic 72 .59 75; 91 felt 67 .84 157",
        "felt", 48, (0,4,7,9), ".22 16 .71; 1.44 12 .55; 2.58 9 .44; 3.75 7 .36; 4.24 14 .58; 5.72 12 .41; 6.74 7 .44", "breeze"),
    "dreem": Theme("Dreem", "A tiny star charm, suspended celesta and a suspended, airy choir.",
        "0 pearl 76 .74 47; 12 felt 64 .37 42", "0 celesta 74 .7 131; 136 veil 81 .52 178",
        "veil", 52, (0,5,7,14), ".38 19 .55; 1.93 17 .49; 3.36 14 .41; 4.91 21 .45; 6.50 19 .55", "air"),
    "moonveil": Theme("Moonveil", "A silver watch detent and muted low bells with a little space between them.",
        "0 clock 69 .67 27; 11 silver 67 .39 46", "0 silver 65 .70 122; 167 bell 58 .52 174",
        "bell", 43, (0,7,10,14), ".52 14 .57; 2.48 19 .39; 3.77 17 .46; 5.42 10 .47; 6.90 14 .45", "air"),
    "contact_sheet": Theme("Contact Sheet", "A cushioned two-stage camera shutter and film slipping through a gate.",
        "0 shutter 62 .84 22; 24 shutter 51 .63 28; 29 felt 52 .28 29",
        "0 paper 65 .52 76; 57 shutter 62 .77 29; 103 shutter 53 .43 38; 149 felt 64 .30 88",
        "felt", 46, (0,5,7,10), ".30 12 .58; 1.92 15 .40; 3.15 10 .45; 4.45 17 .49; 6.35 12 .44", "film"),
    "glasshouse": Theme("Glasshouse", "Water tapping greenhouse glass, then a second droplet on a lower pane.",
        "0 water 76 .58 39; 5 glass 71 .46 54", "0 water 78 .66 90; 128 water 71 .69 131; 140 glass 66 .28 131",
        "glass", 53, (0,2,7,11), ".19 11 .52; 1.56 19 .50; 2.88 14 .42; 4.44 9 .47; 5.32 16 .52; 7.18 11 .34", "rain"),
    "deep_current": Theme("Deep Current", "A submerged pressure key and a rounded sonar return through deep water.",
        "0 water 51 .88 45; 3 deck 42 .40 31", "0 sonar 65 .77 107; 166 sonar 60 .37 155",
        "sonar", 38, (0,5,7,14), ".54 19 .53; 2.17 17 .39; 3.64 12 .44; 5.23 14 .55; 6.65 7 .42", "deep"),
    "velvet_hour": Theme("Velvet Hour", "A theatre control engaging, a felt piano cue and footsteps of a slow waltz.",
        "0 felt 55 .62 38; 14 brass 67 .42 41", "0 felt 67 .81 122; 145 harp 74 .51 148",
        "felt", 46, (0,4,7,12), ".26 12 .68; 1.00 16 .45; 1.76 19 .39; 3.25 16 .52; 4.05 14 .62; 4.82 17 .40; 6.35 12 .49", "hall"),
    "arcade_cabinet": Theme("Arcade Cabinet", "A spring-loaded arcade key and a round, band-limited score chirp.",
        "0 deck 48 .87 26; 6 triangle 77 .35 31", "0 chip 67 .65 62; 68 triangle 74 .69 66; 135 chip 79 .42 90",
        "triangle", 45, (0,4,7,12), ".15 12 .66; .65 16 .41; 1.13 19 .56; 2.18 21 .49; 3.57 16 .4; 4.18 14 .54; 5.10 17 .49; 6.57 12 .55", "current"),
    "paper_district": Theme("Paper District", "A paper fold opening, the light flap of a paper plane, a wooden town clock.",
        "0 paper 71 .80 33; 10 bamboo 64 .49 31", "0 paper 72 .70 68; 78 paper 65 .46 62; 122 wood 72 .50 78",
        "bamboo", 51, (0,4,7,14), ".16 16 .67; 1.11 19 .45; 2.08 14 .49; 3.52 12 .39; 4.34 9 .51; 5.86 14 .49; 6.70 12 .53", "paper"),
    "sample_room": Theme("Sample Room", "A sewing needle, a muted presser foot and cloth sliding across the worktable.",
        "0 needle 72 .60 23; 19 silk 61 .52 39; 21 wood 48 .32 26",
        "0 silk 65 .68 76; 72 needle 69 .52 37; 142 harp 65 .55 101",
        "harp", 48, (0,2,7,9), ".28 14 .48; 1.53 12 .64; 2.30 16 .42; 4.44 9 .51; 5.66 14 .45; 7.04 12 .46", "felt"),
    "night_service": Theme("Night Service", "A railway relay, a warm two-tone station signal and a carriage rhythm.",
        "0 relay 47 .78 27; 22 wood 56 .43 30", "0 signal 66 .69 103; 174 signal 61 .67 146",
        "signal", 42, (0,5,7,10), ".55 19 .45; 1.90 14 .51; 3.63 12 .37; 4.82 17 .42; 6.28 10 .53", "rail"),
    "kitty_hotline": Theme("Kitty Hotline", "A rubber phone key and a gentle, harmonized flip-phone ring.",
        "0 rubber 66 .76 31; 9 triangle 76 .32 32", "0 phone 74 .68 63; 78 phone 78 .61 67; 191 phone 74 .41 77",
        "phone", 50, (0,4,7,11), ".28 16 .52; .71 19 .34; 2.11 14 .51; 3.50 12 .40; 4.72 16 .47; 6.25 11 .40", "felt"),
    "chromaforge": Theme("Chromaforge", "A precision iris detent and a prismatic glass interval with a metallic undertone.",
        "0 clock 53 .70 25; 12 glass 71 .53 45", "0 silver 67 .67 93; 76 glass 71 .46 117; 168 glass 78 .39 140",
        "silver", 47, (0,4,7,14), ".22 12 .55; 1.20 19 .48; 2.63 16 .53; 4.15 14 .49; 5.44 21 .41; 6.85 12 .42", "machine"),
    "lumen_grove": Theme("Lumen Grove", "A seed pod tapped on bark and hollow thumb-piano notes in the canopy.",
        "0 wood 64 .79 39; 11 seed 77 .34 38", "0 kalimba 69 .76 106; 122 kalimba 76 .51 146",
        "kalimba", 48, (0,5,7,9), ".19 12 .54; 1.36 19 .44; 2.39 17 .44; 3.53 21 .34; 4.73 14 .5; 6.44 9 .51", "leaves"),
    "sunstone_relay": Theme("Sunstone Relay", "A brass winding stop and a mellow relay resonating through the orrery.",
        "0 relay 50 .58 27; 7 brass 69 .62 50", "0 brass 62 .69 107; 116 bell 69 .57 151",
        "brass", 50, (0,4,7,12), ".31 12 .52; 1.92 16 .48; 3.09 19 .43; 4.52 14 .47; 6.32 7 .54", "wind"),
    "pixel_blush": Theme("Pixel Blush", "A cushioned game key and a tiny descending pastel pocket-console melody.",
        "0 rubber 65 .70 29; 5 chip 79 .38 34", "0 triangle 81 .61 69; 81 chip 76 .53 66; 151 triangle 74 .50 95",
        "chip", 53, (0,4,7,9), ".23 16 .51; .73 19 .38; 1.72 21 .49; 2.78 19 .37; 4.30 14 .52; 5.25 16 .44; 6.63 12 .47", "air"),
    "ink_mischief": Theme("Ink & Mischief", "A nib taps the drawing board. An envelope rustles into place with a pair of plucked notes.",
        "0 wood 56 .67 20; 5 paper 69 .32 17; 12 needle 76 .13 19",
        "0 paper 61 .33 45; 44 harp 69 .72 87; 155 harp 64 .52 114",
        "harp", 50, (0,4,7,9), ".24 16 .55; .81 14 .32; 1.56 9 .42; 2.78 12 .47; 4.39 19 .34; 5.49 16 .43; 6.77 14 .36", "paper"),
    "koi_garden": Theme("Koi Garden", "An ivory key settling into lacquer. A water drop answers the little garden chime.",
        "0 driftwood 59 .33 20; 3 porcelain 71 .78 37; 12 water 59 .19 24",
        "0 porcelain 74 .68 83; 13 water 62 .29 58; 132 porcelain 81 .39 107; 145 felt 69 .28 90",
        "koto", 47, (0,7,10,14), ".29 12 .44; 1.31 19 .28; 1.68 14 .34; 3.13 10 .22; 4.49 17 .38; 5.44 14 .26; 6.84 12 .37", "garden"),
    "trace": Theme("TRACE", "A soft key pulse and two glassy signals above a quiet train of low synth notes.",
        "0 felt 53 .49 20; 2 beacon 64 .60 24; 9 chip 76 .12 16",
        "0 sonar 69 .63 87; 83 beacon 76 .51 101; 121 signal 71 .22 92",
        "sonar", 45, (0,7,12,15,19), ".12 12 .45; .26 19 .31; .52 26 .13; 1.78 15 .26; 2.42 10 .24; 3.58 7 .34; 4.19 12 .39; 4.39 19 .31; 5.86 14 .26; 6.53 17 .22; 7.30 7 .29", "deep"),
    "sidekick": Theme("SIDEKICK", "A soft servo tap and two rising projector chirps. A warm electric piano answers the companion over quiet surf.",
        "0 rubber 59 .55 21; 2 servo 67 .24 25; 10 beacon 72 .43 30",
        "0 felt 55 .26 62; 4 beacon 67 .67 69; 105 beacon 72 .72 93; 123 pearl 76 .13 78",
        "rhodes", 48, (0,7,12,16,21), ".29 19 .41; .61 24 .33; 1.70 21 .23; 2.91 16 .29; 4.36 12 .34; 4.71 16 .30; 5.39 19 .35; 6.74 14 .25", "coast"),
    "meridian": Theme("MERIDIAN", "A small brass escapement on felt. Two glass harmonics answer over a slow harp tide.",
        "0 felt 56 .57 26; 3 porcelain 68 .47 33; 15 glass 80 .085 23",
        "0 felt 57 .28 80; 5 pearl 69 .66 110; 143 sonar 76 .47 143; 148 glass 81 .10 105",
        "harp", 45, (0,7,12,16), ".31 19 .36; .86 16 .29; 1.92 14 .34; 3.17 9 .26; 4.27 12 .37; 5.06 16 .24; 6.49 7 .29", "air"),
    "isoline": Theme("ISOLINE White", "A matte key and a glass edge. Two clean notes mark a new message.",
        "0 rubber 58 .60 21; 3 glass 73 .23 25; 8 felt 65 .27 20",
        "0 felt 61 .40 71; 6 sonar 73 .68 82; 107 pearl 80 .38 94",
        "rhodes", 49, (0,7,14,16), ".25 19 .45; 1.25 16 .32; 2.75 14 .35; 4.25 21 .32; 5.25 16 .25; 6.75 14 .22", "air"),
    "isoline_dark": Theme("ISOLINE Dark", "A damped graphite key. The White edition's signal returns in a lower register.",
        "0 rubber 53 .70 25; 3 felt 65 .35 31; 7 glass 70 .15 24",
        "0 felt 56 .44 75; 9 sonar 68 .65 95; 117 pearl 75 .35 108",
        "synth", 44, (0,7,14,16), ".25 19 .34; 1.25 16 .23; 2.75 14 .26; 4.25 21 .24; 5.25 16 .18; 6.75 14 .16", "felt"),
}

# Inharmonic modes recreate the different decay patterns of struck objects.
# A triple is frequency multiple, relative level, relative decay.
MODES = {
    "felt": ((1,1,1),(2,.24,.65),(3,.08,.44)),
    "wood": ((1,1,1),(2.69,.43,.50),(4.71,.25,.29)),
    "driftwood": ((1,1,1),(2.12,.39,.62),(3.77,.18,.40)),
    "bamboo": ((1,1,1),(2.88,.41,.56),(4.21,.18,.40)),
    "deck": ((1,1,1),(1.51,.57,.65),(3.87,.18,.32)),
    "rubber": ((1,1,1),(1.89,.26,.65),(3,.13,.27)),
    "clock": ((1,1,1),(2.55,.61,.55),(4.44,.33,.34)),
    "relay": ((1,1,1),(1.76,.61,.64),(3.63,.30,.39)),
    "needle": ((1,1,1),(2.82,.62,.60),(4.29,.21,.34)),
    "pearl": ((1,1,1),(2.24,.31,.70),(3.80,.12,.45)),
    "glass": ((1,1,1),(2.41,.32,.82),(3.72,.16,.62),(5.08,.07,.44)),
    "ceramic": ((1,1,1),(1.60,.49,.59),(2.81,.20,.46)),
    "porcelain": ((1,1,1),(.5,.56,.52),(2.017,.20,.61),(3.014,.11,.31)),
    "bronze": ((1,1,1),(1.47,.58,.90),(2.54,.35,.55),(3.81,.12,.41)),
    "brass": ((1,1,1),(2.05,.43,.67),(3.14,.27,.56),(4.43,.12,.40)),
    "silver": ((1,1,1),(2.68,.37,.66),(4.09,.14,.42)),
    "bell": ((1,1,1),(1.50,.39,.91),(2.40,.33,.69),(3.74,.11,.53)),
    "celesta": ((1,1,1),(2.01,.40,.62),(4.06,.15,.48)),
    "harp": ((1,1,1),(2,.54,.84),(3,.23,.62),(4,.09,.41)),
    "koto": ((1,1,1),(2,.60,.82),(3,.34,.72),(5,.13,.32)),
    "kalimba": ((1,1,1),(2.72,.50,.53),(5.15,.12,.30)),
    "rhodes": ((1,1,1),(2,.36,.82),(3,.11,.56),(6.98,.09,.31)),
    "flute": ((1,1,1),(2,.10,.81),(3,.19,.67)),
    "organ": ((1,1,1),(2,.47,.91),(3,.24,.80),(4,.12,.69)),
    "veil": ((1,1,1),(2,.21,.83),(3,.16,.73),(4,.08,.55)),
    "signal": ((1,1,1),(2,.27,.88),(3,.14,.73)),
    "phone": ((1,1,1),(1.335,.35,.85),(2,.12,.64)),
    "triangle": ((1,1,1),(3,-.11,.84),(5,.04,.68)),
    "chip": ((1,1,1),(2,.30,.67),(3,-.19,.65),(5,.08,.46)),
    "pulse": ((1,1,1),(2,.37,.67),(3,.16,.49),(4,-.13,.42)),
    "synth": ((1,1,1),(1.005,.41,.92),(2,.32,.68),(3,.19,.42)),
    "water": ((1,1,1),(1.91,.19,.67),(3,.09,.34)),
    "sonar": ((1,1,1),(2,.14,.73)),
    "beacon": ((1,1,1),(2,.18,.75),(3,.055,.41)),
    "servo": ((1,1,1),(2,.47,.90),(3,.28,.75),(5,.11,.48)),
}
# Smooth bandpass noise for contacts, woven materials, leaves and paper.
FRICTION = {
    "deck": (220,1900,.34), "rubber": (170,1120,.18),
    "clock": (450,2450,.39), "relay": (260,2100,.47), "needle": (510,2400,.36),
    "wood": (180,1320,.16), "bamboo": (360,1900,.14), "driftwood": (150,1220,.21),
    "paper": (550,3500,.92), "silk": (280,2600,.95), "shutter": (410,2950,.86),
    "seed": (470,2400,.74), "servo": (300,1720,.22), "koto": (440,2850,.12),
}


def seed_for(text):
    return int.from_bytes(sha256(text.encode()).digest()[:8], "big")


def filtered_noise(n, low, high, rng):
    freq = np.fft.rfftfreq(n, 1 / RATE)
    weight = np.minimum(1, (freq / low) ** 2) / (1 + (freq / high) ** 6)
    noise = np.fft.irfft(np.fft.rfft(rng.normal(size=n)) * weight, n=n)
    return noise / max(np.std(noise), 1e-6)


def voice(kind, midi, decay, rng):
    # Keep the ring's natural release for five time constants, then taper to zero.
    t = np.arange(max(2, round(5 * decay * RATE))) / RATE
    hz = 440 * 2 ** ((midi - 69) / 12)
    attack = {"flute":.039, "veil":.065, "organ":.042, "felt":.005, "rhodes":.007,
              "sonar":.010, "signal":.012, "silk":.012, "paper":.006, "porcelain":.006, "beacon":.007}.get(kind, .0032)
    bend = {"water":.39, "servo":-.22, "rubber":.18, "deck":.12, "koto":.032,
            "sonar":.024, "shutter":.07, "porcelain":-.03, "beacon":-.115}.get(kind, 0.)
    phase = 2 * np.pi * hz * (t + bend * .026 * (1 - np.exp(-t/.026)))
    if kind in ("rhodes", "veil", "flute", "synth"):
        phase += .0015 * hz * (1 - np.cos(2 * np.pi * 3.7 * t)) / 3.7
    signal = np.zeros(len(t))
    for ratio, gain, sustain in MODES.get(kind, ()):
        if ratio * hz < 6800:
            signal += gain * np.sin(ratio * phase) * np.exp(-t/(decay*sustain))
    if kind in FRICTION:
        low, high, gain = FRICTION[kind]
        noise = filtered_noise(len(t),low,high,rng)
        if kind in ("paper","silk","seed"):
            noise *= .54 + .46 * np.sin(2*np.pi*(17*t+45*t*t)+.7)**2
        signal += gain * noise * np.exp(-t/(decay*.77))
    attack_curve = 1 - np.exp(-t/attack)
    tail = np.clip((t[-1]-t) / min(.025,decay/2),0,1)
    return signal * attack_curve**2 * tail


def place(track, sound, start, level, wrap=False):
    offset = round(start * RATE)
    n = min(len(track)-offset, len(sound))
    track[offset:offset+n] += level*sound[:n]
    if wrap and n < len(sound):
        track[:len(sound)-n] += level*sound[n:]


def pcm(samples, rms, ceiling):
    # Match perceived active body while leaving short contact transients intact.
    energy = np.convolve(samples*samples, np.ones(512)/512, "same")
    active = energy > energy.max() * .014
    gain = min(rms/max(np.sqrt(np.mean(samples[active]**2)),1e-8),
               ceiling/max(np.abs(samples).max(),1e-8))
    return np.rint(samples*gain*32767).astype("<i2")


def cue(score, role, rng):
    events = [(float(at)/1000, kind, int(note), float(level), int(ms)/1000)
              for at,kind,note,level,ms in (event.split() for event in score.split(";"))]
    # UI cues end promptly even on rapid pointer gestures.
    last = max(at + (3.6 if role == "click" else 3.4)*decay for at,_,_,_,decay in events)
    track = np.zeros(round(last*RATE))
    for at,kind,note,level,decay in events:
        place(track, voice(kind,note,decay,rng), at, level)
    tail = round(.018*RATE)
    track[-tail:] *= np.linspace(1,0,tail)**2
    return pcm(track,.066 if role=="click" else .060,.235 if role=="click" else .245)


ROOMS = {
    "hall": (95,850,.040), "felt": (140,730,.019), "current": (90,480,.035),
    "machine": (80,640,.045), "breeze": (170,1400,.078), "air": (120,1400,.045),
    "surf": (95,1450,.13), "rain": (350,1880,.085), "deep": (62,490,.13),
    "vinyl": (190,1480,.050), "film": (200,1120,.055), "paper": (260,1500,.054),
    "leaves": (220,1460,.075), "wind": (155,920,.10), "rail": (85,510,.092),
    "garden": (210,1230,.042),
    "coast": (120,1160,.056),
}


def ambience(theme, rng):
    track = np.zeros(RATE*LOOP)
    time = np.arange(len(track))/RATE
    low, high, level = ROOMS[theme.room]
    # FFT noise is periodic, so its original time domain plays across the loop seam.
    air = filtered_noise(len(track),low,high,rng)
    swells = .50 + .23*np.cos(2*np.pi*time/LOOP+.9) + .15*np.sin(4*np.pi*time/LOOP-.5)
    track += air*swells*level
    for onset, shift in ((.08,0),(4.08,-2 if 3 in theme.harmony or 10 in theme.harmony else -5)):
        for i, interval in enumerate(theme.harmony):
            harmony_voice = {"vinyl":"rhodes","hall":"organ","rail":"signal","current":"synth",
                             "machine":"synth","deep":"sonar","leaves":"flute"}.get(theme.room,"veil")
            sound = voice(harmony_voice,theme.root+shift+interval,.68,rng)
            place(track,sound,onset+.026*i,.20/(1+.12*i),True)
    for onset, offset, gain in (entry.split() for entry in theme.score.split(";")):
        sustain = {"flute":.49,"veil":.58,"organ":.63,"chip":.19,"pulse":.19}.get(theme.lead,.32)
        sound = voice(theme.lead,theme.root+int(offset),sustain,rng)
        place(track,sound,float(onset),float(gain),True)
    if theme.room == "vinyl":
        for beat in range(8):
            place(track, voice("felt",32 if beat%2==0 else 39,.08,rng),beat+.03,.29,True)
            place(track, voice("silk",61,.043,rng),beat+.655,.17 if beat%2 else .10,True)
    elif theme.room == "coast":
        # Repeat the companion's rising fourth on each chord, tucked between
        # the piano phrases. The returned notes fall gently towards the sea.
        for at, pitch, level in ((2.08,67,.13),(2.24,72,.15),(5.96,62,.12),(6.12,67,.14),(7.46,60,.085)):
            place(track,voice("beacon",pitch,.10,rng),at,level,True)
    elif theme.room == "garden":
        for at, pitch, level in ((.91,59,.11),(2.70,71,.06),(2.95,66,.09),(5.98,64,.08),(7.50,59,.07)):
            place(track,voice("water",pitch,.077,rng),at,level,True)
    elif theme.room in ("rain","rail","paper","film","leaves"):
        instrument = {"rain":"water","rail":"relay","paper":"paper","film":"shutter","leaves":"seed"}[theme.room]
        times = (.2,.48,1.21,1.48,2.29,2.55,3.38,3.63,4.48,4.72,5.50,5.74,6.58,6.80,7.62,7.87) if theme.room=="rail" else (.67,2.35,3.83,6.24,7.32)
        for n, at in enumerate(times):
            place(track,voice(instrument,theme.root+12+(n%3)*3,.035,rng),at,.08 if n%2 else .12,True)
    # Early room returns are deliberately dull and low-level. Roll preserves the wrap.
    track = track + .13*np.roll(track,round(.089*RATE)) + .07*np.roll(track,round(.143*RATE))
    return pcm(track,.072,.255)


def wav_bytes(samples):
    buffer = io.BytesIO()
    with wave.open(buffer,"wb") as output:
        output.setparams((1,2,RATE,0,"NONE","not compressed"))
        output.writeframes(samples.tobytes())
    return buffer.getvalue()


def write_changed(path, data):
    if not path.exists() or path.read_bytes()!=data:
        path.write_bytes(data)


def sound_id(name, data):
    return str(uuid.uuid5(NAMESPACE, name+sha256(data).hexdigest()))


# TRACE uses the same portamento and FM envelopes as its control surface.
# Semitones above A3, onset, duration, initial pitch ratio, gain and pan.
TRACE_SCORE = {
    "on": [(0,0,.42,.72,.62,0),(7,.055,.4,.94,.36,-.32),(14,.112,.42,.98,.23,.35)],
    "off": [(7,0,.23,1.03,.4,.2),(0,.065,.29,1.25,.51,-.14)],
    "travel": [(-9,0,.82,.61,.58,0),(0,.055,.76,.55,.44,-.46),(7,.15,.71,.66,.29,.48),
               (12,.265,.61,.81,.22,-.24),(19,.38,.57,.93,.14,.27)],
    "focus": [(7,0,.26,.89,.39,-.14),(12,.038,.25,.94,.24,.24)],
    "back": [(3,0,.18,1.11,.43,.16),(-2,.044,.21,1.05,.32,-.12)],
    "send": [(10,0,.21,.72,.36,-.23),(17,.054,.28,.91,.22,.34)],
    "glitch": [(3,0,.076,.81,.36,-.4),(15,.038,.067,1.21,.19,.43),(0,.086,.17,1.34,.36,0)],
    "select": [(0,0,.16,.93,.4,0)],
}
TRACE_STEPS = (0,3,5,7,10,12)


def trace_phrase(key, step=0):
    phrase = TRACE_SCORE[key]
    shift = TRACE_STEPS[step] if key=="select" else 0
    track = np.zeros(round(max(at+duration for _,at,duration,*_ in phrase)*RATE))
    for note,at,duration,bend,level,pan in phrase:
        t = np.arange(round(duration*RATE))/RATE
        hz = 220 * 2 ** ((note+shift)/12)
        pitch = hz * bend ** np.maximum(0,1-t/(duration*.4))
        depth = np.geomspace(hz*(.72 if key=="glitch" else .26),.1,len(t))
        signal = pitch + depth*np.sin(2*np.pi*hz*2.007*t)
        phase = 2*np.pi*np.cumsum(signal)/RATE
        # Aelo plays mono UI samples. Fold the equal-power stereo pair to
        # mono at unity center gain before applying the preview's bus gain.
        attack = duration*.09
        amp = np.minimum(t/attack,1)*level*(.0001/level)**np.maximum(0,(t-attack)/(duration-attack))
        amp *= np.clip((t[-1]-t)/.005,0,1)
        place(track,np.sin(phase)*amp,at,.095*np.cos(np.pi*pan/4))
    return np.rint(track*32767).astype("<i2")


def generate_trace(root):
    rows = ["// Generated by generate_aelo_theme_audio.py. These HUD cues stay out of the click picker."]
    for key in TRACE_SCORE:
        for index in range(len(TRACE_STEPS) if key=="select" else 1):
            name = "trace_"+key+(str(index) if key=="select" else "")+".wav"
            data = wav_bytes(trace_phrase(key,index))
            write_changed(root/"app_settings/aurexa_audio"/name,data)
            rows.append(f'    {{"{key}", {index}, "{sound_id(name,data)}", "{name}"}},')
    write_changed(root/"llaelotracesounds.inc", ("\n".join(rows)+"\n").encode())


def generate(root=ROOT, *, login_only=False, audition=None):
    manifest_path = root/"app_settings/aurexa_theme_manifests.json"
    manifest = json.loads(manifest_path.read_bytes())
    premium = {key for key,t in manifest["themes"].items() if t.get("premium")}
    if premium != THEMES.keys():
        raise ValueError(f"Premium sound coverage differs: {premium ^ THEMES.keys()}")
    assets = root/"app_settings/aurexa_audio"
    rows = []
    for key, theme in THEMES.items():
        if not login_only:
            for role in ("click","message"):
                name = f"premium_{key}_{role}.wav"
                data = wav_bytes(cue(getattr(theme,role),role,np.random.default_rng(seed_for(name))))
                write_changed(assets/name,data)
                token = key if role=="click" else key+"_chat"
                selection = LEGACY_IDS.get(token, str(uuid.uuid5(NAMESPACE, "selection:"+token)))
                rows.append(f'    {{"{token}", "{theme.label} {role}", "{selection}", "{name}", "{sound_id(name,data)}"}},')
        name = "login_"+key+".wav"
        data = wav_bytes(ambience(theme,np.random.default_rng(seed_for(name))))
        write_changed(assets/name,data)
        manifest["themes"][key]["login"]["audio"] = {
            "asset":"aurexa_audio/"+name,"uuid":sound_id(key,data),"gain":.30}
    if not login_only:
        generate_trace(root)
        write_changed(root.parent/"llui/llaelopremiumsounds.inc", ("// Original material cues. Generated by generate_aelo_theme_audio.py.\n"+"\n".join(rows)+"\n").encode())
    write_changed(manifest_path,(json.dumps(manifest,indent=2,ensure_ascii=True)+"\n").encode())
    if audition:
        listening_room(audition, assets)


def listening_room(dest, assets):
    import os
    dest.mkdir(parents=True,exist_ok=True)
    cards = []
    for key,theme in THEMES.items():
        name = html.escape(theme.label)
        cards.append(f"<article><h2>{name}</h2><p>{html.escape(theme.detail)}</p>")
        for kind,filename in (("Click",f"premium_{key}_click.wav"),("New message sound",f"premium_{key}_message.wav"),("Login",f"login_{key}.wav")):
            path = Path(os.path.relpath(assets/filename,dest)).as_posix()
            cards.append(f'<button data-file="{path}">{kind}</button>')
            if kind=="Click":
                cards.append(f'<button data-file="{path}" data-repeat="5">5-click demo</button>')
        cards.append("</article>")
    html_text = """<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Aelo · Premium sound room</title><style>*{box-sizing:border-box}body{margin:0 auto;max-width:1240px;padding:36px 22px 72px;background:#f2efe8;color:#282821;font:16px/1.5 system-ui}h1{font:42px Georgia;margin:0}header{border-bottom:1px solid #b9b8a2;padding-bottom:18px}main{display:grid;grid-template-columns:repeat(auto-fit,minmax(290px,1fr));gap:15px;margin-top:22px}article{background:#fffdf7;padding:18px 20px 24px;border:1px solid #d4d0c0;border-radius:12px}h2{font:24px Georgia;margin:0}p{margin:8px 0 15px}button{background:#fffdf7;color:inherit;border:1px solid #9d9d82;border-radius:6px;padding:8px 10px;margin:3px;cursor:pointer}button:hover,button:focus-visible{background:#e6e9d7}button.playing{background:#4f5c3d;color:white}label{margin:0 12px}output{display:inline-block;min-height:1em}</style>
<header><h1>Premium sound room</h1><p>Preview a single click, the notification you hear when a new message arrives, or the eight-second login loop. The 5-click demo plays the same click five times, 100 milliseconds apart.</p>
<button id="stop">Stop</button><label>Volume <input id="volume" type="range" min="0" max="100" value="75"></label><output aria-live="polite"></output></header><main>"""+"".join(cards)+"""</main><script>
const active=new Set(),timers=[],output=document.querySelector('output'),volume=document.querySelector('#volume');
function stop(){timers.forEach(clearTimeout);timers.length=0;for(const a of active){a.pause();a.removeAttribute('src');a.load()}active.clear();document.querySelectorAll('.playing').forEach(b=>b.classList.remove('playing'));output.textContent=''}
document.querySelector('#stop').onclick=stop;volume.oninput=()=>active.forEach(a=>a.volume=volume.value/100);
document.querySelectorAll('[data-file]').forEach(b=>b.onclick=()=>{stop();b.classList.add('playing');output.textContent=b.closest('article').querySelector('h2').textContent+' · '+b.textContent;
for(let i=0;i<Number(b.dataset.repeat||1);i++){const a=new Audio(b.dataset.file);active.add(a);a.volume=volume.value/100;a.onended=()=>{active.delete(a);if(!active.size){b.classList.remove('playing');output.textContent=''}};
const play=()=>a.play().catch(()=>{stop();output.textContent='Unable to play the local file.'});if(i===0)play();else timers.push(setTimeout(play,i*100))}});</script></html>"""
    write_changed(dest/"index.html",html_text.encode())


# Keep saved manual selections working when revised samples acquire new cache keys.
LEGACY_IDS = {
    "crimson_court": "14a259fa-b447-5ed6-ace4-e55dfcb33d15",
    "crimson_court_chat": "32049c9c-d60b-511d-97aa-eddb1d2edb88",
    "gothic_eclipse": "7908290d-8c49-5162-87e9-c6ad81815e28",
    "gothic_eclipse_chat": "36191eb9-dbf6-5977-bcf6-57aff8c011a6",
    "lofi_afterhours": "68721d07-18c2-5c0b-a486-17c6ee484593",
    "lofi_afterhours_chat": "4fec5be8-596b-5bd3-85f9-0394e4b6f4f3",
    "sakura_daydream": "53113fa3-fd15-5461-bf03-eb09b3c1f1d0",
    "sakura_daydream_chat": "9f2ccf22-ef63-54df-924b-ecc98765b7f6",
    "velvet_senpai": "ae8155bc-900f-5de0-9bb1-ddc37161c3fd",
    "velvet_senpai_chat": "19afb80b-2f72-586e-8c9e-e44bbfcc233a",
    "static_hearts": "711b1c6a-55db-5e87-b0e0-c941903b5060",
    "static_hearts_chat": "1515257e-d367-5e45-9a75-9204b936a6cd",
    "seaside_reverie": "9a664694-b462-5978-9274-c3e656f0b853",
    "seaside_reverie_chat": "7a867eac-0a37-559c-92a3-1692bf626469",
    "mecha_pulse": "b2cf722b-4e86-5f30-822a-1a8f7d449360",
    "mecha_pulse_chat": "f20503ea-1eac-5078-bdd1-fd87f514556d",
    "moonveil": "8349927d-34ac-5bb5-a4b0-b95a321de57b",
    "moonveil_chat": "f572bbd4-20df-52f5-8743-72d247b166f8",
    "contact_sheet": "41a81394-2db3-4b50-a24d-854041ff362f",
    "contact_sheet_chat": "480cbd2d-198e-466a-81b3-6d20c4569d9d",
    "deep_current_chat": "c0141e75-9d31-4d3b-b43b-7fb6d171be32",
    "velvet_hour_chat": "e063b82a-7df0-492b-81db-aa8d1cff2d15",
}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--audition", type=Path, help="write an offline audition page for the bundled sounds")
    options = parser.parse_args()
    generate(audition=options.audition)
