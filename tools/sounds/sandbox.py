# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""The sounds of the Sandbox. Run it with: python3 tools/sounds/sandbox.py"""

from synth import *

FOLDER = "sandbox/sounds/"


def bar(frequency, seconds=1.2):
    """A wooden bar that somebody hits, like the ones of a marimba"""
    body = sine(frequency, seconds) * decay(seconds, 0.16)
    body += 0.3 * sine(frequency * 3.93, seconds) * decay(seconds, 0.05)
    body += 0.12 * sine(frequency * 9.2, seconds) * decay(seconds, 0.02)
    knock = band(noise(seconds), 800, 5000) * decay(seconds, 0.004)
    return fade(body + 0.4 * knock, 0.001, 0.1)


def machine():
    # Every wave fits into the loop a whole number of times, so it has no beginning and no end.
    seconds = 2.0
    sound = saw(55.0, seconds) + saw(55.5, seconds) + 0.6 * sine(110.5, seconds)
    return band(sound, 40, 900) * (1 + 0.3 * sine(3.0, seconds))


def music():
    beat = 60 / 100
    chords = [("C3", "E4 G4 C5 G4"), ("G2", "D4 G4 B4 G4"), ("A2", "E4 A4 C5 A4"), ("F2", "F4 A4 C5 A4")]
    melody = "E5 - G5 - | D5 - B4 - | C5 - E5 D5 | C5 - - - | G5 - E5 - | D5 - G5 - | A5 - G5 E5 | C5 - - -"
    parts = []
    for number, measure in enumerate(melody.split("|")):
        start = number * 4 * beat
        bass, tones = chords[number % 4]
        deep = harmonics(note(bass), 4 * beat, [1, 0.4, 0.15, 0.05]) * decay(4 * beat, 0.9)
        parts.append((start, pan(fade(deep * 0.5, 0.01, 0.1), 0)))
        for i, tone in enumerate(tones.split() * 2):
            parts.append((start + i * beat / 2, pan(bar(note(tone)) * 0.28, -0.4 if i % 2 else 0.4)))
        for i, tone in enumerate(measure.split()):
            if tone != "-":
                parts.append((start + i * beat, pan(bar(note(tone), 2.0) * 0.6, 0)))
    length = 8 * 4 * beat
    size = max(count(start) + len(sound) for start, sound in parts)
    result = np.zeros((size, 2))
    for start, sound in parts:
        result[count(start) : count(start) + len(sound)] += sound
    left, right = (wrap(room(result[:, side], 1.6, 0.25, seed=7 + side), length) for side in (0, 1))
    return np.stack([left, right], axis=1)


save(FOLDER + "Bar.wav", bar(note("C5")))
save(FOLDER + "Machine.wav", machine(), 0.6)
save(FOLDER + "Music.ogg", music(), 0.7)
