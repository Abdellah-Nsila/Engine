# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Draws the images of CarBall: grass, glass, the net and the ball.

python3 tools/art/carball.py

They need numpy and Pillow. All of them repeat without a visible seam, except for those of the ball.
"""

import pathlib

import numpy as np
from PIL import Image

TARGET = pathlib.Path(__file__).resolve().parents[2] / "assets/carball/textures"


def save(name, *channels):
    pixels = np.stack([np.broadcast_to(c, channels[0].shape) for c in channels], axis=-1)
    image = Image.fromarray((np.clip(pixels, 0, 1) * 255 + 0.5).astype(np.uint8))
    image.save(TARGET / f"{name}.png", optimize=True)
    print(name, image.size)


def cloud(size, smallest, largest, seed, stretch=(1, 1)):
    """Soft random spots that repeat, with sizes between two values in pixels. From 0 to 1."""
    noise = np.fft.fft2(np.random.default_rng(seed).normal(size=(size, size)))
    x = np.fft.fftfreq(size)[None, :] * stretch[0]
    y = np.fft.fftfreq(size)[:, None] * stretch[1]
    frequency = np.hypot(x, y)
    band = np.exp(-((frequency * smallest) ** 2)) - np.exp(-((frequency * largest) ** 2))
    result = np.real(np.fft.ifft2(noise * band))
    return np.clip(result / result.std() * 0.2 + 0.5, 0, 1)


def grass():
    size = 512
    blades = cloud(size, 1.6, 9, 1, (1.0, 0.45)) * 0.6 + cloud(size, 1.6, 9, 2, (0.5, 1.0)) * 0.4
    spots = cloud(size, 40, 200, 3)
    light = 0.62 + 0.75 * (blades - 0.5) + 0.22 * (spots - 0.5)
    yellow = 0.08 * cloud(size, 3, 14, 4)
    save("Grass", light * (0.36 + yellow), light * (0.60 + 0.4 * yellow), light * 0.17)


def hexagons():
    """Glass with thin hexagons. The image shows one unit in x and sqrt(3) units in y."""
    size = 512
    x, y = np.meshgrid((np.arange(size) + 0.5) / size, (np.arange(size) + 0.5) / size * np.sqrt(3))
    distances = []
    for i in range(-1, 3):
        for j in range(-1, 3):
            for shift in (0, 0.5):
                distances.append(np.hypot(x - i - shift, y - (j + shift) * np.sqrt(3)))
    # The edge of a cell is where the two closest centers are equally far away.
    nearest = np.partition(np.stack(distances), 1, axis=0)
    edge = (nearest[1] - nearest[0]) * 0.5
    line = np.clip(1.6 - edge / 0.012, 0, 1)
    glow = np.exp(-edge / 0.05)
    save("Hexagons", np.ones_like(x), np.ones_like(x), np.ones_like(x), 0.035 + 0.12 * glow + 0.5 * line)


def net():
    size = 128
    x, y = np.meshgrid((np.arange(size) + 0.5) / size, (np.arange(size) + 0.5) / size)
    along, across = (x + y) % 0.5, (x - y) % 0.5
    edge = np.minimum(np.minimum(along, 0.5 - along), np.minimum(across, 0.5 - across))
    save("Net", np.ones_like(x), np.ones_like(x), np.ones_like(x), np.clip(1.5 - edge / 0.022, 0, 1))


def panel():
    """Dark plates for the curve between the grass and the glass"""
    size = 512
    x, y = np.meshgrid((np.arange(size) + 0.5) / size, (np.arange(size) + 0.5) / size)
    edge = np.minimum(np.minimum(x, 1 - x), np.minimum(y, 1 - y))
    seam = np.clip((edge - 0.006) / 0.006, 0, 1)
    frame = np.clip((np.abs(edge - 0.05) - 0.003) / 0.004, 0, 1)
    light = (0.30 + 0.06 * (cloud(size, 2, 6, 5) - 0.5) + 0.05 * (cloud(size, 30, 160, 6) - 0.5)) * (0.35 + 0.65 * seam)
    light *= 0.75 + 0.25 * frame
    save("Panel", light * 0.95, light, light * 1.1)


def ball():
    """32 plates like on a classic ball: a color image, one for bumps, and one for the lines that glow."""
    width, height = 2048, 1024
    u, v = np.meshgrid((np.arange(width) + 0.5) / width, (np.arange(height) + 0.5) / height)
    longitude, latitude = u * 2 * np.pi, v * np.pi
    point = np.stack([np.sin(latitude) * np.sin(longitude), np.cos(latitude), np.sin(latitude) * np.cos(longitude)], -1)

    golden = (1 + np.sqrt(5)) / 2
    corners = []
    for a in (-1, 1):
        for b in (-golden, golden):
            corners += [(0, a, b), (a, b, 0), (b, 0, a)]
    corners = np.array(corners) / np.hypot(1, golden)
    faces = []
    for i in range(12):
        for j in range(i + 1, 12):
            for k in range(j + 1, 12):
                near = [corners[i] @ corners[j], corners[j] @ corners[k], corners[i] @ corners[k]]
                if min(near) > 0.4:
                    middle = corners[i] + corners[j] + corners[k]
                    faces.append(middle / np.linalg.norm(middle))
    # The five-sided plates are smaller than the six-sided ones.
    values = np.concatenate([point @ corners.T, point @ np.array(faces).T - 0.0302], axis=-1)
    order = np.partition(values, -2, axis=-1)
    edge = (order[..., -1] - order[..., -2]) * 1.35
    is_small = values.argmax(axis=-1) < 12

    seam = np.clip((edge - 0.012) / 0.010, 0, 1)
    ring = np.exp(-(((edge - 0.115) / 0.012) ** 2)) * is_small
    line = np.exp(-((edge / 0.016) ** 2))
    base = np.where(is_small, 0.24, 0.80) * (0.18 + 0.82 * seam)
    inner = np.exp(-(((edge - 0.075) / 0.006) ** 2)) * ~is_small
    base = base * (1 - 0.35 * inner)
    save("Ball", base * 0.97, base * 0.99, base * 1.02)
    save("BallGlow", line * 0.55 + ring, line * 0.8 + ring, line + ring)

    bump = np.clip(edge / 0.035, 0, 1) ** 0.5 * 0.022 - 0.004 * inner
    across = np.gradient(bump, axis=1) * width / (2 * np.pi) / np.maximum(np.sin(latitude), 0.05)
    down = np.gradient(bump, axis=0) * height / np.pi
    normal = np.stack([-across, down, np.ones_like(bump)], -1)
    normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
    save("BallBumps", *(normal[..., i] * 0.5 + 0.5 for i in range(3)))


TARGET.mkdir(parents=True, exist_ok=True)
for draw in (grass, hexagons, net, panel, ball):
    draw()
