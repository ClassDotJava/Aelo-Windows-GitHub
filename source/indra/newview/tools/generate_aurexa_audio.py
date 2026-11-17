#!/usr/bin/env python3
"""Reproducible original Aelo audio; no samples or third-party recordings.

The resulting WAVs are dedicated to the public domain under CC0-1.0.
Generator code: SPDX-License-Identifier: LGPL-2.1-only.
Requires numpy; not needed to build or run the viewer.
"""
from pathlib import Path
import wave
import numpy as np

out = Path(__file__).resolve().parents[1] / 'app_settings/aurexa_audio'
out.mkdir(exist_ok=True)
rate = 44100

def save(name, samples, peak):
    samples = samples * peak / max(float(np.max(np.abs(samples))), 1e-9)
    with wave.open(str(out / name), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(np.rint(samples * 32767).astype('<i2').tobytes())

# Soft tactile click: a short rounded pitch drop and a quiet high overtone.
t = np.arange(int(.115 * rate)) / rate
attack = 1 - np.exp(-t * 1600)
pop = attack * np.exp(-t * 62) * np.sin(2*np.pi*(620*t + 13*(1-np.exp(-t*75))))
pop += .12 * attack * np.exp(-t*110) * np.sin(2*np.pi*1900*t)
pop *= np.minimum(1, (t[-1]-t)/.008)
save('soft-pop.wav', pop, .22)

# 48-second ambient progression with rounded electric-piano notes and warm pads.
# Notes wrap into the start of the buffer, including their decays, for a real loop.
duration = 48
song = np.zeros(duration * rate)

def note(start, midi, length, gain, pad=False):
    t = np.arange(int(length*rate))/rate
    hz = 440 * 2**((midi-69)/12)
    if pad:
        env = np.sin(np.pi*t/length)**2
        sig = np.sin(2*np.pi*hz*t) + .20*np.sin(2*np.pi*hz*2*t)
    else:
        env = (1-np.exp(-t*55))*np.exp(-t/1.7)*np.minimum(1,(length-t)/.5)
        sig = np.sin(2*np.pi*hz*t) + .25*np.sin(2*np.pi*hz*2*t)*np.exp(-t*2)
    idx = (int(start*rate) + np.arange(len(t))) % len(song)
    np.add.at(song, idx, gain*env*sig)

chords = [(48,55,59,62,64), (45,52,55,59,60), (41,48,52,55,57), (43,50,53,57,62)]
for bar, chord in enumerate(chords):
    for m in chord:
        note(bar*12, m, 16, .10, pad=True)
    for beat, index in enumerate((2,4,3,1,3,4,2,3)):
        start = bar*12 + beat*1.5
        note(start, chord[index]+12, 6, .19 if beat%2==0 else .13)
        note(start+.375, chord[index]+12, 5, .035)
save('aurexa-dawn.wav', song, .48)
print('Generated original 48-second ambient loop and soft pop.')
