# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Small tools to calculate sounds. A sound is an array of numbers from -1 to 1, with RATE of them for each second.

The scripts next to this file use it. They need numpy, and ffmpeg for .ogg files.
"""

import pathlib
import subprocess
import wave

import numpy as np

RATE = 48000
SOUNDS = pathlib.Path(__file__).resolve().parents[2] / "assets"


def count(seconds):
    return int(round(seconds * RATE))


def time(seconds):
    return np.arange(count(seconds)) / RATE


# ---- Sources ------------------------------------------------------------------------------------


def phase(frequency, seconds=None):
    """The angle of a wave. The frequency is one number, or one for every sample, for tones that slide."""
    if np.isscalar(frequency):
        return 2 * np.pi * frequency * time(seconds)
    return 2 * np.pi * np.cumsum(frequency) / RATE


def sine(frequency, seconds=None):
    return np.sin(phase(frequency, seconds))


def harmonics(frequency, seconds, strengths):
    """A tone with overtones. Those that are too high to be heard are left out, or they would sound wrong."""
    highest = frequency if np.isscalar(frequency) else np.max(frequency)
    angle = phase(frequency, seconds)
    result = np.zeros(len(angle))
    for number, strength in enumerate(strengths, start=1):
        if number * highest < RATE * 0.45:
            result += strength * np.sin(number * angle)
    return result


def saw(frequency, seconds=None, count=40):
    return harmonics(frequency, seconds, [0.6 / n for n in range(1, count + 1)])


def note(name):
    """The frequency of a note such as "A4" or "C#3" """
    steps = "C C# D D# E F F# G G# A A# B".split().index(name[:-1]) + 12 * int(name[-1]) - 57
    return 440.0 * 2 ** (steps / 12)


def noise(seconds, seed=1):
    return np.random.default_rng(seed).uniform(-1, 1, count(seconds))


# ---- Shapes over time ---------------------------------------------------------------------------


def curve(points, seconds):
    """Straight lines between points: [(second, value), ...]"""
    times, values = zip(*points)
    return np.interp(time(seconds), times, values)


def slide(start, end, seconds):
    """From one value to another with a constant ratio, as ears expect it from tones."""
    return start * (end / start) ** (time(seconds) / seconds)


def decay(seconds, half):
    """Becomes half as loud after each time of the length `half`."""
    return 0.5 ** (time(seconds) / half)


def fade(sound, start=0.002, end=0.01):
    """Without this, a sound that begins or ends suddenly clicks."""
    result = np.array(sound, dtype=float)
    first, last = min(count(start), len(result)), min(count(end), len(result))
    if first:
        result[:first] *= np.linspace(0, 1, first)
    if last:
        result[-last:] *= np.linspace(1, 0, last)
    return result


# ---- Filters ------------------------------------------------------------------------------------


def band(sound, low=0.0, high=RATE, softness=0.3):
    """Keeps only the frequencies from low to high. The edges are soft."""
    spectrum = np.fft.rfft(sound)
    octaves = np.log2(np.maximum(np.fft.rfftfreq(len(sound), 1 / RATE), 1.0))
    gain = np.ones(len(spectrum))
    if low > 0:
        gain *= 1 / (1 + np.exp(-(octaves - np.log2(low)) / (softness * 0.25)))
    if high < RATE / 2:
        gain *= 1 / (1 + np.exp((octaves - np.log2(high)) / (softness * 0.25)))
    return np.fft.irfft(spectrum * gain, len(sound))


def sweep(sound, cutoff, resonance=0.2):
    """A low-pass filter whose cutoff can change over time: one number, or one for every sample."""
    cutoff = np.broadcast_to(np.asarray(cutoff, dtype=float), (len(sound),))
    g = np.tan(np.pi * np.clip(cutoff, 20, RATE * 0.45) / RATE)
    k = 2 - 2 * min(resonance, 0.98)
    result = np.empty(len(sound))
    first = second = 0.0
    for i, value in enumerate(sound):
        a1 = 1 / (1 + g[i] * (g[i] + k))
        v3 = value - second
        v1 = a1 * first + g[i] * a1 * v3
        v2 = second + g[i] * v1
        first, second = 2 * v1 - first, 2 * v2 - second
        result[i] = v2
    return result


def room(sound, seconds=1.0, wet=0.3, seed=7, high=6000):
    """Adds the echoes of a room. The result is longer than the sound."""
    tail = band(noise(seconds, seed), 200, high) * decay(seconds, seconds / 7)
    tail /= np.sqrt(np.sum(tail**2))
    size = len(sound) + len(tail)
    echo = np.fft.irfft(np.fft.rfft(sound, size) * np.fft.rfft(tail, size), size)
    result = echo * wet
    result[: len(sound)] += sound
    return result


def drive(sound, amount):
    """Makes a sound warmer and louder by bending its peaks."""
    return np.tanh(np.asarray(sound) * amount) / np.tanh(amount)


# ---- Putting sounds together --------------------------------------------------------------------


def mix(*sounds):
    """Plays sounds together. Each one is a sound, or a pair of the second when it starts and the sound."""
    parts = [(0.0, part) if isinstance(part, np.ndarray) else part for part in sounds]
    result = np.zeros(max(count(start) + len(sound) for start, sound in parts))
    for start, sound in parts:
        result[count(start) : count(start) + len(sound)] += sound
    return result


def loop(sound, overlap=0.1):
    """Makes the end fit to the start, so nobody hears where the loop begins. It gets shorter by the overlap."""
    size = count(overlap)
    weight = np.linspace(0, np.pi / 2, size)
    result = np.array(sound[:-size], dtype=float)
    result[:size] = result[:size] * np.sin(weight) + sound[-size:] * np.cos(weight)
    return result


def wrap(sound, seconds):
    """For music that repeats: what is longer than the loop continues at its start."""
    size = count(seconds)
    result = np.zeros(size)
    for start in range(0, len(sound), size):
        part = sound[start : start + size]
        result[: len(part)] += part
    return result


def pan(sound, side):
    """Two channels, from -1 for the left one to 1 for the right one"""
    angle = (side + 1) * np.pi / 4
    return np.stack([sound * np.cos(angle), sound * np.sin(angle)], axis=1)


# ---- Files --------------------------------------------------------------------------------------


def save(name, sound, peak=0.8, folder=SOUNDS, quality=4):
    """Writes a .wav file for short sounds, or an .ogg file for long ones. The loudest point becomes `peak`."""
    path = pathlib.Path(folder) / name
    path.parent.mkdir(parents=True, exist_ok=True)
    sound = np.asarray(sound, dtype=float)
    sound = sound - np.mean(sound, axis=0)
    sound = sound * peak / np.max(np.abs(sound))
    channels = 1 if sound.ndim == 1 else sound.shape[1]
    data = np.round(sound * 32767).astype("<i2").tobytes()
    if path.suffix == ".wav":
        with wave.open(str(path), "wb") as file:
            file.setparams((channels, 2, RATE, 0, "NONE", ""))
            file.writeframes(data)
    else:
        command = ["ffmpeg", "-loglevel", "error", "-y", "-f", "s16le", "-ar", str(RATE), "-ac", str(channels), "-i", "-"]
        # Without these flags, the file would be different every time.
        command += ["-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact"]
        command += ["-c:a", "libvorbis", "-q:a", str(quality)] if path.suffix == ".ogg" else []
        subprocess.run([*command, str(path)], input=data, check=True)
    print(f"{path.name}: {len(sound) / RATE:.2f} s, {path.stat().st_size / 1024:.0f} KB")
