# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""The sounds of CarBall. Run it with: python3 tools/sounds/carball.py"""

from synth import *

FOLDER = "carball/sounds/"


# ---- Cars ---------------------------------------------------------------------------------------


def engine():
    # An engine with four cylinders: every explosion is a short, dull knock. All of them fit into the loop.
    seconds, explosions = 1.0, 80
    pulse = np.zeros(count(seconds))
    strengths = np.random.default_rng(3).uniform(0.75, 1.0, 4)
    for i in range(explosions):
        pulse[count(i * seconds / explosions)] = strengths[i % 4]
    knock = band(noise(0.05, 5), 60, 900) * decay(0.05, 0.004) + 0.8 * sine(82, 0.05) * decay(0.05, 0.007)
    spectrum = np.fft.rfft(pulse) * np.fft.rfft(np.pad(knock, (0, len(pulse) - len(knock))))
    sound = np.fft.irfft(spectrum, len(pulse))
    sound = sound / np.max(np.abs(sound)) + 0.25 * saw(80, seconds, 12) + 0.12 * sine(240, seconds)
    # An exhaust lets only the low tones through.
    return band(drive(sound, 1.2), 30, 1100)


def boost():
    seconds = 1.6
    rough = band(noise(seconds, 11), 120, 5200) * (1 + 0.35 * band(noise(seconds, 12), 15, 60) / 0.05 * 0.2)
    deep = band(noise(seconds, 13), 40, 180) * 2.2
    return loop(drive(rough / np.std(rough) * 0.3 + deep / np.std(deep) * 0.35, 1.3), 0.3)


def drift():
    seconds = 1.6
    wobble = 1 + 0.02 * band(noise(seconds, 21), 1, 9) / 0.02 * 0.5
    tone = harmonics(720 * wobble, None, [1, 0.5, 0.35, 0.2]) + 0.7 * harmonics(905 * wobble, None, [1, 0.4, 0.2])
    rubber = band(noise(seconds, 22), 500, 3500)
    return loop(tone * 0.35 + rubber / np.std(rubber) * 0.35, 0.3)


def jump():
    seconds = 0.28
    air = band(noise(seconds, 31), 300, 4000) * decay(seconds, 0.035)
    return fade(0.9 * sine(slide(120, 330, seconds)) * decay(seconds, 0.05) + 0.7 * air / np.std(air) * 0.15, 0.002, 0.05)


def dodge():
    seconds = 0.42
    shape = curve([(0, 0), (0.07, 1), (seconds, 0)], seconds) ** 1.5
    air = sweep(noise(seconds, 41), curve([(0, 500), (0.1, 3800), (seconds, 500)], seconds), 0.5)
    return fade(air / np.std(air) * 0.25 * shape + 0.4 * sine(slide(190, 420, seconds)) * decay(seconds, 0.06), 0.003, 0.05)


def supersonic():
    seconds = 0.9
    boom = sine(slide(150, 38, seconds)) * decay(seconds, 0.11)
    crack = band(noise(seconds, 51), 500, 9000) * decay(seconds, 0.05)
    return fade(boom + crack / np.std(crack) * 0.12, 0.001, 0.2)


# ---- Hits ---------------------------------------------------------------------------------------


def hit(strength, seed):
    seconds = 0.5 + 0.2 * strength
    body = sine(slide(190 - 60 * strength, 58, seconds)) * decay(seconds, 0.05 + 0.03 * strength)
    skin = harmonics(slide(420, 260, seconds), None, [1, 0.6, 0.4]) * decay(seconds, 0.02)
    slap = band(noise(seconds, seed), 700, 7000) * decay(seconds, 0.008 + 0.01 * strength)
    return fade(drive(body + 0.35 * skin + slap / np.std(slap) * 0.10 * (0.5 + strength), 1.2 + strength), 0.0005, 0.1)


def bounce():
    seconds = 0.35
    return fade(sine(slide(130, 62, seconds)) * decay(seconds, 0.05) + 0.2 * band(noise(seconds, 61), 200, 1500) *
                decay(seconds, 0.015), 0.001, 0.1)


def bump():
    seconds = 0.55
    metal = sum(sine(f, seconds) * decay(seconds, h) for f, h in ((310, 0.05), (523, 0.04), (787, 0.03), (1240, 0.02)))
    crash = band(noise(seconds, 71), 300, 6000) * decay(seconds, 0.03)
    return fade(0.35 * metal + crash / np.std(crash) * 0.15 + sine(slide(140, 60, seconds)) * decay(seconds, 0.04), 0.001, 0.1)


def explosion(seconds, seed, deep):
    blast = sweep(noise(seconds, seed), slide(6500, 130, seconds), 0.15) * decay(seconds, seconds * 0.13)
    boom = sine(slide(deep * 2.6, deep, seconds)) * decay(seconds, seconds * 0.16)
    debris = band(noise(seconds, seed + 1), 1500, 9000) * decay(seconds, seconds * 0.07)
    debris *= (noise(seconds, seed + 2) > 0.7) * 1.0
    return drive(blast / np.std(blast) * 0.35 + boom * 1.1 + debris * 0.25, 1.6)


def goal():
    blast = room(explosion(2.4, 81, 34), 2.2, 0.25)
    # The horn of the stadium: three tones, a little out of tune
    seconds = 1.7
    horn = sum(saw(note(n) * d, seconds, 24) for n in ("D3", "A3", "D4") for d in (0.997, 1.003))
    horn = sweep(horn, curve([(0, 300), (0.12, 2400), (1.3, 1900), (seconds, 300)], seconds), 0.1)
    horn = room(fade(horn, 0.03, 0.35), 1.8, 0.35)
    return fade(mix(blast / np.max(np.abs(blast)), (0.12, 0.42 * horn / np.max(np.abs(horn)))), 0.0005, 0.4)


# ---- Rules --------------------------------------------------------------------------------------


def beep(name, seconds):
    return fade(harmonics(note(name), seconds, [1, 0.35, 0.2, 0.08]) * curve([(0, 1), (seconds * 0.7, 0.8), (seconds, 0)],
                                                                            seconds), 0.004, 0.05)


def pad(names, step, length):
    tones = [(i * step, harmonics(note(n), length, [1, 0.3, 0.15]) * decay(length, length * 0.16)) for i, n in enumerate(names)]
    return fade(mix(*tones), 0.002, 0.05)


def crowd(seconds, seed, voices):
    """Many people at once: noise with the resonances of voices, louder and quieter in slow waves"""
    result = np.zeros(count(seconds))
    for i, (low, high, strength) in enumerate(voices):
        part = band(noise(seconds, seed + i), low, high)
        waves = 1 + 0.35 * np.clip(band(noise(seconds, seed + 20 + i), 0.3, 3) / 0.006, -1.5, 1.5) * 0.4
        result += part / np.std(part) * strength * waves
    return result


CALM = [(180, 420, 0.5), (450, 900, 0.32), (1000, 2300, 0.13)]
LOUD = [(260, 600, 0.45), (650, 1300, 0.42), (1400, 3400, 0.30)]


def cheer():
    seconds = 4.2
    shape = curve([(0, 0), (0.25, 1), (1.6, 0.8), (seconds, 0)], seconds)
    sides = []
    for side in (0, 1):
        whistles = np.zeros(count(seconds))
        numbers = np.random.default_rng(91 + side)
        for _ in range(9):
            start, length = numbers.uniform(0.1, 2.8), numbers.uniform(0.25, 0.7)
            base = numbers.uniform(1900, 2900)
            tone = sine(curve([(0, base), (length * 0.5, base * 1.25), (length, base * 0.9)], length)) * 0.05
            first = count(start)
            whistles[first : first + len(tone)] += fade(tone, 0.05, 0.08)
        sides.append(fade((crowd(seconds, 95 + side * 50, LOUD) + whistles * 1.4) * shape, 0.01, 0.3))
    return np.stack(sides, axis=1)


def ambience():
    return np.stack([loop(crowd(9.0, 200 + side * 50, CALM), 1.0) for side in (0, 1)], axis=1)


# ---- Music --------------------------------------------------------------------------------------


def music():
    """An original loop of 16 measures in A minor: drums, bass, broken chords and a melody"""
    beat = 60 / 124
    measure = 4 * beat
    chords = [("A1", "A3 C4 E4 G4"), ("F1", "F3 A3 C4 E4"), ("C2", "G3 C4 E4 G4"), ("G1", "G3 B3 D4 F4")] * 4
    melody = ["A4 - - C5 - - E5 -", "- D5 - C5 - - A4 -", "G4 - - C5 - - E5 -", "- D5 - B4 - G4 - -",
              "A4 - - C5 - - E5 -", "- F5 - E5 - - C5 -", "G5 - - E5 - - C5 -", "D5 - - - B4 - - -"]
    kick = sine(slide(150, 44, 0.3)) * decay(0.3, 0.06)
    clap = band(noise(0.22, 301), 900, 6500) * decay(0.22, 0.03)
    clap = fade(clap / np.max(np.abs(clap)), 0.001, 0.03)
    hat = band(noise(0.07, 302), 7000, 15000) * decay(0.07, 0.012)
    hat = fade(hat / np.max(np.abs(hat)), 0.001, 0.01)
    parts = []

    def add(start, sound, volume, side=0.0):
        parts.append((start, pan(sound * volume, side)))

    for number, (root, tones) in enumerate(chords):
        start = number * measure
        is_full = number >= 4
        for i in range(4):
            add(start + i * beat, kick, 0.9)
            if i % 2 and is_full:
                add(start + i * beat, clap, 0.33)
        for i in range(8):
            add(start + (i + 0.5) * beat / 2 if i % 2 == 0 else start + i * beat / 2, hat, 0.13 if is_full else 0.08, 0.3)
        for i, length in enumerate((0.75, 0.75, 0.5, 0.75, 0.75, 0.5)):
            offset = sum((0.75, 0.75, 0.5, 0.75, 0.75, 0.5)[:i])
            seconds = length * beat * 0.92
            tone = harmonics(note(root) * (2 if i in (2, 5) else 1), seconds, [1, 0.55, 0.35, 0.22, 0.14, 0.08])
            add(start + offset * beat, fade(tone * decay(seconds, 0.22), 0.004, 0.03), 0.42)
        names = tones.split()
        for i in range(16):
            tone = harmonics(note(names[(i * 3) % 4]) * (2 if i % 8 > 4 else 1), 0.3, [1, 0.5, 0.33, 0.2, 0.1])
            add(start + i * beat / 4, fade(tone * decay(0.3, 0.05), 0.002, 0.03), 0.10, -0.55 if i % 2 else 0.55)
        for name in names:
            tone = harmonics(note(name), measure, [1, 0.3, 0.12])
            add(start, fade(tone * (0.8 + 0.2 * sine(0.5 / beat, measure)), 0.15, 0.2), 0.05, 0.2)
        if number >= 8:
            for i, name in enumerate(melody[number - 8].split()):
                if name != "-":
                    tone = harmonics(note(name), 1.1, [1, 0.42, 0.28, 0.12, 0.06]) * decay(1.1, 0.2)
                    add(start + i * beat / 2, fade(tone, 0.006, 0.1), 0.20, 0.1)
                    add(start + i * beat / 2 + beat * 0.75, fade(tone, 0.006, 0.1), 0.07, -0.5)
    length = len(chords) * measure
    size = max(count(start) + len(sound) for start, sound in parts)
    result = np.zeros((size, 2))
    for start, sound in parts:
        result[count(start) : count(start) + len(sound)] += sound
    return np.stack([drive(wrap(result[:, side], length), 0.9) for side in (0, 1)], axis=1)


save(FOLDER + "Engine.wav", engine(), 0.6)
save(FOLDER + "Boost.wav", boost(), 0.6)
save(FOLDER + "Drift.wav", drift(), 0.4)
save(FOLDER + "Jump.wav", jump(), 0.6)
save(FOLDER + "Dodge.wav", dodge(), 0.6)
save(FOLDER + "Supersonic.wav", supersonic(), 0.7)
save(FOLDER + "HitSoft.wav", hit(0.2, 64), 0.6)
save(FOLDER + "HitMedium.wav", hit(0.6, 65), 0.75)
save(FOLDER + "HitHard.wav", hit(1.0, 66), 0.9)
save(FOLDER + "Bounce.wav", bounce(), 0.7)
save(FOLDER + "Bump.wav", bump(), 0.7)
save(FOLDER + "Demolition.wav", fade(room(explosion(1.5, 85, 48), 1.2, 0.2), 0.0005, 0.2), 0.9)
save(FOLDER + "Goal.ogg", goal(), 0.95)
save(FOLDER + "Countdown.wav", beep("A4", 0.22), 0.5)
save(FOLDER + "Start.wav", beep("A5", 0.55), 0.5)
save(FOLDER + "PadSmall.wav", pad(["E5", "A5"], 0.045, 0.22), 0.4)
save(FOLDER + "PadLarge.wav", pad(["A4", "C#5", "E5", "A5", "C#6"], 0.05, 0.5), 0.5)
save(FOLDER + "Points.wav", pad(["D5", "A5", "D6"], 0.07, 0.5), 0.45)
save(FOLDER + "Finished.wav", room(pad(["A3", "E4", "A4", "C#5", "E5", "A5"], 0.09, 1.4), 1.5, 0.3), 0.7)
save(FOLDER + "MenuMove.wav", pad(["A5"], 0.05, 0.07), 0.25)
save(FOLDER + "MenuChoose.wav", pad(["E5", "B5"], 0.04, 0.16), 0.35)
save(FOLDER + "Cheer.ogg", cheer(), 0.8)
save(FOLDER + "Crowd.ogg", ambience(), 0.5)
save(FOLDER + "Music.ogg", music(), 0.8)
