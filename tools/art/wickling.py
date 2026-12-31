# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Draws the images of Wickling: the hero, its enemies, the caves and everything in them.

python3 tools/art/wickling.py [name...]

Needs numpy and Pillow. All shapes are distance fields: numbers that say how far a point is from the
edge, negative inside. So shapes can melt together like wax, and every edge is smooth. One unit is
one meter, and y goes up.
"""

import pathlib
import sys

import numpy as np
from PIL import Image

TARGET = pathlib.Path(__file__).resolve().parents[2] / "assets/wickling/textures"
PIXELS = 96  # Per meter
INK = "0a0c18"


def color(code):
    return np.array([int(code[i : i + 2], 16) / 255 for i in (0, 2, 4)])


def mix(a, b, t):
    return a + (b - a) * t


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def melt(a, b, width):
    """Both shapes together, with a soft seam."""
    h = np.clip(0.5 + 0.5 * (b - a) / width, 0, 1)
    return mix(b, a, h) - width * h * (1 - h)


class Canvas:
    """A picture that is some meters wide and high. The origin is at the bottom, in the middle."""

    def __init__(self, width, height, pixels=PIXELS, bottom=0.0):
        self.size = (round(width * pixels), round(height * pixels))
        self.pixel = 1 / pixels
        self.x = ((np.arange(self.size[0]) + 0.5) / pixels - width / 2)[None, :]
        self.y = (height + bottom - (np.arange(self.size[1]) + 0.5) / pixels)[:, None]
        self.color = np.zeros((self.size[1], self.size[0], 3))
        self.alpha = np.zeros((self.size[1], self.size[0]))

    # Shapes

    def ellipse(self, x, y, rx, ry, angle=0.0):
        c, s = np.cos(angle), np.sin(angle)
        dx, dy = self.x - x, self.y - y
        u, v = (dx * c + dy * s) / rx, (-dx * s + dy * c) / ry
        length = np.sqrt(u * u + v * v)
        slope = np.sqrt((u / rx) ** 2 + (v / ry) ** 2) + 1e-9
        return length * (length - 1) / slope

    def circle(self, x, y, r):
        return np.hypot(self.x - x, self.y - y) - r

    def limb(self, *points):
        """A line through points (x, y, radius)."""
        result = None
        for (ax, ay, ar), (bx, by, br) in zip(points, points[1:]):
            dx, dy = bx - ax, by - ay
            t = np.clip(((self.x - ax) * dx + (self.y - ay) * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
            d = np.hypot(self.x - ax - dx * t, self.y - ay - dy * t) - mix(ar, br, t)
            result = d if result is None else np.minimum(result, d)
        return result

    def polygon(self, *points):
        distance = np.full(self.alpha.shape, 1e9)
        inside = np.zeros(self.alpha.shape, bool)
        for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
            dx, dy = bx - ax, by - ay
            px, py = self.x - ax, self.y - ay
            t = np.clip((px * dx + py * dy) / (dx * dx + dy * dy + 1e-12), 0, 1)
            distance = np.minimum(distance, np.hypot(px - dx * t, py - dy * t))
            crosses = (ay > self.y) != (by > self.y)
            inside ^= crosses & (px < dx * py / (dy if abs(dy) > 1e-12 else 1e-12))
        return np.where(inside, -distance, distance)

    def curve(self, *points, steps=8):
        """A closed soft shape through the points, for polygon."""
        points = np.array(points, float)
        count = len(points)
        result = []
        for i in range(count):
            a, b, c, d = (points[(i + k) % count] for k in (-1, 0, 1, 2))
            for t in np.arange(steps) / steps:
                p = 0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t**2 + (3 * b - a - 3 * c + d) * t**3)
                result.append(tuple(p))
        return self.polygon(*result)

    # Paint

    def paint(self, shape, fill, opacity=1.0, soft=0.0):
        shape = np.broadcast_to(shape, self.alpha.shape)
        width = max(self.pixel, soft)
        cover = np.clip(0.5 - shape / width, 0, 1) * opacity
        if soft:
            cover = smooth(0, 1, cover)
        fill = np.broadcast_to(fill, self.color.shape)
        alpha = cover + self.alpha * (1 - cover)
        part = np.where(alpha > 0, cover / np.maximum(alpha, 1e-6), 0)[..., None]
        self.color = mix(self.color, fill, part)
        self.alpha = alpha

    def part(self, shape, fill, depth=0.15, line=0.022, contrast=0.4, light=(-0.45, 0.75)):
        """A rounded part with a dark line around it and light from above."""
        shape = np.broadcast_to(shape, self.alpha.shape)
        if line:
            self.paint(shape - line, color(INK))
        gy, gx = np.gradient(shape, self.pixel)
        length = np.hypot(gx, gy) + 1e-6
        edge = np.clip(1 + shape / depth, 0, 1)
        bright = (gx / length * light[0] - gy / length * light[1]) * edge + 0.5 * np.sqrt(1 - edge**2)
        fill = color(fill) if isinstance(fill, str) else fill
        shade = (1 - contrast) + contrast * 1.25 * np.clip(0.45 + 0.65 * bright, 0, 1.3)
        self.paint(shape, np.clip(fill * shade[..., None], 0, 1))

    def glow(self, x, y, radius, fill, strength):
        d = np.hypot(self.x - x, self.y - y) / radius
        self.paint(np.full(self.alpha.shape, -1.0), color(fill), strength * np.clip(1 - d, 0, 1) ** 2)

    def image(self):
        # Colors reach a little over the edge, or thin dark lines appear when the picture gets smaller.
        pixels = np.dstack([self.color, self.alpha])
        return Image.fromarray((np.clip(pixels, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA")


def save(name, image):
    TARGET.mkdir(parents=True, exist_ok=True)
    image.save(TARGET / f"{name}.png", optimize=True)
    print(name, image.size)


def sheet(name, pictures, columns):
    width, height = pictures[0].size
    rows = -(-len(pictures) // columns)
    image = Image.new("RGBA", (width * columns, height * rows))
    for i, picture in enumerate(pictures):
        image.paste(picture, (i % columns * width, i // columns * height))
    save(name, image)


# The hero: a small candle in a coat


def hero_pose(
    feet=((-0.09, 0.0), (0.10, 0.0)), lift=0.0, lean=0.0, stretch=1.0, tail=((-0.30, 0.02), (-0.52, -0.06)),
    arm=(0.20, 0.42), pin=None, blink=False, look=0.0, sad=False,
):
    """Everything is relative to the hip. The pin is (x, y, angle) of its middle, or it hangs on the back."""
    c = Canvas(2.25, 2.25, bottom=-0.6)
    hip = np.array([0.0, 0.27 + lift])
    s, k = np.sin(lean), np.cos(lean)

    def at(x, y):
        y = y * stretch
        return hip[0] + x * k + y * s, hip[1] + y * k - x * s

    def pin_shape(x, y, angle, length=0.56):
        dx, dy = np.cos(angle) * length, np.sin(angle) * length
        c.part(c.limb((x - dx * 0.62, y - dy * 0.62, 0.028), (x + dx, y + dy, 0.006)), "e9d8a2", 0.03, 0.018)
        c.part(c.circle(x - dx * 0.68, y - dy * 0.68, 0.05), "d79a3c", 0.05, 0.018)

    if pin is None:
        pin_shape(*at(-0.17, 0.22), np.pi * 0.5 + 0.55 - lean)
    # The scarf flies behind it.
    neck = at(-0.05, 0.36)
    a, b = (np.add(neck, t) for t in tail)
    c.part(c.limb((*neck, 0.055), (*a, 0.06), (*b, 0.022)), "d9552b", 0.06)
    # The far leg, the coat, the near leg
    for i, (fx, fy) in enumerate(feet):
        hx, hy = at(-0.05 + 0.1 * i, 0.02)
        middle = ((hx + fx) / 2 + 0.03, (hy + fy + 0.05) / 2)
        c.part(c.limb((hx, hy, 0.06), (*middle, 0.055), (fx, fy + 0.05, 0.05), (fx + 0.06, fy + 0.045, 0.045)), "23264a", 0.05)
    coat = c.curve(
        at(-0.10, 0.40), at(0.10, 0.40), at(0.17, 0.20), at(0.23, -0.04), at(0.10, -0.075), at(0.0, -0.05),
        at(-0.12, -0.08), at(-0.25, -0.03), at(-0.17, 0.20))
    c.part(coat, "3a4080", 0.16, contrast=0.55)
    c.part(c.limb((*at(-0.12, 0.375), 0.055), (*at(0.12, 0.365), 0.06)), "ee6b35", 0.06)
    if pin:
        pin_shape(*pin)
    shoulder = at(0.03, 0.29)
    c.part(c.limb((*shoulder, 0.055), (hip[0] + arm[0], hip[1] + arm[1] - 0.2, 0.045)), "454c94", 0.05)
    # The head melts a little.
    x, y = at(0.02, 0.63)
    head = melt(c.ellipse(x, y, 0.27, 0.25, -lean), c.ellipse(*at(0.02, 0.50), 0.235, 0.15, -lean), 0.12)
    rim = c.ellipse(*at(0.02, 0.84), 0.20, 0.075, -lean)
    head = melt(head, rim, 0.09)
    for dx, top, length, r in ((-0.21, 0.62, 0.19, 0.042), (-0.09, 0.50, 0.17, 0.045), (0.25, 0.60, 0.10, 0.034)):
        head = melt(head, c.limb((*at(dx, top), r), (*at(dx - 0.01, top - length), r * 1.15)), 0.05)
    c.part(head, "f6ead2", 0.26, contrast=0.36)
    c.paint(c.ellipse(*at(0.02, 0.86), 0.135, 0.032, -lean), color("d8b98a"))
    c.part(c.limb((*at(0.02, 0.86), 0.016), (*at(0.035, 0.95), 0.013)), "3b2a24", 0.02, 0.0)
    for ex in (0.045, 0.185):
        px, py = at(ex + look, 0.60)
        if blink:
            c.paint(c.limb((px - 0.035, py - 0.01, 0.013), (px + 0.035, py - 0.01, 0.013)), color(INK))
        else:
            c.paint(c.ellipse(px, py, 0.043, 0.085, -lean), color(INK))
            c.paint(c.circle(px + 0.013, py + 0.035, 0.014), color("fff3d8"))
        if sad:
            c.paint(c.limb((px - 0.05, py + 0.10, 0.014), (px + 0.045, py + 0.065, 0.014)), color(INK))
    return c.image()


def hero():
    frames = []
    wave = lambda i, n, shift=0.0: np.sin(2 * np.pi * (i / n + shift))
    for i in range(6):  # 0: stands
        breath = wave(i, 6)
        frames.append(hero_pose(
            stretch=1.0 + 0.018 * breath, tail=((-0.22, -0.10 + 0.01 * breath), (-0.33, -0.30 + 0.03 * breath)), blink=i == 5))
    frames.append(hero_pose(feet=((-0.12, 0.0), (0.13, 0.0)), lift=-0.10, stretch=0.86, tail=((-0.25, 0.10), (-0.40, 0.22))))  # 6: lands
    frames.append(hero_pose(feet=((-0.10, 0.0), (0.11, 0.0)), lift=-0.04, stretch=0.94, tail=((-0.25, 0.0), (-0.42, -0.08))))  # 7
    for i in range(8):  # 8: runs
        a, b = 2 * np.pi * i / 8, 2 * np.pi * i / 8 + np.pi
        foot = lambda p: (0.25 * np.cos(p), max(0.0, 0.17 * np.sin(p)))
        frames.append(hero_pose(
            feet=(foot(b), foot(a)), lift=0.025 + 0.03 * abs(np.sin(a)), lean=0.16,
            tail=((-0.28, 0.05 + 0.03 * np.sin(a)), (-0.54, 0.05 + 0.07 * np.sin(a + 1.2))), arm=(0.18 + 0.08 * np.cos(b), 0.36)))
    frames.append(hero_pose(feet=((-0.13, 0.02), (0.13, 0.12)), lift=0.05, lean=0.05, stretch=1.08, tail=((-0.18, -0.14), (-0.26, -0.40))))  # 16: rises
    frames.append(hero_pose(feet=((-0.14, 0.06), (0.12, 0.10)), lift=0.04, tail=((-0.26, 0.0), (-0.46, -0.05))))  # 17: top of the jump
    for i in range(2):  # 18: falls
        frames.append(hero_pose(
            feet=((-0.15, 0.10), (0.15, 0.05)), lift=0.05, lean=-0.04, stretch=1.03, tail=((-0.17, 0.20), (-0.24 + 0.05 * i, 0.46)), arm=(0.27, 0.50)))
    for i in range(2):  # 20: dashes
        frames.append(hero_pose(
            feet=((-0.34, 0.10), (-0.20, 0.03)), lift=0.02, lean=0.62, stretch=1.05, tail=((-0.36, 0.0), (-0.72, 0.03 - 0.06 * i)), arm=(0.05, 0.30)))
    for i in range(2):  # 22: slides down a wall. It looks away from the wall.
        frames.append(hero_pose(
            feet=((-0.23, 0.10), (-0.20, -0.06)), lift=0.05, lean=-0.10, tail=((-0.12, 0.22), (-0.10 + 0.05 * i, 0.46)), arm=(-0.20, 0.55)))
    poses = [  # 24: hits forward
        dict(lean=-0.10, arm=(-0.10, 0.62), pin=(-0.18, 0.80, 2.3)), dict(lean=0.20, arm=(0.30, 0.42), pin=(0.44, 0.52, 0.10)),
        dict(lean=0.24, arm=(0.30, 0.34), pin=(0.44, 0.40, -0.20)), dict(lean=0.12, arm=(0.24, 0.26), pin=(0.36, 0.28, -0.60)),
        dict(lean=-0.05, arm=(0.12, 0.42), pin=(0.22, 0.45, 0.60)), dict(lean=0.0, arm=(0.16, 0.66), pin=(0.18, 0.98, 1.50)),  # 28: up
        dict(lean=-0.06, arm=(0.04, 0.66), pin=(0.02, 0.98, 1.85)), dict(lean=-0.04, arm=(-0.04, 0.56), pin=(-0.12, 0.80, 2.40)),
        dict(lean=0.10, arm=(0.22, 0.30), pin=(0.24, 0.30, -0.70)), dict(lean=0.12, arm=(0.12, 0.14), pin=(0.14, 0.02, -1.45)),  # 32: down
        dict(lean=0.06, arm=(0.04, 0.12), pin=(0.02, 0.00, -1.75)), dict(lean=0.0, arm=(-0.06, 0.20), pin=(-0.12, 0.12, -2.20))]
    for i, pose in enumerate(poses):
        air = i >= 8
        frames.append(hero_pose(
            feet=((-0.17, 0.12), (0.13, 0.16)) if air else ((-0.16, 0.0), (0.17, 0.0)), lift=0.06 if air else 0.0,
            tail=((-0.28, 0.06), (-0.50, 0.02 + 0.06 * (i % 4))), **pose))
    for i in range(2):  # 36: is hurt
        frames.append(hero_pose(
            feet=((0.02, 0.05), (0.26, 0.08)), lift=0.05, lean=-0.35, tail=((0.05, 0.24), (0.18, 0.40)), arm=(0.30, 0.44), blink=i == 0, sad=True))
    for i in range(2):  # 38: heals
        frames.append(hero_pose(
            feet=((-0.13, 0.0), (0.14, 0.0)), lift=-0.12, stretch=0.88 + 0.02 * i, blink=True, tail=((-0.25, 0.08 + 0.04 * i), (-0.40, 0.18 + 0.08 * i)), arm=(0.10, 0.36)))
    sheet("Hero", frames, 8)


# Enemies. All of them look to the right, like the hero.


def creeper():
    """A beetle that walks along the ground."""
    frames = []
    for i in range(6):
        c = Canvas(1.5, 1.0, bottom=-0.08)
        p = 2 * np.pi * i / 6
        bob = 0.015 * np.sin(2 * p)
        for k, x in enumerate((-0.30, -0.10, 0.12, 0.30)):
            q = p + k * np.pi * 0.5
            foot = x + 0.09 * np.cos(q)
            c.part(c.limb((x, 0.20 + bob, 0.04), (mix(x, foot, 0.5) + 0.05, 0.13, 0.035), (foot, 0.035 + max(0, 0.06 * np.sin(q)), 0.03)), "2a2030", 0.04)
        c.part(c.ellipse(0.42, 0.24 + bob, 0.17, 0.14), "5b4350", 0.12)
        for side in (0.0, 0.07):
            c.part(c.limb((0.50 + side * 0.5, 0.32 + bob, 0.02), (0.60 + side, 0.45 + bob + 0.02 * np.sin(p + side * 9), 0.012)), "2a2030", 0.02, 0.012)
        shell = np.maximum(c.ellipse(-0.04, 0.20 + bob, 0.47, 0.45), 0.14 + bob - c.y)
        c.part(shell, "6d4a63", 0.30, contrast=0.6)
        for x, y, r in ((-0.22, 0.40, 0.055), (0.0, 0.50, 0.07), (0.20, 0.38, 0.05), (-0.08, 0.30, 0.04)):
            c.paint(c.ellipse(x, y + bob, r * 1.2, r), color("4a2f48"))
            c.paint(c.ellipse(x, y + bob, r * 0.8, r * 0.6), color("ff9b54"), 0.75)
        c.paint(c.ellipse(0.49, 0.26 + bob, 0.035, 0.045), color("ffcf5a"))
        c.paint(c.circle(0.50, 0.26 + bob, 0.016), color(INK))
        frames.append(c.image())
    sheet("Creeper", frames, 6)


def moth_picture(flap, size=1.0, fold=0.0, fierce=False):
    c = Canvas(1.8, 2.0, bottom=-0.8)
    lift = 0.42 * flap
    for far, x, tint in ((True, 0.05, "8a86a8"), (False, -0.05, "b9b4d2")):
        t = 0.06 if far else 0.0
        wing = c.curve(
            (x + 0.03, 0.10), (x - 0.25, 0.28 + lift + t), (x - 0.58 - fold, 0.32 + lift * 1.25 + t), (x - 0.70 - fold, 0.10 + lift + t),
            (x - 0.50 - fold, -0.10 + lift * 0.55), (x - 0.42, -0.22 + lift * 0.30), (x - 0.15, -0.12), steps=6)
        c.part(wing, tint, 0.10, contrast=0.45)
        ex, ey = x - 0.44 - fold * 0.7, 0.14 + lift * 0.92 + t
        c.paint(c.ellipse(ex, ey, 0.10, 0.085), color("4b4568"))
        c.paint(c.ellipse(ex, ey, 0.055, 0.045), color("e8a35c"))
    body = melt(c.ellipse(0.02, 0.0, 0.20, 0.17), c.limb((-0.02, -0.04, 0.12), (-0.20, -0.22, 0.05)), 0.08)
    body = body + 0.012 * np.sin(c.x * 90) * np.sin(c.y * 80)
    c.part(body, "d8d3e6", 0.18, contrast=0.4)
    c.part(c.ellipse(0.20, 0.07, 0.14, 0.13), "e6e1f0", 0.12, contrast=0.35)
    for dy in (0.0, 0.06):
        c.part(c.limb((0.24, 0.17, 0.016), (0.36, 0.28 + dy, 0.012), (0.44, 0.27 + dy * 1.8, 0.022)), "8a86a8", 0.02, 0.012)
    c.paint(c.ellipse(0.26, 0.08, 0.04, 0.055), color("c23a3a" if fierce else "2a1a2a"))
    c.paint(c.circle(0.272, 0.10, 0.013), color("ffe0d0"))
    return c.image()


def moth():
    sheet("Moth", [moth_picture(np.cos(2 * np.pi * i / 6)) for i in range(6)] + [moth_picture(0.75, fold=0.1, fierce=True), moth_picture(0.6, fold=0.14, fierce=True)], 4)


def spitter():
    """A bulb with roots. It breathes, fills itself and spits."""
    frames = []
    for wide, high, mouth in ((1.0, 1.0, 0.06), (1.03, 0.97, 0.06), (1.12, 0.96, 0.03), (1.20, 1.02, 0.02), (0.86, 1.18, 0.13), (0.94, 1.05, 0.10)):
        c = Canvas(1.4, 1.4, bottom=-0.08)
        for x, y in ((-0.45, 0.02), (-0.24, -0.02), (0.22, -0.02), (0.46, 0.02)):
            c.part(c.limb((x * 0.4, 0.22, 0.08), (x * 0.8, 0.12, 0.06), (x * 1.1, y + 0.02, 0.03)), "33402f", 0.05)
        body = melt(c.ellipse(0, 0.42 * high, 0.36 * wide, 0.36 * high), c.ellipse(0, 0.80 * high, 0.17 + mouth * 0.5, 0.12), 0.14)
        c.part(body, "5f7d4e", 0.28, contrast=0.6)
        for x, y, r in ((-0.17, 0.42, 0.06), (0.02, 0.30, 0.07), (0.19, 0.48, 0.05)):
            c.paint(c.circle(x * wide, y * high, r), color("b7f06c"), 0.8)
            c.paint(c.circle(x * wide, y * high, r * 1.7), color("b7f06c"), 0.22, soft=0.05)
        c.paint(c.ellipse(0, 0.87 * high, 0.10 + mouth, 0.05 + mouth * 0.4), color("1a2416"))
        for x in (-0.12, 0.12):
            c.paint(c.ellipse(x * wide, 0.64 * high, 0.032, 0.045), color("fff0a0"))
            c.paint(c.circle(x * wide, 0.64 * high, 0.015), color(INK))
        frames.append(c.image())
    sheet("Spitter", frames, 6)
    c = Canvas(0.5, 0.5, bottom=-0.25)
    c.paint(c.circle(0, 0, 0.17), color("b7f06c"), 0.35, soft=0.14)
    c.part(c.circle(0, 0, 0.105), "c9ff7a", 0.10, 0.0, contrast=0.3)
    save("Glob", c.image())


def queen_picture(flap, dive=0.0, dazed=False):
    """The large moth at the end. 6 meters wide with open wings"""
    c = Canvas(7.0, 5.0, 64, bottom=-2.1)
    for side in (-1, 1):
        def at(x, y):
            return side * (x * (1 - 0.35 * dive)), y + 0.22 * dive * x
        lift = 0.55 * flap
        low = c.curve(
            at(0.15, -0.15), at(0.9, -0.05 + lift * 0.2), at(1.75, -0.55 + lift * 0.5), at(1.65, -1.25 + lift * 0.45), at(1.0, -1.55 + lift * 0.3), at(0.35, -0.9), steps=8)
        c.part(low, "4a3d63", 0.35, 0.035, 0.55)
        c.paint(c.ellipse(*at(1.15, -0.85 + lift * 0.4), 0.30, 0.24), color("2b2140"))
        c.paint(c.ellipse(*at(1.15, -0.85 + lift * 0.4), 0.17, 0.13), color("e88b4a"))
        high = c.curve(
            at(0.1, 0.25), at(0.8, 0.95 + lift * 0.6), at(2.0, 1.45 + lift * 1.25), at(2.95, 1.25 + lift * 1.6), at(2.75, 0.55 + lift * 1.3),
            at(2.05, 0.10 + lift * 0.9), at(1.25, -0.20 + lift * 0.4), at(0.4, -0.25), steps=8)
        c.part(high, "6b5a8c", 0.40, 0.035, 0.55)
        for x, y, r in ((1.75, 0.70 + lift, 0.42),):
            c.paint(c.ellipse(*at(x, y), r, r * 0.85), color("2b2140"))
            c.paint(c.ellipse(*at(x, y), r * 0.68, r * 0.56), color("f0a04e"))
            c.paint(c.ellipse(*at(x, y), r * 0.36, r * 0.34), color("1b1226"))
            c.paint(c.circle(*at(x + 0.06, y + 0.08), r * 0.12), color("fff0d0"))
        for k in range(4):
            x = 1.0 + 0.5 * k
            c.paint(c.limb((*at(0.35, 0.20), 0.022), (*at(x, 0.35 + 0.28 * k + lift * (0.4 + 0.25 * k)), 0.008)), color("3b2f56"), 0.8)
    fur = 0.03 * np.sin(c.x * 40 + 3 * np.sin(c.y * 21)) * np.sin(c.y * 37)
    body = melt(c.ellipse(0, 0.05, 0.50, 0.62), c.limb((0, -0.3, 0.42), (0, -1.25, 0.16)), 0.25) + fur
    c.part(body, "8f84a8", 0.45, 0.035, 0.6)
    for y, w in ((-0.55, 0.40), (-0.82, 0.32), (-1.06, 0.24)):
        c.paint(c.limb((-w * 0.8, y + 0.05, 0.03), (0, y, 0.045), (w * 0.8, y + 0.05, 0.03)), color("4a3d63"), 0.8)
    collar = c.ellipse(0, 0.52, 0.56, 0.27) + 0.05 * np.sin(np.arctan2(c.y - 0.5, c.x) * 16)
    c.part(collar, "d9d2e6", 0.22, 0.03, 0.45)
    c.part(c.ellipse(0, 0.86, 0.37, 0.33), "b5abc9", 0.30, 0.035, 0.5)
    for side in (-1, 1):
        c.part(c.limb((side * 0.14, 1.12, 0.045), (side * 0.42, 1.50, 0.035), (side * 0.85, 1.62, 0.05), (side * 1.08, 1.46, 0.02)), "8f84a8", 0.05, 0.025)
        for k in range(5):
            t = k / 4
            x, y = mix(0.40, 1.0, t), 1.49 + 0.13 * np.sin(np.pi * t)
            c.paint(c.limb((side * x, y, 0.022), (side * (x + 0.06), y - 0.20, 0.008)), color("8f84a8"))
        if dazed:
            for turn in (0.7, -0.7):
                d = np.array([np.cos(turn), np.sin(turn)]) * 0.09
                c.paint(c.limb((side * 0.17 - d[0], 0.88 - d[1], 0.022), (side * 0.17 + d[0], 0.88 + d[1], 0.022)), color(INK))
        else:
            c.paint(c.ellipse(side * 0.17, 0.88, 0.12, 0.15, side * 0.35), color(INK))
            c.paint(c.ellipse(side * 0.17, 0.87, 0.075, 0.10, side * 0.35), color("ff5a3c"))
            c.paint(c.circle(side * 0.17 + 0.02, 0.92, 0.028), color("ffe8c8"))
    return c.image()


def queen():
    sheet("Queen", [queen_picture(np.cos(2 * np.pi * i / 6)) for i in range(6)] + [queen_picture(1.0, 0.9), queen_picture(-0.9, 0.0, True)], 4)


# The caves

ROCK = 96  # Pixels per tile
REPEAT = 4  # The pattern of the rock repeats after this many tiles.


def cloud(shape, smallest, largest, seed):
    """Soft random spots that repeat, with sizes between two values in pixels. From 0 to 1."""
    noise = np.fft.fft2(np.random.default_rng(seed).normal(size=shape))
    frequency = np.hypot(np.fft.fftfreq(shape[1])[None, :], np.fft.fftfreq(shape[0])[:, None])
    band = np.exp(-((frequency * smallest) ** 2)) - np.exp(-((frequency * largest) ** 2))
    result = np.real(np.fft.ifft2(noise * band))
    return np.clip(result / result.std() * 0.2 + 0.5, 0, 1)


def stones(size, count, seed):
    """Round stones side by side that repeat: how far it is to the gap, and a number for every stone."""
    random = np.random.default_rng(seed)
    cell = size / count
    x, y = np.meshgrid(np.arange(size) + 0.5, np.arange(size) + 0.5)
    first, second, name = np.full((size, size), 1e9), np.full((size, size), 1e9), np.zeros((size, size))
    for i in range(count):
        for j in range(count):
            px, py = (i + 0.5 + random.uniform(-0.38, 0.38)) * cell, (j + 0.5 + random.uniform(-0.38, 0.38)) * cell
            value = random.uniform()
            dx, dy = np.abs(x - px), np.abs(y - py)
            d = np.hypot(np.minimum(dx, size - dx), np.minimum(dy, size - dy) * 1.25)
            second = np.where(d < first, first, np.minimum(second, d))
            name = np.where(d < first, value, name)
            first = np.minimum(first, d)
    return (second - first) / cell, name


def rock():
    """A tile lies between the centers of four fields of the map. The number of its column says which of
    them are rock: 1 top left, 2 top right, 4 bottom left, 8 bottom right. The row is the place in the pattern."""
    size, border = ROCK * REPEAT, 2
    gap, name = stones(size, 9, 5)
    large, _ = stones(size, 4, 11)
    rough = cloud((size, size), 3, 14, 6)
    height = smooth(0.0, 0.45, gap) * (0.75 + 0.35 * name) + 0.18 * rough
    wrap = lambda a: np.pad(a, border, mode="wrap")
    slope_y, slope_x = np.gradient(wrap(height) * 9)
    height, gap, name, large, rough = map(wrap, (height, gap, name, large, rough))
    light = np.clip(0.62 + 0.9 * (slope_y * 0.8 + slope_x * -0.35) * -1.0, 0.25, 1.5)
    cell = ROCK + 2 * border
    image = Image.new("RGBA", (cell * 16, cell * REPEAT * REPEAT))
    t = np.clip((np.arange(cell) - border + 0.5) / ROCK, 0, 1)
    u, v = np.meshgrid(smooth(0, 1, t), smooth(0, 1, t))
    for row in range(REPEAT * REPEAT):
        left, top = row % REPEAT * ROCK, row // REPEAT * ROCK
        part = (slice(top, top + cell), slice(left, left + cell))
        for mask in range(1, 16):
            corners = [float(mask >> i & 1) for i in range(4)]
            solid = mix(mix(corners[0], corners[1], u), mix(corners[2], corners[3], u), v)
            field = solid + (0.17 * (height[part] - 0.72) + 0.05 * (rough[part] - 0.5)) * np.minimum(1, 6 * solid * (1 - solid) + 0.0)
            inside = field - 0.5
            dy, dx = np.gradient(solid)
            up = np.clip(dy * 60, 0, 1)
            deep = smooth(0.0, 0.40, inside)
            shade = mix(0.62, 0.13, deep) * mix(light[part], 1.0, deep * 0.75)
            shade *= 1 - 0.55 * np.exp(-gap[part] / 0.05) * (1 - 0.7 * deep)
            shade *= 0.88 + 0.24 * name[part] * (1 - deep)
            shade += 0.022 * smooth(0.0, 0.12, large[part]) * deep
            rim = np.exp(-np.maximum(inside, 0) / 0.045)
            shade += rim * (0.10 + 0.42 * up)
            cover = np.clip(inside * ROCK * 0.75 + 0.5, 0, 1)
            pixels = np.dstack([shade * 0.96, shade, shade * 1.03, cover])
            tile = Image.fromarray((np.clip(pixels, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA")
            image.paste(tile, (mask * cell, row * cell))
    save("Rock", image)


def props():
    frames = []
    for left, right in ((True, False), (False, False), (False, True), (True, True)):  # A ledge: both ends and the middle
        c = Canvas(1.0, 0.5, bottom=-0.42)
        a, b = -0.46 if left else -0.7, 0.46 if right else 0.7
        c.part(np.maximum(np.maximum(-0.20 - c.y, c.y + 0.02), np.maximum(a - c.x, c.x - b)) - 0.02, "b8a68c", 0.10, 0.02, 0.6)
        for x in (-0.17, 0.2):
            c.paint(c.limb((x, -0.03, 0.006), (x + 0.02, -0.20, 0.006)), color("4a4036"), 0.7)
        c.paint(c.limb((a + 0.03, -0.015, 0.012), (b - 0.03, -0.015, 0.012)), color("efe2c6"), 0.7)
        for x, side in ((-0.34, left), (0.34, right)):
            if side:
                c.part(c.limb((x, -0.24, 0.035), (x * 0.8, -0.38, 0.018)), "8a7860", 0.04, 0.015)
        frames.append(c.image())
    sheet("Ledge", frames, 4)

    frames = []
    random = np.random.default_rng(3)
    for k in range(2):
        c = Canvas(1.0, 0.9, bottom=-0.12)
        for x in np.linspace(-0.42, 0.42, 6) + random.uniform(-0.04, 0.04, 6):
            tip, bend = random.uniform(0.42, 0.70), random.uniform(-0.12, 0.12)
            c.part(c.limb((x, -0.06, 0.075), (x + bend * 0.5, tip * 0.55, 0.045), (x + bend, tip, 0.004)), "8d6a80", 0.07, 0.018, 0.6)
            c.paint(c.limb((x + bend * 0.7, tip * 0.75, 0.012), (x + bend, tip, 0.004)), color("ffd9d0"), 0.8)
        frames.append(c.image())
    sheet("Thorns", frames, 2)

    frames = []
    for lit in (False, True):  # Where the hero rests
        c = Canvas(1.6, 2.6, bottom=-0.06)
        c.part(c.limb((-0.34, 0.03, 0.05), (0.34, 0.03, 0.05)), "5d6478", 0.06)
        c.part(c.limb((0, 0.05, 0.055), (0, 2.05, 0.04), (0.06, 2.25, 0.04), (0.24, 2.32, 0.035), (0.40, 2.22, 0.03)), "5d6478", 0.05)
        c.part(c.circle(0.40, 2.17, 0.045), "7b849c", 0.04)
        if lit:
            c.glow(0.40, 1.80, 0.75, "ffb45a", 0.75)
        c.part(c.polygon((0.24, 1.98), (0.56, 1.98), (0.50, 2.10), (0.30, 2.10)), "7b849c", 0.06)
        c.part(c.polygon((0.26, 1.62), (0.54, 1.62), (0.58, 1.96), (0.22, 1.96)), "ffd37a" if lit else "35405a", 0.12, contrast=0.25)
        for x in (0.33, 0.47):
            c.paint(c.limb((x, 1.63, 0.010), (x + (x - 0.40) * 0.35, 1.95, 0.010)), color("3a4055"))
        c.part(c.limb((0.27, 1.60, 0.028), (0.53, 1.60, 0.028)), "7b849c", 0.03)
        if lit:
            c.paint(c.ellipse(0.40, 1.76, 0.055, 0.11), color("fffbe6"))
        frames.append(c.image())
    sheet("Lantern", frames, 2)

    c = Canvas(1.0, 4.0)  # A gate of thorny iron
    for x in (-0.32, 0.0, 0.32):
        c.part(c.limb((x, 0.05, 0.05), (x, 3.95, 0.05)), "6a6276", 0.05)
        c.part(c.limb((x, 0.16, 0.06), (x, 0.0, 0.004)), "8a8098", 0.05)
    for y in (0.7, 1.7, 2.7, 3.6):
        c.part(c.limb((-0.40, y, 0.045), (0.40, y, 0.045)), "8a8098", 0.05)
    save("Gate", c.image())

    c = Canvas(3.4, 2.4, bottom=-0.06)  # The great light at the end
    c.part(c.curve((-0.75, 0.0), (0.75, 0.0), (0.45, 0.35), (0.32, 0.9), (0.5, 1.2), (-0.5, 1.2), (-0.32, 0.9), (-0.45, 0.35)), "646b80", 0.25, 0.03, 0.6)
    c.part(np.maximum(c.ellipse(0, 1.75, 1.35, 0.85), c.y - 1.75), "7d869d", 0.35, 0.03, 0.6)
    c.part(c.ellipse(0, 1.75, 1.36, 0.16), "565d72", 0.12, 0.03, 0.5)
    c.paint(c.ellipse(0, 1.76, 1.16, 0.10), color("1b1e2b"))
    for x in (-0.8, 0.0, 0.8):
        c.part(c.circle(x, 1.38 - 0.12 * (x == 0), 0.09), "e0a04c", 0.08, 0.02)
    save("Beacon", c.image())

    c = Canvas(1.0, 1.0, bottom=-0.5)  # A gust of wind in a drop of glass: who has it can dash.
    c.paint(c.circle(0, 0, 0.44), color("8fe6ff"), 0.35, soft=0.35)
    c.part(c.circle(0, 0, 0.27), "2c5f78", 0.25, 0.02, 0.5)
    for turn in (0.3, 2.4, 4.5):
        angle = turn + np.linspace(0, 2.0, 9)
        r = np.linspace(0.21, 0.03, 9)
        c.paint(c.limb(*[(np.cos(a) * q, np.sin(a) * q, w) for a, q, w in zip(angle, r, np.linspace(0.008, 0.030, 9))]), color("d8f8ff"))
    c.paint(c.ellipse(-0.10, 0.13, 0.055, 0.03, 0.7), color("ffffff"), 0.9)
    save("Wind", c.image())


def plants():
    """The first row grows on the ground, the second one hangs down. Their roots are at the edge of the picture."""
    random = np.random.default_rng(8)
    frames = []
    for k in range(3):  # Grass
        c = Canvas(1.0, 1.0)
        for x in np.sort(random.uniform(-0.36, 0.36, 13)):
            high, bend = random.uniform(0.18, 0.52), random.uniform(-0.18, 0.18)
            dark = random.uniform(0.55, 1.0)
            c.paint(c.limb((x, -0.03, 0.026), (x + bend * 0.4, high * 0.6, 0.018), (x + bend, high, 0.003)), color("7fb3a0") * dark)
        frames.append(c.image())
    c = Canvas(1.0, 1.0)  # Fern
    for side in (-1, 1, 0.25):
        points = [(side * 0.40 * t, 0.62 * np.sin(t * 2.1) * (1 if abs(side) == 1 else 1.35), 0.018 * (1.2 - t)) for t in np.linspace(0, 1, 9)]
        c.paint(c.limb(*points), color("6a9c86"))
        for (x, y, _), t in zip(points[1:], np.linspace(0.1, 1, 8)):
            for up in (-1, 1):
                c.paint(c.limb((x, y, 0.018), (x + side * 0.05, y + up * 0.12 * (1.1 - t), 0.004)), color("7fb3a0") * (0.8 + 0.2 * up))
    frames.append(c.image())
    for k, cap in enumerate(("58d6d0", "f0a860")):  # Mushrooms that glow
        c = Canvas(1.0, 1.0)
        for x, high, wide in ((-0.18, 0.30, 0.13), (0.08, 0.52, 0.20), (0.29, 0.22, 0.10)):
            c.glow(x, high, wide * 2.4, cap, 0.35)
            c.part(c.limb((x - 0.02, -0.02, 0.035), (x, high, 0.026)), "d8d2c4", 0.04, 0.012)
            c.part(np.maximum(c.ellipse(x, high - 0.02, wide, wide * 0.72), high - 0.03 - c.y), cap, 0.12, 0.014, 0.35)
            c.paint(c.circle(x - wide * 0.35, high + wide * 0.25, wide * 0.14), color("ffffff"), 0.7)
        frames.append(c.image())
    c = Canvas(1.0, 1.0)  # Stones
    for x, r in ((-0.20, 0.13), (0.14, 0.18), (0.36, 0.08)):
        c.part(c.ellipse(x, r * 0.45, r, r * 0.75), "8d99a5", 0.12, 0.015, 0.6)
    frames.append(c.image())
    c = Canvas(1.0, 1.0)  # Crystals
    for x, high, bend, r in ((-0.20, 0.38, -0.12, 0.07), (0.16, 0.46, 0.13, 0.08), (0.0, 0.66, 0.0, 0.10)):
        c.glow(x + bend * 0.5, high * 0.6, 0.30, "9fc4ff", 0.25)
        dx, dy = bend, high
        shape = c.polygon((x - r, -0.02), (x - r + dx * 0.75, dy * 0.75), (x + dx, dy), (x + r + dx * 0.75, dy * 0.72), (x + r, -0.02))
        c.part(shape, "7fa8e8", 0.08, 0.014, 0.5)
        c.paint(c.limb((x - r * 0.3, 0.05, 0.008), (x - r * 0.3 + dx * 0.75, dy * 0.75, 0.008)), color("e8f2ff"), 0.8)
    frames.append(c.image())
    for k in range(3):  # Roots
        c = Canvas(1.0, 1.0, bottom=-1.0)
        for x in random.uniform(-0.34, 0.34, 6):
            long, bend = random.uniform(0.25, 0.85), random.uniform(-0.14, 0.14)
            c.paint(c.limb((x, 0.03, 0.028), (x + bend, -long * 0.5, 0.018), (x + bend * 0.4, -long, 0.003)), color("8a7a70") * random.uniform(0.6, 1.0))
        frames.append(c.image())
    for k in range(3):  # Vines with leaves
        c = Canvas(1.0, 1.0, bottom=-1.0)
        for x in random.uniform(-0.28, 0.28, 2 + k % 2):
            long = random.uniform(0.55, 0.95)
            t = np.linspace(0, 1, 10)
            points = [(x + 0.05 * np.sin(q * 7 + x * 20), 0.03 - q * long, 0.012) for q in t]
            c.paint(c.limb(*points), color("5f8a72"))
            for i, (px, py, _) in enumerate(points[1:]):
                side = 1 if i % 2 else -1
                c.paint(c.ellipse(px + side * 0.05, py - 0.02, 0.052, 0.024, side * -0.6), color("7fb38f") * random.uniform(0.65, 1.0))
        frames.append(c.image())
    c = Canvas(1.0, 1.0, bottom=-1.0)  # A web
    for a in np.linspace(np.pi, 2 * np.pi, 7):
        c.paint(c.limb((0, 0.0, 0.004), (0.48 * np.cos(a), 0.7 * np.sin(a), 0.004)), color("dfe6f0"), 0.45)
    for r in (0.16, 0.28, 0.40):
        c.paint(np.abs(np.hypot(c.x, c.y / 1.45) - r + 0.015 * np.cos(np.arctan2(c.y, c.x) * 12)) - 0.004, color("dfe6f0"), 0.35)
    frames.append(c.image())
    c = Canvas(1.0, 1.0, bottom=-1.0)  # A chain
    for i in range(9):
        y = 0.02 - i * 0.105
        c.paint(np.abs(c.ellipse(0, y, 0.035 if i % 2 else 0.018, 0.062)) - 0.011, color("7a8296"))
    frames.append(c.image())
    sheet("Plants", frames, 8)


def effects():
    frames = []
    for i, (start, end, width) in enumerate(((1.25, 0.1, 0.30), (1.15, -0.95, 0.42), (0.45, -1.20, 0.30), (-0.45, -1.25, 0.12))):
        c = Canvas(2.4, 2.4, bottom=-1.2)  # The trace of the pin. The center is the hand.
        angle = np.arctan2(c.y, c.x)
        t = np.clip((angle - end) / (start - end), 0, 1)
        r = np.hypot(c.x / 1.12, c.y * 1.12)
        thick = width * np.sin(np.pi * np.clip(t, 0, 1)) ** 0.8 * (0.35 + 0.65 * (1 - t))
        inside = np.maximum(r - 1.0, 1.0 - thick - r)
        inside = np.where((angle > end) & (angle < start), inside, 1.0)
        fade = np.clip((r - (1.0 - thick)) / np.maximum(thick, 1e-3), 0, 1) ** 1.2
        c.paint(inside, color("ffe9b8"), 1.0)
        c.alpha = c.alpha * (0.15 + 0.85 * fade)
        c.paint(np.where(inside < 1, np.abs(r - 0.985) - 0.018 * np.sin(np.pi * t), 1.0), color("ffffff"))
        frames.append(c.image())
    sheet("Slash", frames, 4)
    y, x = np.mgrid[-1:1:256j, -1:1:256j]
    light = np.clip(1 - np.hypot(x, y), 0, 1) ** 2.2
    save("Glow", Image.fromarray((np.dstack([np.ones_like(light)] * 3 + [light]) * 255 + 0.5).astype(np.uint8), "RGBA"))
    y, x = np.mgrid[-1:1:270j, -1:1:480j]
    dark = smooth(0.55, 1.45, np.hypot(x, y * 0.95))
    save("Vignette", Image.fromarray((np.dstack([np.zeros_like(dark)] * 3 + [dark]) * 255 + 0.5).astype(np.uint8), "RGBA"))
    frames = []
    for lit in (True, False):  # The life of the hero
        c = Canvas(0.6, 0.8, 160, bottom=-0.08)
        shape = c.curve((0.0, 0.0), (0.17, 0.08), (0.20, 0.25), (0.10, 0.42), (0.03, 0.66), (-0.04, 0.46), (-0.16, 0.34), (-0.20, 0.18), (-0.13, 0.04))
        if lit:
            c.paint(shape, color("ff8a2b"), 0.5, soft=0.16)
            c.part(shape, "ff9a35", 0.2, 0.016, 0.25)
            c.paint(c.curve((0.0, 0.02), (0.10, 0.08), (0.11, 0.19), (0.02, 0.38), (-0.08, 0.24), (-0.11, 0.12)), color("fff0b0"))
        else:
            c.paint(shape, color("0c0f1c"), 0.75)
            c.paint(np.abs(shape) - 0.012, color("6b7390"), 0.8)
        frames.append(c.image())
    sheet("Life", frames, 2)


def background():
    """Everything is white, and the game gives it the color of the area. It repeats from left to right."""
    def layer(name, seed, draw, blur):
        width, height = 2048, 1024
        c = Canvas(16, 8, 128)
        random = np.random.default_rng(seed)
        shape = np.full(c.alpha.shape, 9.0)
        x = c.x
        for px, *rest in draw(random):
            for shift in (-16, 0, 16):  # Over the seam
                c.x = x - shift
                if abs(px + shift) < 12:
                    shape = np.minimum(shape, rest[0](c, px))
        c.x = x
        rough = cloud((height, width), 50, 260, seed) - 0.5
        shape = shape + 0.22 * rough
        cover = np.clip(0.5 - shape / blur, 0, 1)
        cover = smooth(0, 1, cover)
        tone = 0.80 + 0.14 * (cloud((height, width), 90, 400, seed + 1) - 0.5) + 0.20 * np.exp(-np.maximum(-shape, 0) / 0.12)
        down = c.y / 8
        pixels = np.dstack([np.broadcast_to(tone, cover.shape)] * 3 + [cover * mix(0.55, 1.0, np.abs(down * 2 - 1))])
        save(name, Image.fromarray((np.clip(pixels, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").resize((width // (2 if blur > 0.05 else 1), height // (2 if blur > 0.05 else 1)), Image.LANCZOS))

    def pillar(width, flare):
        return lambda c, px: np.abs(c.x - px) - width * (1 + flare * (np.abs(c.y - 4) / 4) ** 3)

    def arch(width, high, thick):
        def shape(c, px):
            dx, inner = np.abs(c.x - px), width - thick
            hole = np.where(c.y > high, np.hypot(dx, (c.y - high) * 1.25), dx) - inner
            return np.maximum(dx - width - thick, -hole)  # A wall with a hole in it
        return shape

    def far(random):
        for i in range(9):
            yield -8 + 16 * (i + random.uniform(0.1, 0.9)) / 9, pillar(random.uniform(0.18, 0.55), random.uniform(1.5, 3.5))

    def near(random):
        for i, px in enumerate((-6.3, -1.2, 4.6)):
            yield px, arch(random.uniform(1.0, 1.7), random.uniform(3.2, 4.6), random.uniform(0.22, 0.34))
        for px in (-3.6, 1.9, 7.4):
            yield px, pillar(random.uniform(0.30, 0.45), 2.5)
        for px in (-7.6, -4.6, 0.6, 3.0, 6.3):  # Chains and lamps that nobody lights any more
            long = random.uniform(1.0, 3.2)
            yield px, lambda c, q, long=long: np.minimum(np.maximum(np.abs(c.x - q) - 0.03, 8 - long - c.y), np.hypot(c.x - q, (c.y - 8 + long) * 0.8) - 0.17)

    def spike(width, long, hangs):
        def shape(c, px):
            y = 8 - c.y if hangs else c.y
            thick = width * np.clip(1 - y / long, 0, 1) ** 1.6
            return np.maximum(np.abs(c.x - px - 0.12 * np.sin(c.y * 2 + px)) - thick, y - long)
        return shape

    def spikes(random):
        for i in range(13):
            px = -8 + 16 * (i + random.uniform(0.1, 0.9)) / 13
            hangs = i % 5 not in (1, 3)
            yield px, spike(random.uniform(0.35, 0.95), random.uniform(3.2, 6.8) if hangs else random.uniform(2.6, 4.2), hangs)
        for px in (-5.0, 3.3):
            yield px, pillar(0.35, 3.2)

    def trunk(width, bend, start):
        def shape(c, px):
            way = px + bend * np.sin(c.y * 0.62 + start) + 0.10 * np.sin(c.y * 2.3 + start)
            result = np.abs(c.x - way) - width * (1 + 1.6 * np.clip(1 - c.y / 2.4, 0, 1) ** 2 + 0.9 * np.clip((c.y - 5.2) / 2.8, 0, 1) ** 2)
            for side, y in ((1, 5.0), (-1, 5.9), (1, 6.6)):  # Branches go up to the ceiling.
                out = (c.x - way) * side
                line = np.abs(c.y - y - 0.35 * out - 0.16 * out**2) - 0.15 * np.clip(1.1 - out * 0.28, 0, 1)
                result = np.minimum(result, np.maximum(line, np.maximum(-out, out - 3.0)))
            return result
        return shape

    def vine(long, start):
        def shape(c, px):
            way = px + 0.12 * np.sin(c.y * 1.7 + start)
            line = np.maximum(np.abs(c.x - way) - 0.022, 8 - long - c.y)
            y = (c.y + start) % 0.42 - 0.21  # Leaves on both sides
            leaves = np.hypot((np.abs(c.x - way) - 0.13) * 0.8, y * 1.5) - 0.085
            return np.minimum(line, np.maximum(leaves, 8 - long - c.y))
        return shape

    def grove(random):
        for px in (-6.4, -2.2, 1.2, 5.6):
            yield px, trunk(random.uniform(0.26, 0.5), random.uniform(0.25, 0.5), random.uniform(0, 6))
        for i in range(11):
            yield -8 + 16 * (i + random.uniform(0.1, 0.9)) / 11, vine(random.uniform(1.4, 4.4), random.uniform(0, 6))

    layer("Far", 21, far, 0.10)
    layer("Near", 22, near, 0.04)
    layer("NearSpikes", 23, spikes, 0.04)
    layer("NearGrove", 24, grove, 0.04)
    haze = cloud((256, 1024), 30, 400, 31)
    fade = np.sin(np.linspace(0, np.pi, 256))[:, None] ** 1.5
    alpha = np.clip((haze - 0.35) * 1.4, 0, 1) * fade
    save("Haze", Image.fromarray((np.dstack([np.ones_like(alpha)] * 3 + [alpha]) * 255 + 0.5).astype(np.uint8), "RGBA"))


def curl(c, x, y, size, angle, side, width, turns=1.6, count=30):
    """A line that rolls up at its end, like iron at an old gate. It starts at (x, y)."""
    points = []
    for t in np.linspace(0, 1, count):
        points.append((x, y, width * (1 - 0.75 * t)))
        bend = angle + side * turns * 2 * np.pi * t**1.7
        step = size * 3.2 / count * (1 - 0.72 * t)
        x, y = x + np.cos(bend) * step, y + np.sin(bend) * step
    return c.limb(*points)


def interface():
    # The vessel with the wax. The number of the picture says how full it is.
    frames, steps = [], 16
    for i in range(steps):
        c = Canvas(2.0, 2.0, 96, bottom=-1.0)
        full = i / (steps - 1)
        c.paint(c.circle(0, 0, 0.66), color("05070d"), 0.85)
        level = -0.60 + 1.2 * full
        if i:
            wave = 0.02 * np.sin(c.x * 9 + i)
            wax = np.maximum(c.circle(0, 0, 0.60), c.y - level - wave)
            c.paint(wax, color("f3e3c0"))
            c.paint(np.maximum(wax, level - 0.07 - c.y), color("ffffff"), 0.8)
            c.paint(np.maximum(wax, c.circle(0.25, 0.25, 0.75) * -1), color("b98a52"), 0.45, soft=0.25)
        if full >= 0.33:  # Enough to heal: eyes open in it.
            for x in (-0.19, 0.19):
                c.paint(np.maximum(c.ellipse(x, -0.12, 0.10, 0.16), c.y - level), color(INK))
        ring = np.abs(c.circle(0, 0, 0.66)) - 0.045
        c.part(ring, "c9ced8", 0.05, 0.03, 0.5)
        for side in (-1, 1):
            c.part(curl(c, side * 0.50, 0.48, 0.42, np.pi / 2 - side * 0.5, -side, 0.055), "c9ced8", 0.05, 0.02, 0.5)
            c.part(curl(c, side * 0.52, -0.46, 0.34, -np.pi / 2 + side * 0.4, side, 0.045), "c9ced8", 0.05, 0.02, 0.5)
        c.part(c.polygon((-0.10, -0.68), (0.0, -0.98), (0.10, -0.68)), "c9ced8", 0.08, 0.02, 0.5)
        frames.append(c.image())
    sheet("Vessel", frames, 4)

    white = np.ones(3)
    c = Canvas(8.0, 1.2, 96, bottom=-0.6)  # Under and over titles
    for side in (-1, 1):
        c.paint(c.limb((side * 0.55, 0, 0.022), (side * 3.9, 0, 0.003)), white)
        c.paint(curl(c, side * 0.55, 0.0, 0.42, np.pi / 2 - side * 1.2, side, 0.030), white)
        c.paint(curl(c, side * 0.55, 0.0, 0.42, -np.pi / 2 + side * 1.2, -side, 0.030), white)
        c.paint(c.circle(side * 1.75, 0, 0.055), white)
    flame = c.curve((0.0, -0.34), (0.15, -0.22), (0.16, -0.02), (0.05, 0.20), (0.02, 0.48), (-0.06, 0.20), (-0.17, 0.0), (-0.14, -0.22))
    c.paint(np.abs(flame) - 0.018, white)
    c.paint(c.ellipse(0, -0.12, 0.05, 0.10), white)
    save("Ornament", c.image())

    c = Canvas(1.4, 0.9, 96, bottom=-0.45)  # Beside the chosen button. It points to the right.
    c.paint(c.curve((0.62, 0.0), (0.22, 0.10), (0.05, 0.0), (0.22, -0.10)), white)
    for side in (-1, 1):
        c.paint(curl(c, 0.10, side * 0.02, 0.40, np.pi - side * 0.7, side, 0.034, 1.3), white)
    c.paint(c.circle(-0.55, 0, 0.035), white)
    save("Pointer", c.image())

    c = Canvas(9.0, 5.0, 96, bottom=-2.6)  # Around the name of the game
    for side in (-1, 1):
        c.paint(curl(c, side * 3.0, -0.95, 1.1, np.pi / 2 - side * 1.35, side, 0.05, 1.5), white)
        c.paint(curl(c, side * 3.0, -0.95, 0.8, -np.pi / 2 + side * 0.9, -side, 0.04, 1.4), white)
        c.paint(c.limb((side * 3.0, -0.95, 0.05), (side * 0.6, -1.02, 0.012)), white)
        c.paint(curl(c, side * 1.4, 1.0, 0.75, np.pi / 2 - side * 1.2, side, 0.04, 1.4), white)
        c.paint(c.limb((side * 1.4, 1.0, 0.04), (side * 0.35, 1.05, 0.010)), white)
    c.paint(c.curve((0.0, 0.80), (0.16, 0.92), (0.15, 1.08), (0.03, 1.42), (-0.14, 1.12), (-0.16, 0.92)), white)
    save("TitleFrame", c.image())


def front():
    """Dark stones and plants very close to the eye. They repeat from left to right, below and above."""
    c = Canvas(16, 4, 64)
    random = np.random.default_rng(44)
    shape = np.full(c.alpha.shape, 9.0)
    x = c.x
    for i in range(16):
        px, r = -8 + i + random.uniform(-0.3, 0.3), random.uniform(0.35, 1.25)
        blades = [(random.uniform(-0.7, 0.7), random.uniform(1.0, 2.7), random.uniform(-0.6, 0.6)) for _ in range(4)]
        for shift in (-16, 0, 16):
            c.x = x - shift
            if abs(px + shift) > 10:
                continue
            shape = melt(shape, c.ellipse(px, 0, r * 1.3, r), 0.3)
            if i % 3 == 0:
                for bx, high, bend in blades:
                    shape = np.minimum(shape, c.limb((px + bx, 0, 0.10), (px + bx + bend * 0.4, high * 0.6, 0.06), (px + bx + bend, high, 0.01)))
    c.x = x
    cover = smooth(0, 1, np.clip(0.5 - shape / 0.22, 0, 1))
    save("Front", Image.fromarray((np.dstack([np.zeros_like(cover)] * 3 + [cover]) * 255 + 0.5).astype(np.uint8), "RGBA"))


if __name__ == "__main__":
    wanted = sys.argv[1:]
    for function in (hero, creeper, moth, spitter, queen, rock, props, plants, effects, background, interface, front):
        if not wanted or function.__name__ in wanted:
            function()
