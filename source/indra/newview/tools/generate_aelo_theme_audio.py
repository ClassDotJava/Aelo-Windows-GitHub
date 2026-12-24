"""Original, locally synthesized premium UI cues and seamless login music.

All WAV recordings are CC0-1.0. Generator: SPDX-License-Identifier: LGPL-2.1-only.
Each score describes the actual materials and rhythms of an illustrated theme.
Thorn, Vesper, Seam and Murmur are played by aelo_night_audio.py.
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

import aelo_night_audio as night
import aelo_troupe_audio as troupe
import aelo_void_audio as breach
import aelo_paradox_audio as rupture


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
    lead: str = ""
    root: int = 0
    harmony: tuple = ()
    score: str = ""
    room: str = ""


# UI scores: start in milliseconds, voice, MIDI note, level, decay in milliseconds.
# Login scores: start in seconds, semitones relative to root, relative level.
THEMES = {
    "lofi_afterhours": Theme("Lo-Fi Afterhours", "A felted cassette key, a soft electric piano answer and a lazy backbeat.",
        "@lofi_afterhours", "0 deck 48 .22 19; 12 rhodes 63 .68 95; 133 rhodes 70 .45 133; 146 felt 58 .23 96",
        "rhodes", 48, (0,3,7,10,14), ".19 15 .53; .71 22 .38; 1.31 19 .30; 2.83 14 .37; 4.26 17 .46; 5.41 12 .34; 6.75 10 .27", "vinyl"),
    "crimson_court": Theme("Crimson Court", "A brass seal pressed into wax, answered by a low harp and a velvet-muted horn.",
        "@crimson_court", "0 wood 48 .28 22; 7 harp 60 .63 93; 111 brass 64 .26 81; 125 harp 67 .48 135",
        "harp", 45, (0,3,7,10), ".22 15 .53; 1.02 19 .39; 1.46 22 .27; 3.20 12 .35; 4.49 17 .44; 5.94 13 .28; 6.49 10 .37", "hall"),
    "gothic_eclipse": Theme("Gothic Eclipse", "A dark bronze knocker and a pair of low chapel bells over a distant organ.",
        "@gothic_eclipse", "0 bronze 54 .51 102; 11 felt 42 .32 64; 178 bell 61 .42 133; 192 veil 73 .19 80",
        "organ", 42, (0,7,12,15), ".28 12 .45; 1.71 19 .26; 2.34 15 .28; 4.46 10 .38; 5.25 17 .23; 6.43 13 .29", "hall"),
    "sakura_daydream": Theme("Sakura Daydream", "A hollow bamboo tap, two plucked silk strings and a courtyard breeze.",
        "@sakura_daydream", "0 bamboo 59 .35 30; 10 silkstring 69 .56 80; 105 koto 76 .39 116; 118 silk 71 .11 40",
        "koto", 50, (0,5,7,12), ".25 19 .46; .58 26 .24; 1.82 21 .35; 3.12 14 .26; 4.45 14 .4; 5.64 9 .26; 6.69 12 .32", "breeze"),
    "velvet_senpai": Theme("Velvet Senpai", "A satin clasp closes with a pearl tick. A music box plays the reply.",
        "@velvet_senpai", "0 silk 64 .23 42; 16 celesta 72 .55 92; 26 pearl 79 .19 63; 133 felt 69 .55 128",
        "celesta", 53, (0,4,7,11), ".21 19 .40; .59 16 .33; 1.66 11 .25; 3.05 16 .38; 4.62 14 .37; 5.83 11 .24; 6.64 7 .34", "felt"),
    "static_hearts": Theme("Static Hearts", "A tiny electronic heartbeat, a detuned synth reply and a pulsing bass line.",
        "@static_hearts", "0 pulse 61 .62 50; 64 pulse 68 .34 52; 148 synth 65 .51 103; 168 triangle 73 .14 67",
        "synth", 42, (0,5,7,10), ".15 19 .38; .69 19 .21; 1.42 22 .29; 2.71 17 .35; 4.16 15 .37; 4.72 15 .18; 5.66 10 .32; 7.02 17 .28", "current"),
    "seaside_reverie": Theme("Seaside Reverie", "A shell on driftwood, two sea-glass notes and a flute over soft surf.",
        "@seaside_reverie", "0 driftwood 58 .27 25; 10 crystal 69 .53 89; 48 bead 76 .24 43; 153 flute 74 .49 111",
        "flute", 50, (0,2,7,9), ".52 16 .49; 1.94 19 .34; 2.56 14 .28; 4.54 11 .39; 5.25 9 .25; 6.68 14 .43", "surf"),
    "mecha_pulse": Theme("Mecha Pulse", "A servo slides into a cushioned latch. A compact two-step signal confirms contact.",
        "@mecha_pulse", "0 servo 50 .40 30; 29 pulse 59 .6 61; 105 signal 66 .56 104; 116 triangle 78 .12 57",
        "pulse", 40, (0,5,7,12), ".48 24 .36; .87 31 .27; 1.23 24 .23; 2.35 17 .37; 4.43 26 .33; 4.97 19 .25; 6.25 12 .41; 7.32 26 .24", "machine"),
    "cozy_breeze": Theme("Cozy Breeze", "A cup settles on a wooden tray. A warm piano answers the little porcelain ring.",
        "@cozy_breeze", "0 ceramic 64 .39 54; 9 felt 67 .58 99; 136 rhodes 64 .51 135; 150 felt 52 .23 86",
        "felt", 48, (0,4,7,9), ".28 19 .44; .95 16 .40; 1.83 12 .31; 3.43 9 .27; 4.28 14 .42; 5.71 11 .30; 6.80 7 .34", "breeze"),
    "dreem": Theme("Dreem", "A star charm opens into a floating chord, followed by a soft celesta and choir.",
        "@dreem", "0 celesta 68 .61 89; 42 glint 75 .22 76; 139 veil 80 .42 129; 156 felt 68 .31 108",
        "veil", 52, (0,5,7,14), ".33 19 .55; 1.67 26 .22; 2.80 21 .21; 4.35 14 .30; 5.13 19 .23; 6.82 12 .30", "air"),
    "moonveil": Theme("Moonveil", "A watch catches on a silver tooth. Two quiet bell tones fall a fifth apart.",
        "@moonveil", "0 clock 55 .28 19; 11 silver 69 .56 90; 166 bell 62 .42 136; 179 felt 50 .23 75",
        "bell", 43, (0,7,10,14), ".49 19 .39; 1.73 12 .29; 2.91 14 .26; 4.50 17 .33; 5.96 20 .21; 6.49 10 .29", "air"),
    "contact_sheet": Theme("Contact Sheet", "A split shutter, the short pull of film and a pair of muted keys.",
        "@contact_sheet", "0 stock 51 .41 25; 32 shutter 55 .28 27; 64 felt 65 .56 81; 148 rhodes 60 .45 115",
        "felt", 46, (0,5,7,10), ".31 14 .45; 1.39 19 .31; 1.74 17 .26; 3.18 12 .33; 4.52 15 .36; 5.31 10 .28; 6.73 12 .31", "film"),
    "glasshouse": Theme("Glasshouse", "A raindrop rises in pitch and rings against a lower pane of glass.",
        "@glasshouse", "0 bead 72 .54 64; 13 glass 72 .26 83; 126 felt 65 .47 120; 132 pool 65 .19 67",
        "glass", 53, (0,2,7,11), ".27 19 .36; .81 12 .26; 2.43 14 .32; 3.36 11 .25; 4.62 14 .38; 5.82 9 .25; 7.14 7 .26", "rain"),
    "deep_current": Theme("Deep Current", "A low pressure switch, a bubble and a sonar echo deep below the surface.",
        "@deep_current", "0 pool 52 .42 43; 9 sonar 64 .67 81; 154 sonar 59 .48 121; 190 bead 71 .13 56",
        "sonar", 38, (0,5,7,14), ".39 19 .46; .92 26 .21; 2.63 17 .36; 4.31 14 .38; 5.04 9 .21; 6.44 16 .31", "deep"),
    "velvet_hour": Theme("Velvet Hour", "A curtain switch, a mellow grand piano and a slow waltz on the stage.",
        "@velvet_hour", "0 felt 62 .66 101; 69 brass 69 .21 61; 156 harp 74 .45 126",
        "felt", 46, (0,4,7,12), ".21 16 .48; .86 19 .27; 1.52 24 .20; 2.23 14 .36; 4.22 11 .38; 4.90 14 .25; 5.54 19 .19; 6.26 7 .32", "hall"),
    "arcade_cabinet": Theme("Arcade Cabinet", "A sprung arcade button and a soft rising three-note score.",
        "@arcade_cabinet", "0 rubber 57 .44 25; 12 triangle 69 .56 49; 76 chip 73 .39 51; 149 triangle 76 .45 89",
        "triangle", 45, (0,4,7,12), ".16 12 .45; .48 16 .29; .83 19 .36; 2.16 21 .28; 3.24 19 .25; 4.19 11 .37; 4.86 14 .31; 6.47 7 .34", "current"),
    "paper_district": Theme("Paper District", "A paper corner folds down. A wooden town clock answers the rustle of a page.",
        "@paper_district", "0 paper 65 .32 46; 45 bamboo 63 .46 43; 119 kalimba 70 .51 93; 133 felt 58 .19 107",
        "bamboo", 51, (0,4,7,14), ".17 19 .46; .88 16 .34; 2.02 12 .36; 3.46 14 .24; 4.40 11 .39; 5.74 14 .25; 6.62 7 .32", "paper"),
    "sample_room": Theme("Sample Room", "A needle seats in a fabric pad. A harp pluck follows the soft pull of thread.",
        "@sample_room", "0 needle 61 .39 18; 17 silk 60 .27 42; 45 harp 67 .56 79; 153 silkstring 62 .42 116",
        "harp", 48, (0,2,7,9), ".24 19 .47; .66 14 .27; 1.41 12 .33; 2.80 9 .29; 4.29 16 .34; 5.43 14 .29; 6.84 7 .35", "felt"),
    "night_service": Theme("Night Service", "A pair of carriage latches, a warm station chime and a train passing at night.",
        "@night_service", "0 relay 49 .39 24; 19 signal 66 .62 91; 184 signal 61 .51 119; 196 rhodes 49 .25 70",
        "signal", 42, (0,5,7,10), ".49 24 .39; 1.27 19 .32; 2.59 15 .24; 4.48 17 .35; 5.33 12 .26; 6.43 10 .29", "rail"),
    "kitty_hotline": Theme("Kitty Hotline", "A rubber keypad pop and the lilting ring of a pocket phone.",
        "@kitty_hotline", "0 rubber 61 .32 25; 14 phone 69 .55 56; 80 triangle 74 .44 55; 166 phone 69 .36 93",
        "phone", 50, (0,4,7,11), ".23 19 .41; .72 24 .24; 1.39 19 .26; 2.66 16 .36; 4.29 14 .34; 5.64 11 .25; 6.77 7 .29", "felt"),
    "chromaforge": Theme("Chromaforge", "An iris turns to a stop. A brushed metal tap splits into prismatic harmonics.",
        "@chromaforge", "0 iris 58 .32 22; 17 silver 66 .52 72; 77 prism 70 .34 65; 148 crystal 73 .36 115",
        "silver", 47, (0,4,7,14), ".25 19 .39; .87 23 .21; 2.18 16 .3; 3.32 14 .27; 4.46 11 .37; 5.79 19 .21; 6.58 14 .28", "machine"),
    "lumen_grove": Theme("Lumen Grove", "A seed pod on bark and two thumb-piano tines ringing through leaves.",
        "@lumen_grove", "0 wood 57 .35 26; 11 kalimba 69 .57 86; 117 kalimba 72 .42 114; 135 flute 60 .22 109",
        "kalimba", 48, (0,5,7,9), ".20 21 .41; .82 19 .28; 1.63 12 .32; 2.97 17 .28; 4.23 14 .35; 4.87 16 .23; 6.33 7 .34", "leaves"),
    "sunstone_relay": Theme("Sunstone Relay", "A winding key catches, then warm brass rings in the orrery.",
        "@sunstone_relay", "0 relay 53 .41 23; 13 brass 62 .55 76; 103 bell 69 .36 108; 137 felt 74 .24 116",
        "brass", 50, (0,4,7,12), ".24 12 .41; .88 19 .33; 2.12 16 .25; 3.21 14 .25; 4.35 19 .35; 5.67 11 .22; 6.48 7 .34", "wind"),
    "pixel_blush": Theme("Pixel Blush", "A padded console key and a descending pocket-game jingle.",
        "@pixel_blush", "0 rubber 62 .32 21; 8 triangle 77 .55 54; 78 chip 72 .39 51; 143 triangle 69 .43 96",
        "chip", 53, (0,4,7,9), ".18 19 .36; .54 16 .31; 1.11 12 .35; 2.66 16 .27; 4.16 14 .34; 4.83 11 .27; 6.54 7 .29", "air"),
    "ink_mischief": Theme("Ink & Mischief", "A pen taps twice on the drawing board and a playful pluck slips out of an envelope.",
        "@ink_mischief", "0 stock 57 .38 20; 20 paper 64 .26 49; 54 harp 66 .56 74; 135 koto 73 .42 97",
        "harp", 50, (0,4,7,9), ".23 16 .46; .54 23 .23; 1.33 19 .32; 2.81 12 .3; 4.40 14 .36; 5.01 11 .26; 6.57 7 .34", "paper"),
    "koi_garden": Theme("Koi Garden", "An ivory key touches lacquer. A droplet ripples into a garden chime.",
        "@koi_garden", "0 porcelain 71 .51 84; 22 bead 66 .32 48; 133 furin 78 .28 113; 146 felt 66 .36 117",
        "koto", 47, (0,7,10,14), ".31 19 .38; 1.48 26 .21; 2.05 22 .25; 3.37 14 .28; 4.53 17 .35; 5.92 12 .27; 6.69 10 .31", "garden"),
    "noir_studio": Theme("Noir Studio", "Lens detent, shutter release and a close felt piano.",
        "@noir_studio", "0 shutter 61 .61 26; 19 felt 62 .60 109; 145 felt 69 .46 137",
        "felt", 43, (0,7,10,14), ".30 19 .48; 1.08 14 .32; 2.89 10 .42; 4.54 12 .41; 6.39 7 .39", "film"),
    "aura": Theme("Aura", "Suspended glass harmonics and a climbing pair of droplets.",
        "@aura", "0 glass 76 .64 86; 63 water 83 .33 71; 143 glass 88 .27 124",
        "veil", 52, (0,7,11,14), ".18 14 .43; 1.88 19 .29; 3.28 26 .34; 4.25 23 .32; 6.23 19 .45", "air"),
    "oxblood": Theme("Oxblood", "A leather clasp, silver chain and low strings.",
        "@oxblood", "0 felt 53 .60 104; 14 silver 69 .40 74; 150 harp 65 .52 146",
        "harp", 41, (0,3,7,14), ".42 12 .47; 1.78 15 .39; 2.31 19 .26; 4.10 14 .44; 5.28 10 .32; 6.34 7 .40", "hall"),
    "archive": Theme("Archive", "A paper shuffle with a wooden date stamp and a folding page.",
        "@archive", "0 paper 63 .58 64; 73 wood 55 .57 47; 118 felt 67 .52 113",
        "bamboo", 46, (0,4,9,14), ".32 16 .54; 1.65 12 .34; 2.05 9 .34; 3.42 14 .41; 5.11 16 .39; 6.57 21 .32", "paper"),
    "afterimage": Theme("Afterimage", "A rising scan with a short octave echo.",
        "@afterimage", "0 triangle 66 .60 67; 76 chip 73 .43 66; 145 triangle 78 .36 105",
        "triangle", 42, (0,5,7,10), ".14 12 .42; .67 19 .35; 1.35 22 .28; 2.91 17 .36; 4.26 12 .43; 4.77 19 .36; 6.56 10 .40", "current"),
    "milk_and_honey": Theme("Milk and Honey", "A honey drop against warm porcelain and soft keys.",
        "@milk_and_honey", "0 water 68 .57 74; 19 porcelain 72 .36 91; 123 felt 76 .51 122",
        "felt", 48, (0,4,7,9), ".23 16 .51; 1.14 19 .32; 2.21 21 .34; 3.47 16 .40; 5.13 12 .49; 6.58 9 .34", "breeze"),
    "titanium": Theme("Titanium", "A spring-loaded dial followed by a brushed silver ping.",
        "@titanium", "0 relay 58 .63 29; 8 silver 72 .41 94; 109 signal 65 .48 99",
        "signal", 45, (0,7,12,14), ".36 19 .39; 1.57 14 .31; 2.77 12 .44; 4.18 7 .37; 5.56 14 .33; 6.91 12 .31", "machine"),
    "blush_index": Theme("Blush Index", "A satin snap and a pair of tiny heart charms.",
        "@blush_index", "0 silk 62 .40 75; 15 silver 73 .62 69; 126 bell 80 .34 104",
        "bell", 49, (0,4,7,14), ".40 12 .44; 1.41 19 .34; 2.11 16 .31; 3.46 21 .37; 4.59 19 .33; 6.74 14 .41", "felt"),
    "rift": Theme("RIFT", "A crystalline tap and a pair of ascending glass notes over a suspended twilight chord.",
        "0 felt 52 .56 19; 3 prism 64 .64 32; 20 prism 71 .13 25",
        "0 prism 64 .66 105; 27 prism 71 .31 97; 132 prism 76 .36 137",
        "prism", 40, (0,7,12,15,21), ".31 24 .34; .40 31 .14; 1.14 26 .24; 2.57 19 .27; 3.35 21 .18; 4.37 22 .21; 4.46 29 .10; 5.28 17 .23; 6.6 19 .28; 7.23 14 .16", "twilight"),
    "wildcard": Theme("Wild Card", "Card stock, a riffled deck and coins on felt. A small court band plays by candle light.",
        "@troupe", "@troupe"),
    "graffiti": Theme("Graffiti", "A spray can, a marker and a tin of caps. The crew on the wall hums a slow, dusty beat.",
        "@troupe", "@troupe"),
    "switchboard": Theme("Switchboard", "Brass plugs, bakelite keys and relays on an operator's desk. A small hotel trio plays while you hold.",
        "@troupe", "@troupe"),
    "papercraft": Theme("Papercraft", "A crisp fold and a quiet ink stamp. Silk strings answer a wind chime.",
        "0 crease 64 .36 18; 7 stock 57 .81 16; 18 stock 68 .26 12; 22 silkstring 62 .31 20",
        "0 crease 62 .21 26; 12 silkstring 62 .58 91; 99 silkstring 69 .42 110; 128 furin 74 .27 131",
        "silkstring", 50, (0,7,12,15), ".27 12 .35; .58 19 .21; 1.29 17 .24; 2.36 15 .28; 2.64 12 .24; 3.29 7 .25; 4.27 7 .26; 4.56 10 .20; 5.34 14 .26; 6.41 17 .17; 6.59 14 .18; 7.32 12 .24", "washi"),
    "ghostlight": Theme("Ghostlight", "A tiny spirit stirs the lantern glass. A velvet shutter catches a second, fading reflection.",
        "0 iris 56 .38 13; 3 felt 55 .61 18; 7 wisp 67 .51 30",
        "0 wisp 67 .73 114; 17 veil 55 .41 95; 115 wisp 74 .67 128; 204 glint 79 .16 99",
        "wisp", 43, (0,7,12,15,21), ".33 19 .26; .55 26 .17; 1.27 24 .19; 2.86 15 .25; 3.37 21 .12; 4.37 14 .23; 4.59 21 .14; 5.30 19 .20; 6.59 12 .24; 7.49 14 .14", "spirit"),
    "drift": Theme("Drift", "A cushioned tap, two clear notes for an incoming message and a suspended electric piano loop.",
        "0 rubber 53 .64 15; 4 beacon 64 .5 21; 9 felt 71 .29 24",
        "0 felt 57 .45 69; 8 beacon 64 .59 90; 102 rhodes 71 .55 109; 164 pearl 76 .15 75",
        "rhodes", 45, (0,7,11,14,21), ".15 19 .33; .66 23 .28; 1.47 26 .29; 2.15 21 .31; 3.65 14 .2; 4.15 16 .34; 4.72 19 .21; 5.48 26 .18; 6.23 21 .33; 7.58 19 .19", "air"),
    "murmur": Theme("Murmur", "A knock on bone and a drop of water. Ravens answer from the trees over a low, breathing drone.",
        "@night", "@night"),
    "thorn": Theme("Thorn", "An iron latch falls shut and a chain settles. A church organ and one far bell hold a cold chord.",
        "@night", "@night"),
    "vesper": Theme("Vesper", "A dry beat of moth wings and a worn music box, playing in minor over a dusty harmonium.",
        "@night", "@night"),
    "seam": Theme("Seam", "Brass teeth close and a stud snaps home. Something growls under low, distorted strings.",
        "@night", "@night"),
    "void": Theme("Void", "Thick glass cracks, falls and mends. Something very large calls from the dark behind it.",
        "@void", "@void"),
    "paradox": Theme("Paradox", "The hand comes off the clock and cuts the air like glass. Film stretches and pops, and a musical box keeps losing its place.",
        "@paradox", "@paradox"),
    "mono": Theme("MONO", "Brushed metal with a low cushioned tap, paired notes for messages and a quiet suspended chord.",
        "0 rubber 54 .68 15; 2 beacon 71 .58 14; 5 felt 61 .32 26",
        "0 felt 63 .29 34; 4 beacon 71 .72 69; 106 rhodes 78 .6 91; 111 crystal 83 .08 56",
        "rhodes", 47, (0,7,10,14,17), ".20 19 .36; .96 14 .26; 1.35 22 .23; 2.94 17 .23; 3.39 19 .19; 4.25 17 .26; 4.96 12 .27; 5.32 20 .21; 6.81 15 .28; 7.56 12 .14", "graphite"),
    "frequency": Theme("Frequency", "A soft switch and a muted electric piano answer each other over a slow vinyl loop.",
        "0 rubber 50 .54 14; 3 felt 54 .73 19; 9 rhodes 66 .22 21",
        "0 felt 57 .57 41; 6 rhodes 64 .68 85; 109 rhodes 71 .54 103; 115 synth 61 .22 93",
        "rhodes", 45, (0,7,11,14,19), ".10 16 .40; .60 19 .22; .85 23 .34; 1.61 14 .19; 2.10 16 .27; 3.10 11 .18; 4.10 16 .31; 4.60 19 .26; 4.85 26 .26; 5.60 23 .24; 6.11 19 .19; 7.12 14 .13", "vinyl"),
    "chroma": Theme("CHROMA", "A bead of liquid glass taps the surface. Two crystal notes signal a message over a quiet electric piano loop.",
        "0 felt 52 .56 16; 3 bead 64 .73 21; 9 crystal 71 .29 25",
        "0 bead 64 .48 39; 3 crystal 68 .63 83; 112 crystal 75 .56 103; 119 felt 63 .32 84",
        "rhodes", 44, (0,7,11,14,19), ".26 16 .32; .73 19 .19; 1.55 23 .28; 2.51 14 .21; 3.48 11 .16; 4.27 14 .25; 4.76 18 .22; 5.55 21 .30; 6.45 14 .17; 7.38 11 .13", "liquid"),
    "typeset": Theme("TYPESET", "A typebar meets soft paper. A carriage bell answers a pair of felt piano notes.",
        "0 keycap 56 .61 13; 4 stock 56 .46 17; 7 felt 52 .73 27; 25 keycap 51 .28 10",
        "0 stock 63 .18 16; 4 felt 64 .82 97; 36 keycap 51 .16 13; 126 rhodes 71 .62 124; 130 ringer 83 .075 60",
        "felt", 45, (0,7,12,16,23), ".23 19 .34; .62 23 .25; 1.41 28 .14; 2.11 16 .32; 2.47 19 .22; 3.43 14 .19; 4.23 18 .32; 4.62 21 .25; 5.41 26 .14; 6.11 14 .31; 6.47 18 .20; 7.42 11 .17", "press"),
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
    "prism": ((1,1,1),(1.009,.33,.93),(2.01,.18,.68),(3.008,.08,.39)),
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
    "bead": ((1,1,1),(2.02,.18,.49),(3.22,.06,.32)),
    "pool": ((1,1,1),(1.98,.18,.65),(2.86,.08,.26)),
    "crystal": ((1,1,1),(1.006,.38,.93),(2.36,.19,.60),(3.44,.087,.42),(4.72,.032,.29)),
    "sonar": ((1,1,1),(2,.14,.73)),
    "beacon": ((1,1,1),(2,.18,.75),(3,.055,.41)),
    "servo": ((1,1,1),(2,.47,.90),(3,.28,.75),(5,.11,.48)),
    # Contact modes decay quickly while the walnut case and brass barrel ring.
    "keycap": ((1,1,1),(1.82,.56,.71),(3.17,.32,.54),(6.2,.16,.31)),
    "socket": ((1,.73,.77),(1.53,.81,1),(2.91,.40,.49),(4.86,.20,.28)),
    "ringer": ((1,1,1),(1.006,.51,.93),(2.02,.22,.54),(2.69,.13,.48)),
    "iris": ((1,.78,1),(2.37,.32,.61),(4.08,.21,.32)),
    "wisp": ((1,1,1),(.995,.33,.88),(2.004,.13,.48),(3,.058,.36)),
    "glint": ((1,1,1),(1.502,.22,.73),(2.407,.16,.56),(3.75,.08,.29)),
    "cap": ((1,.77,1),(1.68,.54,.66),(3.47,.37,.39),(5.89,.27,.25)),
    "pellet": ((1,.72,.60),(1.89,.60,1),(2.76,.51,.58),(4.85,.25,.30),(7.06,.13,.24)),
    "kick": ((1,1,1),(2,.27,.53),(3.1,.10,.32)),
    "stock": ((1,.65,1),(1.38,.42,.70),(2.58,.22,.57),(4.96,.17,.38)),
    "silkstring": ((1,1,1),(2.001,.51,.69),(3.006,.32,.51),(4.01,.17,.40),(6.03,.08,.21)),
    "furin": ((1,1,1),(1.004,.46,.91),(2.74,.15,.51),(4.21,.05,.33)),
    # One zipper tooth: a small die-cast scoop, bright and quickly gone.
    "tooth": ((1,.8,1),(2.31,.52,.62),(3.89,.31,.41),(5.6,.15,.27)),
}
# Smooth bandpass noise for contacts, woven materials, leaves and paper.
FRICTION = {
    "deck": (220,1900,.34), "rubber": (170,1120,.18),
    "clock": (450,2450,.39), "relay": (260,2100,.47), "needle": (510,2400,.36),
    "wood": (180,1320,.16), "bamboo": (360,1900,.14), "driftwood": (150,1220,.21),
    "paper": (550,3500,.92), "silk": (280,2600,.95), "shutter": (410,2950,.86),
    "seed": (470,2400,.74), "servo": (300,1720,.22), "koto": (440,2850,.12),
    "keycap": (260,1840,.48), "socket": (670,3230,.52), "iris": (470,2860,.89),
    "braid": (160,1150,.88), "wisp": (280,1030,.044),
    "bead": (500,1890,.056), "pool": (180,1130,.075),
    "cap": (360,2540,.51), "pellet": (810,3670,.44),
    "stock": (420,2060,.69), "silkstring": (560,2400,.058),
    "tooth": (900,4200,.36), "twill": (240,1700,.9),
}


def seed_for(text):
    return int.from_bytes(sha256(text.encode()).digest()[:8], "big")


def filtered_noise(n, low, high, rng):
    freq = np.fft.rfftfreq(n, 1 / RATE)
    weight = np.minimum(1, (freq / low) ** 2) / (1 + (freq / high) ** 6)
    noise = np.fft.irfft(np.fft.rfft(rng.normal(size=n)) * weight, n=n)
    return noise / max(np.std(noise), 1e-6)


def stroke(kind, t, decay, rng):
    # A nozzle holds pressure, while paper fibres give way in small clusters.
    u = np.clip(t / (3.25*decay), 0, 1)
    if kind in ("aerosol","nozzle"):
        # Roll off the hiss when the nozzle is the main sound. Retain the
        # fine mist on distant accents under the train and cap movements.
        jet, spray = (3000,3700) if kind=="nozzle" else (3400,4900)
        stream = filtered_noise(len(t),740,jet,rng)
        mist = filtered_noise(len(t),2250,spray,rng)
        pressure = np.interp(u,np.linspace(0,1,12),rng.uniform(.79,1,12))
        valve = np.minimum(1,u*19) * np.minimum(1,(1-u)*5)
        return valve**2 * pressure * ((.66-.29*u)*stream + .19*mist)
    count = max(7,round(decay*525))
    grain = np.interp(u,np.linspace(0,1,count),rng.uniform(.12,1,count))
    rub = filtered_noise(len(t),310,1560,rng)
    crackle = filtered_noise(len(t),1320,4200,rng)
    bend = np.interp(u,[0,.18,.38,.69,.84,1],[0,.63,.31,1,.46,0])
    return bend * ((.35+.38*grain)*rub + .68*grain**3*crackle)


def voice(kind, midi, decay, rng):
    # Keep the ring's natural release for five time constants, then taper to zero.
    t = np.arange(max(2, round(5 * decay * RATE))) / RATE
    if kind in ("aerosol","nozzle","crease"):
        return stroke(kind,t,decay,rng)
    hz = 440 * 2 ** ((midi - 69) / 12)
    attack = {"flute":.039, "veil":.065, "organ":.042, "felt":.005, "rhodes":.007,
              "sonar":.010, "signal":.012, "silk":.012, "paper":.006, "porcelain":.006, "beacon":.007,
              "keycap":.0014,"socket":.0011,"iris":.0016,"braid":.009,
              "ringer":.006,"glint":.006,"wisp":.011,
              "bead":.0028,"pool":.006,"crystal":.005,
              "cap":.0009,"pellet":.00075,"stock":.0015,"silkstring":.002,"furin":.007,
              "tooth":.0011,"twill":.008}.get(kind, .0032)
    bend = {"water":.39, "servo":-.22, "rubber":.18, "deck":.12, "koto":.032,
            "sonar":.024, "shutter":.07, "porcelain":-.03, "beacon":-.115,
            "keycap":.12,"socket":.038,"iris":.15,"wisp":-.085,
            "cap":.20,"pellet":.036,"stock":.27,"kick":1.1,"silkstring":.023}.get(kind, 0.)
    phase = 2 * np.pi * hz * (t + bend * .026 * (1 - np.exp(-t/.026)))
    if kind in ("bead", "pool"):
        # Small bubbles pinch off and rise in pitch. Merging droplets settle
        # into a lower resonance. Integrate both glides for continuous phase.
        shift, duration = (-.46, .016) if kind=="bead" else (.58, .033)
        phase += 2*np.pi*hz*shift*duration * (1 - np.exp(-t/duration))
    if kind in ("rhodes", "veil", "flute", "synth"):
        phase += .0015 * hz * (1 - np.cos(2 * np.pi * 3.7 * t)) / 3.7
    if kind=="wisp":
        phase += .0008*hz*np.sin(2*np.pi*2.8*t)*(1-np.exp(-t/.09))
    signal = np.zeros(len(t))
    for ratio, gain, sustain in MODES.get(kind, ()):
        if ratio * hz < 6800:
            signal += gain * np.sin(ratio * phase) * np.exp(-t/(decay*sustain))
    if kind in FRICTION:
        low, high, gain = FRICTION[kind]
        noise = filtered_noise(len(t),low,high,rng)
        if kind in ("paper","silk","seed"):
            noise *= .54 + .46 * np.sin(2*np.pi*(17*t+45*t*t)+.7)**2
        if kind=="braid":
            # The uneven ribbing on a cloth cord speeds up as the cable drops.
            noise *= .34+.66*np.sin(np.pi*(27*t+134*t*t))**4
        if kind=="twill":
            # A thumb drawn across denim: the diagonal ribs pass evenly.
            noise *= .42+.58*np.sin(np.pi*41*t)**2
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


# Each note is (delay, starting Hz, ending Hz, duration, gain).
ATELIER_CLICKS = {
    "lofi_afterhours": [[0, 293, 128, 0.088, 0.174], [0.018, 392, 368, 0.153, 0.052], [0.032, 587, 549, 0.132, 0.026]],
    "crimson_court": [[0, 264, 115, 0.106, 0.184], [0.009, 441, 437, 0.19, 0.054], [0.034, 661, 659, 0.159, 0.027]],
    "gothic_eclipse": [[0, 220, 176, 0.139, 0.16], [0.004, 329, 321, 0.201, 0.079], [0.031, 818, 812, 0.165, 0.027]],
    "sakura_daydream": [[0, 481, 291, 0.082, 0.152], [0.008, 881, 878, 0.161, 0.062], [0.028, 1321, 1308, 0.128, 0.021]],
    "velvet_senpai": [[0, 524, 317, 0.086, 0.122], [0.013, 784, 785, 0.189, 0.061], [0.039, 1173, 1179, 0.136, 0.024]],
    "static_hearts": [[0, 378, 222, 0.074, 0.159], [0.012, 739, 742, 0.118, 0.043], [0.055, 441, 274, 0.084, 0.089]],
    "seaside_reverie": [[0, 360, 190, 0.101, 0.151], [0.017, 587, 591, 0.177, 0.059], [0.043, 883, 887, 0.157, 0.032]],
    "mecha_pulse": [[0, 584, 201, 0.066, 0.167], [0.019, 211, 94, 0.081, 0.122], [0.032, 1130, 1070, 0.103, 0.027]],
    "cozy_breeze": [[0, 258, 130, 0.098, 0.176], [0.007, 659, 651, 0.201, 0.047], [0.021, 987, 985, 0.147, 0.022]],
    "dreem": [[0, 553, 555, 0.232, 0.107], [0.018, 832, 831, 0.224, 0.048], [0.056, 1244, 1245, 0.151, 0.019]],
    "moonveil": [[0, 456, 202, 0.072, 0.126], [0.012, 783, 784, 0.21, 0.066], [0.034, 1568, 1552, 0.142, 0.016]],
    "contact_sheet": [[0, 529, 212, 0.062, 0.174], [0.018, 271, 141, 0.073, 0.135], [0.057, 470, 287, 0.052, 0.059]],
    "glasshouse": [[0, 364, 633, 0.113, 0.132], [0.008, 838, 832, 0.201, 0.042], [0.043, 622, 608, 0.132, 0.029]],
    "deep_current": [[0, 192, 263, 0.133, 0.172], [0.015, 382, 393, 0.199, 0.056], [0.054, 766, 781, 0.117, 0.019]],
    "velvet_hour": [[0, 317, 173, 0.105, 0.157], [0.014, 466, 465, 0.193, 0.071], [0.049, 698, 702, 0.128, 0.023]],
    "arcade_cabinet": [[0, 304, 130, 0.079, 0.177], [0.009, 440, 442, 0.096, 0.069], [0.039, 660, 665, 0.103, 0.044]],
    "paper_district": [[0, 428, 247, 0.071, 0.131], [0.019, 196, 121, 0.103, 0.111], [0.041, 623, 607, 0.085, 0.026]],
    "sample_room": [[0, 508, 284, 0.057, 0.137], [0.013, 294, 183, 0.083, 0.111], [0.033, 1180, 1159, 0.096, 0.023]],
    "night_service": [[0, 244, 128, 0.088, 0.167], [0.032, 358, 157, 0.069, 0.092], [0.048, 552, 552, 0.146, 0.036]],
    "kitty_hotline": [[0, 291, 415, 0.077, 0.133], [0.009, 583, 588, 0.113, 0.058], [0.028, 782, 777, 0.132, 0.038]],
    "chromaforge": [[0, 488, 164, 0.089, 0.16], [0.008, 740, 737, 0.192, 0.058], [0.022, 1109, 1116, 0.15, 0.028], [0.041, 1478, 1479, 0.12, 0.013]],
    "lumen_grove": [[0, 380, 258, 0.101, 0.125], [0.009, 523, 521, 0.192, 0.067], [0.029, 1420, 1394, 0.115, 0.021]],
    "sunstone_relay": [[0, 397, 147, 0.095, 0.143], [0.017, 588, 579, 0.17, 0.074], [0.046, 880, 875, 0.138, 0.025]],
    "pixel_blush": [[0, 418, 352, 0.079, 0.122], [0.008, 696, 700, 0.138, 0.06], [0.037, 525, 522, 0.109, 0.046]],
    "ink_mischief": [[0, 480, 224, 0.062, 0.164], [0.039, 648, 327, 0.063, 0.077], [0.047, 884, 860, 0.089, 0.023]],
    "koi_garden": [[0, 296, 191, 0.09, 0.124], [0.011, 459, 699, 0.099, 0.071], [0.028, 993, 990, 0.198, 0.034]],
    "noir_studio": [[0, 330, 110, 0.06, 0.2], [0.028, 1060, 350, 0.055, 0.07], [0.063, 430, 178, 0.046, 0.13]],
    "aura": [[0, 657, 659, 0.3, 0.1], [0.026, 960, 989, 0.26, 0.047], [0.05, 1320, 1318, 0.21, 0.028]],
    "oxblood": [[0, 236, 146, 0.13, 0.21], [0.01, 880, 880, 0.21, 0.048], [0.02, 1323, 1319, 0.19, 0.017]],
    "archive": [[0, 388, 165, 0.055, 0.13], [0.03, 195, 96, 0.099, 0.19]],
    "afterimage": [[0, 369, 739, 0.06, 0.118], [0.023, 817, 987, 0.086, 0.055], [0.055, 367, 740, 0.09, 0.026]],
    "milk_and_honey": [[0, 340, 528, 0.095, 0.14], [0.032, 780, 812, 0.16, 0.053], [0.044, 1048, 1055, 0.15, 0.03]],
    "titanium": [[0, 540, 127, 0.06, 0.19], [0.012, 238, 134, 0.074, 0.12], [0.024, 1760, 1680, 0.08, 0.032]],
    "blush_index": [[0, 610, 440, 0.08, 0.12], [0.02, 1100, 1108, 0.194, 0.049], [0.047, 1655, 1661, 0.145, 0.023]],
}


# Material, MIDI note, decay (ms), gain. Keep these impacts under the
# pitched key so repeated clicks don't build up a layer of hiss.
ATELIER_CONTACTS = {
    "lofi_afterhours": ("deck", 49, 10, 0.035),
    "crimson_court": ("wood", 47, 12, 0.036),
    "sakura_daydream": ("bamboo", 57, 11, 0.033),
    "velvet_senpai": ("silk", 62, 19, 0.028),
    "seaside_reverie": ("driftwood", 53, 13, 0.04),
    "mecha_pulse": ("socket", 52, 9, 0.028),
    "cozy_breeze": ("driftwood", 49, 15, 0.036),
    "moonveil": ("clock", 56, 8, 0.034),
    "contact_sheet": ("shutter", 58, 11, 0.067),
    "deep_current": ("pool", 51, 11, 0.046),
    "velvet_hour": ("felt", 51, 18, 0.044),
    "arcade_cabinet": ("keycap", 54, 11, 0.027),
    "paper_district": ("paper", 61, 21, 0.053),
    "sample_room": ("silk", 60, 17, 0.041),
    "night_service": ("relay", 48, 13, 0.038),
    "kitty_hotline": ("rubber", 58, 10, 0.037),
    "chromaforge": ("iris", 54, 8, 0.025),
    "lumen_grove": ("seed", 56, 10, 0.04),
    "sunstone_relay": ("relay", 54, 13, 0.031),
    "pixel_blush": ("rubber", 60, 12, 0.031),
    "ink_mischief": ("stock", 60, 9, 0.054),
    "koi_garden": ("porcelain", 64, 21, 0.042),
}


def atelier_click(key, rng):
    notes = ATELIER_CLICKS[key]
    track = np.zeros(round((max(t+d for t,_,_,d,_ in notes)+.025)*RATE))
    for start, low, high, length, gain in notes:
        t = np.arange(round(length*RATE))/RATE
        hz = low*(high/low)**np.minimum(1, t/(length*.48))
        angle = 2*np.pi*np.cumsum(hz)/RATE
        wave = np.sin(angle)
        if low < 600 and key != "milk_and_honey":
            wave = 2/np.pi*np.arcsin(wave)
        envelope = np.exp(np.interp(t, [0,.004,length], np.log([1e-5,gain,1e-5])))
        place(track, wave*envelope, start, 1.)
    if key in ATELIER_CONTACTS:
        kind, midi, decay_ms, level = ATELIER_CONTACTS[key]
        place(track, voice(kind, midi, decay_ms / 1000, rng), 0., level)
    if key in ("noir_studio","archive","titanium","blush_index"):
        paper = key == "archive"
        x = np.linspace(0,1,round(RATE*(.103 if paper else .026)))
        noise = rng.uniform(-.5,.5,len(x))*np.sin(np.pi*x)*(1-x)**1.7
        if paper:
            noise *= .6+.4*np.cos(x*17)
        # Constant-peak bandpass, Q .83, matching the mechanical contact layer.
        w = 2*np.pi*(1540 if paper else 2440)/RATE
        a, b = np.sin(w)/(2*.83), 2*np.cos(w)
        band = np.zeros_like(noise)
        for i in range(2,len(x)):
            band[i] = (a*(noise[i]-noise[i-2])+b*band[i-1]-(1-a)*band[i-2])/(1+a)
        place(track, band, 0, .10 if key=="blush_index" else .27)
    # End the near-silent tail inside the rapid-input cue budget.
    track = track[:round(.210*RATE)]
    track[-882:] *= np.linspace(1,0,882)**2
    track[0] = 0
    return pcm(track,.062,.221)


def cue(score, role, rng):
    if role == "click" and score.startswith("@"):
        return atelier_click(score[1:], rng)
    events = [(float(at)/1000, kind, int(note), float(level), int(ms)/1000)
              for at,kind,note,level,ms in (event.split() for event in score.split(";"))]
    # UI cues end promptly even on rapid pointer gestures.
    last = max(at + (3.6 if role == "click" else 3.4)*decay for at,_,_,_,decay in events)
    track = np.zeros(round(last*RATE))
    for at,kind,note,level,decay in events:
        place(track, voice(kind,note,decay,rng), at, level)
    if role in GESTURE_LEVELS:
        # Brief, progressively darker reflections on the lantern. No delayed
        # retrigger on the fast controls, including when scrubbing a list.
        if role in ("lantern","echo","shutter","open","close") and any(e[1]=="wisp" for e in events):
            source = track.copy()
            place(track,source,.042,.102)
            place(track,np.convolve(source,np.ones(19)/19,"same"),.078,.072)
        tail = round(min(.027,last*.19)*RATE)
        track[-tail:] *= np.linspace(1,0,tail)**2
        return pcm(track,*GESTURE_LEVELS[role])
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
    "twilight": (84,930,.057), "club": (190,1120,.031),
    "spirit": (120,950,.034),
    "liquid": (125,830,.019),
    "graphite": (80,610,.014),
    "metro": (74,400,.036), "washi": (235,1030,.032), "press": (140,710,.018),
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
                             "machine":"synth","deep":"sonar","leaves":"flute",
                             "metro":"rhodes"}.get(theme.room,"veil")
            sound = voice(harmony_voice,theme.root+shift+interval,.68,rng)
            place(track,sound,onset+.026*i,.20/(1+.12*i),True)
    for onset, offset, gain in (entry.split() for entry in theme.score.split(";")):
        sustain = {"flute":.49,"veil":.58,"organ":.63,"chip":.19,"pulse":.19}.get(theme.lead,.32)
        sound = voice(theme.lead,theme.root+int(offset),sustain,rng)
        place(track,sound,float(onset),float(gain),True)
    if theme.room == "metro":
        # Half-time backbeat, swung brushes and a softer pair of rail joints.
        for beat in range(8):
            if beat%2:
                place(track,voice("cap",49,.024,rng),beat+.071,.115,True)
                place(track,voice("silk",54,.045,rng),beat+.081,.14,True)
            else:
                place(track,voice("kick",32,.080,rng),beat+.043,.35,True)
                place(track,voice("felt",41 if beat<4 else 39,.26,rng),beat+.062,.17,True)
            place(track,voice("aerosol",62,.020,rng),beat+.38,.053,True)
        for at in (1.86,2.62,5.87,6.66):
            place(track,voice("kick",32,.065,rng),at,.21,True)
        # A train rolls past once. Both the rush and the axle clacks recede.
        window = np.sin(np.pi*time/LOOP)**6
        track += filtered_noise(len(time),93,720,rng)*window*.034
        for n in range(12):
            at = 1.3+n*.48
            level = .093*window[round(at*RATE)]
            place(track,voice("deck",47,.030,rng),at,level,True)
            place(track,voice("pellet",60,.018,rng),at+.103,level*.62,True)
    elif theme.room == "liquid":
        # The chime from the launcher returns in the spaces between piano notes.
        for at, pitch in ((.25,60),(1.54,67),(3.51,55),(4.27,58),(5.53,65),(7.4,55)):
            place(track,voice("bead",pitch,.046,rng),at,.073,True)
            place(track,voice("crystal",pitch+12,.25,rng),at+.064,.037,True)
    elif theme.room == "press":
        # Two short lines of type and a carriage return between the piano phrases.
        for at,pitch in ((.58,56),(.73,54),(.96,59),(1.72,57),(1.91,53),(4.56,57),(4.69,58),(5.73,53),(5.92,56)):
            place(track,voice("keycap",pitch,.012,rng),at,.059,True)
            place(track,voice("stock",pitch-4,.017,rng),at+.014,.031,True)
        for at in (3.50,7.50):
            place(track,voice("crease",55,.045,rng),at,.035,True)
            place(track,voice("ringer",76,.122,rng),at+.13,.026,True)
    elif theme.room == "washi":
        for at,pitch,gain in ((.42,81,.051),(1.17,77,.040),(3.83,74,.042),(5.66,76,.050),(7.71,69,.061)):
            place(track,voice("furin",pitch,.36,rng),at,gain,True)
        for at in (.12,3.56,5.85):
            place(track,voice("crease",60,.065,rng),at,.048,True)
            place(track,voice("crease",60,.045,rng),at+.17,.032,True)
    elif theme.room == "spirit":
        # Reversed, fading glimmers inhale into the two lantern phrases.
        for at, pitch in ((.33,62),(2.86,58),(4.37,57),(6.59,55)):
            breath = voice("veil",pitch,.23,rng)[::-1]
            place(track,breath,(at-len(breath)/RATE)%LOOP,.14,True)
            place(track,voice("glint",pitch+12,.26,rng),at+.095,.043,True)
    elif theme.room == "vinyl":
        for beat in range(8):
            place(track, voice("felt",32 if beat%2==0 else 39,.08,rng),beat+.03,.29,True)
            place(track, voice("silk",61,.043,rng),beat+.655,.17 if beat%2 else .10,True)
    elif theme.room == "club":
        # Plucked bass and quiet snare brushes, slightly behind the beat.
        for beat, pitch in enumerate((41,48,45,43,36,43,40,46)):
            place(track,voice("harp",pitch,.19,rng),beat+.05,.23,True)
            place(track,voice("silk",62,.069,rng),beat+.68,.08 if beat%2 else .04,True)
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
    if theme.room in ("exchange","spirit","metro","washi","press","liquid","graphite"):
        return pcm(track,.047,.20)
    return pcm(track,.072,.255)


def wav_bytes(samples, rate=RATE):
    buffer = io.BytesIO()
    with wave.open(buffer,"wb") as output:
        output.setparams((1,2,rate,0,"NONE","not compressed"))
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
    "arrive": [(0,0,.11,.97,.20,-.2),(7,.085,.11,.97,.18,.2),(12,.17,.11,.97,.16,-.1),
               (7,.29,.52,.90,.30,0),(14,.35,.48,.95,.18,.3)],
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


# RIFT's opening chord follows the preview's three staggered glass partials.
# Transpose it with the panel, with a quieter return on longer transitions.
RIFT_PITCH = {
    "open": 1., "close": .84, "focus": 1.12, "select": 1., "travel": .68,
    "shift": 1.24, "back": .93, "on": 1.50, "off": .75, "shutter": 1.06,
}


# Starfall keeps RIFT's E/B glass sound. Each journey has a musical direction:
# the chart opens upwards, the star falls past, the catch rings, and the
# upward draw of the portal resolves into a low, suspended arrival chord.
# Length, active RMS and (onset, pitch in Hz, gain, attack, decay) voices.
STARFALL = {
    "starmap": (.74, .0125, (
        (0,    165, .78, .014, .17), (.026, 330, .53, .009, .12),
        (.084, 494, .45, .007, .13), (.156, 741, .27, .007, .12),
        (.248, 988, .14, .012, .11))),
    "comet": (.59, .010, (
        (.025, 988, .13, .007, .061), (.093, 741, .19, .006, .081),
        (.175, 659, .26, .008, .075), (.248, 494, .26, .013, .099))),
    "catch": (.47, .014, (
        (0,    247, .48, .005, .045), (.008, 659, .42, .005, .074),
        (.061, 988, .24, .004, .090), (.091, 1318, .074, .007, .069))),
    "warp": (.98, .017, (
        (0, 123.5, .67, .014, .18), (.044, 185, .27, .023, .24),
        (.55,   82, .68, .009, .105), (.59, 165, .42, .021, .097))),
    "arrival": (.86, .010, (
        (0, 164.8, .82, .020, .18), (.018, 247, .54, .026, .19),
        (.050, 370, .34, .038, .18), (.102, 494, .20, .013, .16),
        (.220, 659, .11, .016, .14))),
}


def starfall_phrase(key):
    duration, rms, voices = STARFALL[key]
    t = np.arange(round(duration*RATE))/RATE
    track = np.zeros_like(t)
    for at, hz, gain, attack, decay in voices:
        age = np.maximum(0, t-at)
        phase = 2*np.pi*hz*age
        # A slightly detuned second mode and two short glass overtones.
        body = np.sin(phase) + .26*np.sin(1.004*phase)
        edge = .19*np.sin(2.013*phase) + .076*np.sin(3.054*phase)
        track += gain*(1-np.exp(-age/attack))**2*np.exp(-age/decay)*(
            body + edge*np.exp(-age/(decay*.45)))

    if key in ("comet", "warp"):
        # Integrate the sweep so the pitch remains continuous on the pass.
        passing = key == "comet"
        u = np.clip(t/(.34 if passing else .59), 0, 1)
        sweep = 715-390*u*u*(3-2*u) if passing else 92*4**(u*u)
        phase = 2*np.pi*np.cumsum(sweep)/RATE
        air = filtered_noise(len(t), 200, 1700 if passing else 720,
                             np.random.default_rng(seed_for(key)))
        track += np.sin(np.pi*u)**2 * (.21*np.sin(phase) + .09*np.sin(1.5*phase) + .043*air)

    # A few early reflections give the glass a spacious, brief release.
    dry = track.copy()
    for delay, gain in ((.041,.11), (.073,.082), (.124,.066), (.183,.047)):
        place(track,dry,delay,gain)
    track *= np.sin(.5*np.pi*np.clip((t[-1]-t)/.094,0,1))**2
    return pcm(track, rms, .058)


def rift_phrase(key, step=0):
    if key in STARFALL:
        return starfall_phrase(key)
    ratio = (1.,1.125,1.2,1.5,1.667,2.)[step] if key=="select" else RIFT_PITCH[key]
    length = {"focus":.14, "select":.18, "shutter":.20, "travel":.70, "shift":.60}.get(key,.49)
    track = np.zeros(round((length+.06)*RATE))
    t = np.arange(round(length*RATE))/RATE
    # Exponential pitch glide towards a slightly sharp ringing edge.
    ramp = np.log(1.009)/.1
    cycles = np.expm1(np.minimum(t,.1)*ramp)/ramp + np.maximum(0,t-.1)*1.009
    attack = min(length*.1,.018)
    for i, (hz, level) in enumerate(((331,.037),(495,.017),(996,.005))):
        envelope = np.exp(np.interp(t,(0,attack,length),np.log((1e-5,level,1e-5))))
        place(track,np.sin(2*np.pi*hz*ratio*cycles)*envelope,.027*i,1.)
    if key in ("travel","shift"):
        place(track,track.copy(),.122,.29)
    if key == "shutter":
        place(track,voice("shutter",57,.028,np.random.default_rng(42)),.017,.022)
    return pcm(track,.010 if key in ("focus","select") else .021,.086)


# Match repeated gestures by active energy. Leave more headroom for hover
# than for deliberate actions and keep the message easily distinguishable.
GESTURE_LEVELS = {
    "slide":(.010,.046), "grid":(.018,.084),
    "wake":(.0080,.037), "peek":(.0045,.022), "fan":(.0085,.040), "arrive":(.013,.058),
    "focus":(.008,.038), "land":(.024,.108), "snap":(.017,.078), "select":(.013,.061), "rewind":(.012,.059),
    "on":(.019,.088), "off":(.017,.083), "open":(.019,.090), "close":(.018,.087),
    "mark":(.021,.095), "patch":(.022,.099), "shutter":(.022,.096), "pin":(.019,.079),
    "lantern":(.020,.090), "echo":(.019,.085),
    "pick":(.018,.080), "apply":(.021,.094),
    "talk":(.013,.060), "purr":(.013,.058), "dizzy":(.013,.060),
    "frequency_click":(.045,.162), "frequency_message":(.048,.179),
    "frequency_focus":(.009,.038), "frequency_select":(.012,.052),
    "frequency_open":(.018,.081), "frequency_close":(.018,.079),
    "frequency_apply":(.020,.086), "frequency_snap":(.016,.070),
    "frequency_on":(.018,.081), "frequency_off":(.017,.076),
    "frequency_send":(.018,.078), "frequency_travel":(.020,.090),
    "frequency_reset":(.017,.075), "frequency_needle":(.017,.075),
    "frequency_arrive":(.013,.058),
    "sweep":(.013,.060), "turn":(.0070,.034),
    "chroma_click":(.047,.158), "chroma_message":(.049,.177),
    "spray":(.017,.084), "shake":(.018,.092), "stamp":(.022,.096),
    "fold":(.017,.081), "flight":(.019,.090), "travel":(.020,.092),
    "material_click":(.032,.143), "material_message":(.042,.170),
}

MATERIAL_SCORES = {
    "papercraft":{
        "focus":"0 stock 61 .53 11; 2 crease 60 .21 12",
        "wake":"0 crease 59 .34 34; 40 stock 60 .34 14; 74 paper 60 .24 22",
        "arrive":"0 crease 60 .40 60; 70 stock 58 .32 16; 120 furin 72 .26 170; 252 furin 76 .18 190",
        "open":"0 crease 62 .50 35; 16 stock 53 .53 21; 63 crease 63 .31 21; 81 silkstring 62 .39 51",
        "close":"0 crease 59 .58 27; 35 stock 51 .54 25; 64 stock 58 .22 12; 68 felt 50 .35 24",
        "on":"0 stock 60 .42 15; 9 silkstring 62 .41 49; 58 silkstring 69 .29 52",
        "off":"0 silkstring 62 .43 38; 40 crease 62 .34 19; 56 stock 55 .56 17",
        "fold":"0 crease 64 .52 31; 23 stock 53 .46 19; 54 crease 64 .39 17; 76 stock 60 .37 11",
        "stamp":"0 crease 60 .26 16; 9 wood 47 .62 29; 11 stock 53 .45 22; 13 rubber 44 .50 35; 74 stock 65 .15 15; 79 furin 74 .19 77",
        "flight":"0 crease 59 .51 37; 17 stock 53 .41 21; 75 crease 61 .32 25; 132 crease 63 .38 30; 155 stock 58 .21 17; 231 crease 64 .22 24; 262 furin 69 .20 90",
        "travel":"0 crease 59 .38 38; 23 silkstring 50 .58 95; 98 silkstring 57 .45 101; 156 silkstring 62 .39 106; 258 furin 69 .24 122; 339 furin 74 .15 115",
    },
    "ghostlight":{
        "focus":"0 felt 58 .69 14; 4 wisp 67 .38 21",
        "wake":"0 felt 52 .30 18; 14 iris 52 .24 18; 34 wisp 60 .40 80",
        "arrive":"0 iris 50 .34 22; 34 iris 53 .22 16; 80 wisp 55 .42 150; 150 veil 62 .34 170; 236 wisp 62 .34 160; 330 wisp 67 .22 150",
        "open":"0 iris 55 .37 16; 5 wisp 62 .66 74; 48 glint 74 .21 77",
        "close":"0 wisp 62 .36 52; 29 iris 49 .35 14; 46 felt 55 .58 36",
        "on":"0 iris 58 .28 13; 7 wisp 62 .65 48; 65 wisp 67 .48 62",
        "off":"0 wisp 67 .51 42; 51 wisp 55 .55 57; 58 felt 55 .37 34",
        "shutter":"0 iris 60 .77 13; 5 keycap 53 .50 17; 38 iris 48 .83 18; 43 felt 50 .52 28; 56 wisp 67 .17 65",
        "lantern":"0 iris 50 .28 18; 11 wisp 55 .66 139; 77 veil 62 .56 147; 154 glint 74 .18 127; 187 wisp 67 .34 115",
        "echo":"0 wisp 67 .67 87; 23 glint 79 .15 65; 121 wisp 62 .40 92; 242 wisp 67 .23 110; 367 veil 62 .20 103",
    },
}


def material_score(theme, key, step):
    if key!="select":
        return MATERIAL_SCORES[theme][key]
    if theme=="papercraft":
        pitch=(57,60,62,65,67,69)[step]
        return f"0 stock {56+step} .54 13; 4 crease 60 .26 17; 13 silkstring {pitch} .34 29"
    pitch=(55,58,62,65,67,70)[step]
    return f"0 iris 55 .26 12; 4 felt 55 .52 16; 6 wisp {pitch} .53 31"


def world_phrase(theme, key, step=0):
    rng = np.random.default_rng(seed_for(f"{theme}/{key}/{step}"))
    return cue(material_score(theme,key,step),key,rng)


PRESS_ACTIONS = {
    "open": "0 stock 55 .43 21; 9 crease 62 .43 39; 47 paper 59 .15 17; 98 felt 64 .54 49",
    "wake": "0 paper 59 .26 20; 26 stock 58 .40 15; 34 wood 48 .22 16",
    "arrive": "0 wood 46 .34 24; 46 stock 56 .42 18; 92 paper 60 .26 60; 190 stock 58 .44 18; 198 porcelain 74 .18 90",
    "close": "0 crease 55 .37 32; 66 stock 52 .54 20; 72 wood 48 .42 20; 75 felt 45 .64 37",
    "pin": "0 stock 61 .49 13; 5 socket 66 .25 12; 8 keycap 52 .69 16; 34 porcelain 76 .27 40",
    "fold": "0 paper 59 .25 22; 22 crease 57 .45 49; 119 stock 58 .40 22; 127 rubber 47 .45 30",
}

# Keep fast swipes quieter and shorter than the landing sounds.
DRIFT_ACTIONS = {
    "open": "0 silk 62 .26 28; 2 rubber 52 .35 16; 12 rhodes 64 .53 42; 59 beacon 71 .30 40",
    "close": "0 beacon 69 .38 28; 23 felt 64 .58 39; 52 rubber 52 .39 25",
    "slide": "0 silk 62 .42 16; 10 felt 64 .34 16; 22 rubber 52 .37 12",
    "grid": "0 felt 57 .45 24; 19 rubber 52 .30 21; 31 beacon 64 .56 25; 64 rhodes 73 .43 40",
    # Barely there: a fingertip on a card, the stack opening, and a place name.
    "peek": "0 silk 66 .30 9; 3 felt 71 .42 13",
    "fan": "0 silk 57 .22 12; 26 silk 61 .26 12; 52 silk 64 .30 13; 78 felt 69 .34 22",
    "arrive": "0 veil 52 .26 150; 12 rhodes 64 .34 150; 128 rhodes 71 .30 170; 262 beacon 76 .16 190",
}

# A major ninth over A. Rubber switches and felt keep the mechanical attack
# short, while each record position plays one note of the same chord.
FREQUENCY_ACTIONS = {
    "focus":"0 felt 57 .70 14; 4 rubber 62 .48 10",
    "open":"0 rubber 50 .64 15; 6 synth 45 .53 68; 13 rhodes 57 .51 53; 52 rhodes 64 .44 62; 95 rhodes 71 .26 86",
    "close":"0 rhodes 64 .38 41; 36 felt 57 .59 48; 43 kick 45 .65 24; 61 rubber 50 .35 14",
    "on":"0 rubber 54 .69 15; 5 rhodes 57 .65 35; 52 rhodes 64 .42 55",
    # The light needle settles on the groove, then the low string answers.
    "needle":"0 felt 69 .34 11; 22 rubber 50 .42 16; 34 synth 45 .40 96; 46 rhodes 57 .46 88; 104 rhodes 64 .30 112",
    "off":"0 rhodes 64 .56 29; 32 felt 57 .76 42; 47 rubber 54 .54 16",
    "snap":"0 rubber 54 .80 12; 7 kick 45 .45 25; 9 felt 57 .42 23",
    "send":"0 felt 52 .52 29; 8 rhodes 61 .63 47; 67 synth 68 .58 61",
    "travel":"0 synth 45 .45 159; 12 rhodes 57 .70 93; 84 rhodes 61 .51 87; 161 rhodes 68 .39 164",
    "apply":"0 kick 45 .48 41; 8 rhodes 57 .66 59; 31 rhodes 61 .45 81; 65 rhodes 68 .40 101",
    "reset":"0 rhodes 64 .47 44; 32 rhodes 61 .49 31; 77 felt 57 .70 46; 83 kick 45 .47 29",
    # The deck finds the new station: two soft notes and a long synth answer.
    "arrive":"0 felt 57 .30 18; 40 rubber 50 .30 16; 92 rhodes 57 .34 90; 190 rhodes 64 .30 110; 300 synth 71 .16 150",
}


def frequency_phrase(key, step=0):
    if key == "select":
        pitch = (52, 57, 59, 61, 64, 68)[step]
        score = f"0 rubber 52 .47 10; 4 rhodes {pitch} .64 25; 8 felt {pitch+12} .27 16"
    else:
        score = FREQUENCY_ACTIONS[key]
    return cue(score, "frequency_"+key, np.random.default_rng(seed_for(f"frequency/{key}/{step}")))


# Chroma's menu separates in a rising cascade, then flows back into one
# drop. The six actions and five swatches share the same pentatonic scale.
CHROMA_ACTIONS = {
    "open": "0 pool 51 .52 31; 16 bead 56 .73 36; 52 bead 63 .46 31; 96 bead 70 .25 27; 107 crystal 75 .22 65",
    "close": "0 crystal 68 .22 32; 24 pool 63 .45 32; 61 pool 56 .73 39; 77 felt 44 .32 44",
    "on": "0 bead 63 .57 26; 32 crystal 68 .41 38",
    "off": "0 crystal 63 .38 21; 28 pool 56 .67 32",
    "focus": "0 bead 65 .46 13; 5 crystal 70 .22 18",
    "pick": "0 bead 68 .68 32; 28 bead 75 .33 19; 36 crystal 75 .28 40",
    # The string of drops leaves the swatch. "land" answers when it arrives.
    "apply": "0 crystal 56 .24 110; 8 bead 60 .44 24; 54 bead 63 .40 22; 101 bead 68 .35 20; 149 bead 70 .27 18; 196 bead 75 .18 16",
    "land": "0 pool 49 .74 52; 11 bead 63 .40 30; 24 crystal 68 .30 112; 61 bead 70 .27 24; 112 crystal 75 .17 118; 119 bead 77 .14 20",
    "snap": "0 pool 58 .30 14; 6 bead 56 .74 25; 44 bead 66 .33 17; 83 bead 73 .18 14",
    "pin": "0 bead 56 .37 22; 12 felt 51 .64 15; 24 crystal 75 .43 35",
    "arrive": "0 veil 44 .31 144; 19 bead 56 .39 52; 117 crystal 63 .36 141; 221 crystal 70 .24 147",
}


def chroma_phrase(key, step=0):
    if key == "select":
        pitch = (56,58,60,63,65,68)[step]
        score = f"0 bead {pitch} .68 20; 6 crystal {pitch+12} .29 28"
    else:
        score = CHROMA_ACTIONS[key]
    return cue(score, key, np.random.default_rng(seed_for(f"chroma/{key}/{step}")))


# Sidekick answers in little sliding chirps, like a small friend with a speaker
# for a mouth. A soft servo moves whenever its tools do.
SIDEKICK_ACTIONS = {
    "open": "0 servo 52 .42 26; 18 beacon 64 .52 34; 70 beacon 68 .46 32; 124 beacon 71 .52 44; 132 rhodes 76 .26 90",
    "close": "0 beacon 71 .44 28; 52 beacon 66 .46 34; 96 servo 50 .52 30; 121 felt 52 .48 26",
    "focus": "0 felt 64 .50 11; 5 beacon 76 .20 13",
    "talk": "0 beacon 73 .46 20; 58 beacon 69 .40 18; 104 beacon 76 .48 24; 176 beacon 74 .36 30",
    "purr": "0 wisp 57 .50 70; 64 beacon 69 .34 34; 120 beacon 76 .44 44; 178 rhodes 81 .28 120; 190 wisp 64 .34 130",
    "dizzy": "0 beacon 74 .44 46; 92 beacon 70 .44 46; 184 beacon 73 .38 46; 276 beacon 67 .40 56; 352 servo 54 .30 40",
    "slide": "0 servo 60 .38 18; 14 beacon 72 .30 18; 22 felt 60 .30 14",
    "travel": "0 servo 48 .46 60; 34 beacon 64 .44 50; 118 beacon 71 .44 54; 206 beacon 76 .46 62; 214 rhodes 64 .34 160; 300 rhodes 71 .26 190",
    "arrive": "0 rhodes 64 .34 130; 30 beacon 76 .30 34; 112 beacon 73 .34 34; 190 beacon 80 .40 52; 198 rhodes 76 .26 170",
}


def sidekick_phrase(key, step=0):
    if key == "select":
        pitch = (64,66,68,71,73,76)[step]
        score = f"0 felt 57 .40 12; 4 beacon {pitch} .60 26; 36 beacon {pitch+5} .34 24"
    else:
        score = SIDEKICK_ACTIONS[key]
    return cue(score, key, np.random.default_rng(seed_for(f"sidekick/{key}/{step}")))


# One pencil stroke along a contour, then the height it was drawn at. The same
# three glass notes climb, return, and settle in the sonar when land is reached.
ISOLINE_ACTIONS = {
    "focus": "0 felt 61 .40 10; 4 glass 73 .10 12",
    "open": "0 paper 62 .22 24; 14 glass 61 .34 34; 62 glass 68 .30 44; 110 glass 73 .20 62",
    "close": "0 glass 73 .20 26; 38 glass 68 .30 32; 78 glass 61 .34 40; 88 felt 49 .42 26",
    "wake": "0 paper 59 .20 20; 26 glass 61 .26 40; 60 glass 68 .16 44",
    "arrive": "0 paper 58 .14 120; 0 veil 49 .24 150; 40 glass 61 .34 90; 150 glass 68 .30 110; 262 sonar 75 .22 150",
    # White turns to Dark and back as one band of light crosses the ridge.
    "sweep": "0 silk 60 .40 60; 60 glass 73 .20 40; 104 glass 68 .24 52",
}

# An escapement lets go one tooth at a time. Pearl and harp are the sky behind it.
MERIDIAN_ACTIONS = {
    "focus": "0 porcelain 68 .30 8; 3 silver 80 .10 14",
    "open": "0 clock 56 .34 14; 40 clock 57 .30 14; 78 clock 59 .26 14; 96 pearl 69 .30 60; 150 pearl 76 .24 80",
    "close": "0 pearl 76 .30 30; 40 pearl 69 .34 34; 82 clock 56 .40 18; 90 felt 52 .40 26",
    "wake": "0 clock 57 .24 14; 44 clock 59 .20 14; 90 harp 69 .22 70",
    "arrive": "0 harp 57 .34 120; 90 harp 64 .30 120; 180 harp 69 .26 130; 284 glass 81 .12 170; 300 pearl 76 .20 160",
    # One tooth of the rim passes under your finger.
    "turn": "0 clock 62 .50 8; 3 porcelain 74 .16 8",
}


def quiet_phrase(theme, actions):
    return lambda key, step: cue(actions[key], key, np.random.default_rng(seed_for(f"{theme}/{key}")))


COMMON_GESTURES = ("open","close","on","off","focus","select")
# These are built from what makes them, in modules of their own.
PLAYERS = {**{theme: night for theme in night.CUES}, "wildcard": troupe, "graffiti": troupe, "switchboard": troupe, "void": breach, "paradox": rupture}
HUD_SCORES = {
    **{theme: (player.CUES[theme], lambda key, step, name=theme, by=player: by.phrase(name,key,step)) for theme, player in PLAYERS.items()},
    **{theme: (COMMON_GESTURES + tuple(key for key in scores if key not in COMMON_GESTURES),
               lambda key,step,name=theme: world_phrase(name,key,step))
       for theme,scores in MATERIAL_SCORES.items()},
    "drift": (DRIFT_ACTIONS, lambda key,step: cue(DRIFT_ACTIONS[key], key, np.random.default_rng(seed_for("drift/"+key)))),
    "frequency": ((*FREQUENCY_ACTIONS, "select"), frequency_phrase),
    "chroma": ((*CHROMA_ACTIONS, "select"), chroma_phrase),
    "sidekick": ((*SIDEKICK_ACTIONS, "select"), sidekick_phrase),
    "typeset": (PRESS_ACTIONS, lambda key,step: cue(PRESS_ACTIONS[key], key, np.random.default_rng(seed_for("press/"+key)))),
    "isoline": (ISOLINE_ACTIONS, quiet_phrase("isoline", ISOLINE_ACTIONS)),
    "meridian": (MERIDIAN_ACTIONS, quiet_phrase("meridian", MERIDIAN_ACTIONS)),
    "trace": (TRACE_SCORE, trace_phrase),
    "rift": ((*RIFT_PITCH, *STARFALL), rift_phrase),
}


def select_steps(theme):
    return 8 if theme in night.CUES or theme in ("void", "paradox") else troupe.STEPS[theme] if PLAYERS.get(theme) is troupe else len(TRACE_STEPS)


def generate_hud(root, theme, score, render):
    rows = ["// Generated by generate_aelo_theme_audio.py. These HUD cues stay out of the click picker."]
    for key in score:
        # In Void and Paradox every tool has its own note, under the pointer as well as pressed.
        many = key=="select" or (theme in ("void","paradox") and key=="focus") or (theme=="paradox" and key in rupture.MANY)
        for index in range((rupture.MANY[key] if theme=="paradox" else select_steps(theme)) if many else 1):
            name = f"{theme}_{key}"+(str(index) if many else "")+".wav"
            data = wav_bytes(render(key,index))
            write_changed(root/"app_settings/aurexa_audio"/name,data)
            rows.append(f'    {{"{key}", {index}, "{sound_id(name,data)}", "{name}"}},')
    write_changed(root/f"llaelo{theme}sounds.inc", ("\n".join(rows)+"\n").encode())


def generate(root=ROOT, *, login_only=False, audition=None, only=()):
    """Render the premium recordings. Themes that are not named in only keep the files they ship with."""
    if set(only)-THEMES.keys():
        raise ValueError(f"Unrecognized themes: {set(only)-THEMES.keys()}")
    manifest_path = root/"app_settings/aurexa_theme_manifests.json"
    manifest = json.loads(manifest_path.read_bytes())
    premium = {key for key,t in manifest["themes"].items() if t.get("premium")}
    if premium != THEMES.keys():
        raise ValueError(f"Premium sound coverage differs: {premium ^ THEMES.keys()}")
    assets = root/"app_settings/aurexa_audio"
    rows = []
    def recording(key, name, render):
        if only and key not in only:
            return (assets/name).read_bytes()
        data = wav_bytes(render())
        write_changed(assets/name,data)
        return data
    for key, theme in THEMES.items():
        if not login_only:
            for role in ("click","message"):
                name = f"premium_{key}_{role}.wav"
                prefix = "material_" if key in MATERIAL_SCORES else key+"_" if key in ("frequency","chroma") else ""
                sound_role = prefix + role
                data = recording(key,name,lambda: PLAYERS[key].phrase(key,role) if key in PLAYERS else
                    cue(getattr(theme,role),sound_role,np.random.default_rng(seed_for(name))))
                token = key if role=="click" else key+"_chat"
                selection = LEGACY_IDS.get(token, str(uuid.uuid5(NAMESPACE, "selection:"+token)))
                rows.append(f'    {{"{token}", "{theme.label} {role}", "{selection}", "{name}", "{sound_id(name,data)}"}},')
        name = "login_"+key+".wav"
        data = recording(key,name,lambda: PLAYERS[key].login(key) if key in PLAYERS else
            ambience(theme,np.random.default_rng(seed_for(name))))
        manifest["themes"][key]["login"]["audio"] = {
            "asset":"aurexa_audio/"+name,"uuid":sound_id(key,data),"gain":.30}
    if not login_only:
        for theme, (score, render) in HUD_SCORES.items():
            if not only or theme in only:
                generate_hud(root,theme,score,render)
        if not only or "graffiti" in only:
            # The crew on the wall is a drum machine: one file, a part each.
            write_changed(assets/"graffiti_beat.wav",wav_bytes(troupe.loop_sheet(),RATE//2))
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
        if key in HUD_SCORES:
            cards.append("<details><summary>HUD sounds</summary>")
            for action in HUD_SCORES[key][0]:
                for i in range(select_steps(key) if action=="select" else 1):
                    suffix = str(i) if action=="select" else ""
                    path = Path(os.path.relpath(assets/f"{key}_{action}{suffix}.wav",dest)).as_posix()
                    label = action.title() + (f" {i+1}" if suffix else "")
                    cards.append(f'<button data-file="{path}">{label}</button>')
            cards.append("</details>")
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
    parser.add_argument("--only", nargs="+", default=(), metavar="THEME", help="render these themes and leave the rest as they are")
    options = parser.parse_args()
    generate(audition=options.audition, only=options.only)
