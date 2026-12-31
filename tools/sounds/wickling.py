# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""The sounds of Wickling that we made ourselves. Run it with: python3 tools/sounds/wickling.py

The music, the strikes, the steps and some hits are recordings of other people, see assets/CREDITS.md.
"""

from synth import *

FOLDER = "wickling/sounds/"


def whoosh(seconds, low, high, seed, peak=0.35):
    """Air that something fast pushes away"""
    way = curve([(0, low), (seconds * peak, high), (seconds, low * 0.8)], seconds)
    air = sweep(noise(seconds, seed), way, 0.5)
    return fade(air * curve([(0, 0), (seconds * peak, 1), (seconds, 0)], seconds) ** 1.5)


def bell(name, seconds, bright=0.5):
    """Glass and metal ring with tones that do not fit together."""
    f = note(name)
    parts = [(1.0, 1.0, 1.0), (2.76, 0.5 * bright, 0.5), (5.4, 0.28 * bright, 0.28), (8.93, 0.12 * bright, 0.16)]
    return sum(level * sine(f * ratio, seconds) * decay(seconds, seconds * 0.18 * length) for ratio, level, length in parts)


def choir(names, seconds, seed=3):
    """Many voices that are never quite in tune"""
    random = np.random.default_rng(seed)
    result = np.zeros(count(seconds))
    for name in names:
        for _ in range(4):
            drift = note(name) * (1 + random.uniform(-0.004, 0.004) + 0.003 * np.sin(phase(random.uniform(3.5, 5.5), seconds)))
            result += harmonics(drift, seconds, [1, 0.5, 0.35, 0.12, 0.08])
    return result / len(names) / 4


def jump():
    return whoosh(0.20, 350, 1500, 4) + 0.12 * sine(slide(210, 420, 0.20)) * decay(0.20, 0.04)


def dash():
    body = whoosh(0.42, 300, 4200, 5, 0.18)
    return mix(body, 0.10 * sine(slide(900, 260, 0.42)) * decay(0.42, 0.08))


def hurt():
    crack = band(noise(0.35, 8), 500, 5000) * decay(0.35, 0.018)
    deep = sine(slide(150, 38, 0.8)) * decay(0.8, 0.14)
    glass = bell("F5", 0.8, 1.0) * 0.25 + bell("B5", 0.8, 1.0) * 0.18
    return room(mix(crack * 0.8, deep, glass), 0.9, 0.35)


def heal():
    notes = [(0.00, "D4"), (0.05, "A4"), (0.10, "D5"), (0.16, "F#5")]
    return room(mix(*[(t, bell(n, 1.0, 0.35)) for t, n in notes], whoosh(0.5, 400, 2600, 6) * 0.35), 1.2, 0.4)


def charge():
    seconds = 1.5
    tone = harmonics(147, seconds, [1, 0.6, 0.4, 0.3]) * (1 + 0.3 * sine(8, seconds))
    return loop(mix(tone * 0.4, band(noise(seconds, 9), 700, 2500) * 0.35 * (1 + 0.5 * sine(6, seconds))), 0.17)


def cast():
    fire = sweep(noise(0.7, 10), curve([(0, 5000), (0.12, 2500), (0.7, 300)], 0.7), 0.3) * decay(0.7, 0.11)
    voice = choir(["D4", "A4"], 0.7) * decay(0.7, 0.1)
    return room(drive(mix(fire * 1.4, voice * 0.6, sine(slide(260, 60, 0.7)) * decay(0.7, 0.09)), 1.6), 0.8, 0.25)


def flare_burst():
    fire = sweep(noise(0.5, 11), curve([(0, 6000), (0.5, 250)], 0.5), 0.2) * decay(0.5, 0.06)
    return room(mix(fire, 0.7 * sine(slide(180, 45, 0.5)) * decay(0.5, 0.07)), 0.7, 0.3)


def spit():
    return fade(drive(sine(slide(170, 520, 0.16)) * decay(0.16, 0.05) + band(noise(0.16, 12), 300, 1800) * 0.4 * decay(0.16, 0.03), 1.5))


def splat(seed):
    wet = band(noise(0.25, seed), 250, 2600) * decay(0.25, 0.028)
    drops = sum(np.pad(sine(slide(f, f * 2.2, 0.05)) * decay(0.05, 0.012), (count(t), count(0.2 - t))) for f, t in ((420, 0.03), (610, 0.08), (520, 0.13)))
    return mix(wet, drops * 0.35)


def wind_found():
    notes = [(0.0, "D4"), (0.18, "F#4"), (0.36, "A4"), (0.54, "D5"), (0.72, "E5"), (0.95, "A5")]
    chord = choir(["D3", "A3", "D4", "F#4"], 3.4) * curve([(0, 0), (0.8, 1), (2.0, 0.8), (3.4, 0)], 3.4)
    air = whoosh(3.0, 300, 2200, 13, 0.4) * 0.35
    return room(mix(*[(t, bell(n, 1.8, 0.5) * 0.6) for t, n in notes], chord * 0.8, air), 2.0, 0.45)


def rest():
    chord = choir(["G3", "D4", "G4", "B4"], 2.2) * curve([(0, 0), (0.25, 1), (2.2, 0)], 2.2)
    fire = sweep(noise(0.6, 14), curve([(0, 400), (0.1, 3500), (0.6, 400)], 0.6)) * decay(0.6, 0.09)
    return room(mix(fire * 0.8, chord, (0.08, bell("G5", 1.5, 0.3) * 0.35), (0.22, bell("D5", 1.5, 0.3) * 0.3)), 1.6, 0.4)


def death():
    fall = choir(["D4", "F4", "G#4"], 2.4) * decay(2.4, 0.55)
    deep = sine(slide(90, 28, 2.4)) * decay(2.4, 0.4)
    crack = band(noise(0.5, 15), 300, 4000) * decay(0.5, 0.03)
    return room(mix(crack, deep * 1.2, fall * 0.8, (0.05, bell("D6", 1.6, 1.0) * 0.2)), 2.0, 0.5)


def roar(seconds, start, end, seed):
    """A large insect: a rough low tone and a shriek above it"""
    way = curve([(0, start * 0.7), (seconds * 0.2, start), (seconds, end)], seconds)
    wobble = 1 + 0.05 * np.sin(phase(27, seconds)) + 0.03 * band(noise(seconds, seed), 5, 40) / 0.02 * 0.1
    voice = harmonics(way * wobble, seconds, [0.7 / n**0.7 for n in range(1, 22)])
    shriek = harmonics(way * 6.3 * wobble, seconds, [1, 0.5, 0.3]) * 0.35
    breath = band(noise(seconds, seed + 1), 900, 6000) * 0.5
    shape = curve([(0, 0), (seconds * 0.12, 1), (seconds * 0.6, 0.85), (seconds, 0)], seconds)
    flutter = 1 + 0.45 * np.sin(phase(38, seconds))
    return room(drive((voice * 0.8 + shriek + breath * 0.6) * shape * flutter, 2.2), 1.6, 0.35)


def queen_land():
    deep = sine(slide(95, 30, 0.9)) * decay(0.9, 0.12)
    stones = band(noise(0.9, 21), 80, 1400) * decay(0.9, 0.07)
    return room(drive(mix(deep * 1.4, stones), 1.8), 1.0, 0.3)


def gate():
    iron = sum(bell(n, 1.0, 1.2) * 0.3 for n in ("D3", "G#3", "C#4"))
    slam = band(noise(0.4, 22), 100, 2500) * decay(0.4, 0.03)
    return room(drive(mix(iron, slam, sine(slide(120, 50, 0.4)) * decay(0.4, 0.06)), 1.5), 1.0, 0.3)


def beacon():
    notes = [(0.0, "D3"), (0.25, "A3"), (0.5, "D4"), (0.75, "F#4"), (1.0, "A4"), (1.3, "D5")]
    chord = choir(["D3", "A3", "D4", "F#4", "A4", "D5"], 5.0) * curve([(0, 0), (1.6, 1), (3.0, 0.9), (5.0, 0)], 5.0)
    fire = sweep(noise(2.5, 23), curve([(0, 200), (0.4, 4500), (2.5, 300)], 2.5)) * curve([(0, 0), (0.3, 1), (2.5, 0)], 2.5)
    return room(mix(fire, chord * 1.3, *[(t, bell(n, 2.5, 0.4) * 0.4) for t, n in notes]), 2.5, 0.45)


def area():
    tone = bell("D3", 3.5, 0.6) + 0.6 * bell("A3", 3.5, 0.4)
    return room(mix(tone, choir(["D3", "A3"], 3.0) * curve([(0, 0), (0.9, 0.5), (3.0, 0)], 3.0)), 2.5, 0.5)


def slide_down():
    seconds = 1.2
    return loop(band(noise(seconds, 24), 500, 3200) * (1 + 0.4 * band(noise(seconds, 25), 6, 30) / 0.02 * 0.1), 0.15)


SOUNDS_TO_MAKE = {
    "Jump.wav": (jump, 0.5), "Dash.wav": (dash, 0.7), "Hurt.wav": (hurt, 0.9), "Heal.wav": (heal, 0.7), "Charge.wav": (charge, 0.5),
    "Cast.wav": (cast, 0.85), "FlareBurst.wav": (flare_burst, 0.8), "Spit.wav": (spit, 0.6),
    "Splat1.wav": (lambda: splat(16), 0.6), "Splat2.wav": (lambda: splat(17), 0.6), "Wind.wav": (wind_found, 0.8), "Rest.wav": (rest, 0.7),
    "Death.wav": (death, 0.9), "QueenRoar.wav": (lambda: roar(1.7, 130, 85, 18), 0.95), "QueenAttack.wav": (lambda: roar(0.55, 210, 150, 19), 0.7),
    "QueenDeath.wav": (lambda: roar(2.6, 170, 45, 20), 0.95), "QueenLand.wav": (queen_land, 0.9), "Gate.wav": (gate, 0.8),
    "Beacon.wav": (beacon, 0.85), "Area.wav": (area, 0.7), "Slide.wav": (slide_down, 0.4),
    "MenuMove.wav": (lambda: fade(bell("A5", 0.14, 0.3)), 0.35), "MenuChoose.wav": (lambda: room(bell("D5", 0.5, 0.4) + bell("A5", 0.5, 0.3) * 0.6, 0.6, 0.3), 0.5),
}

if __name__ == "__main__":
    for name, (make, peak) in SOUNDS_TO_MAKE.items():
        save(FOLDER + name, make(), peak)
