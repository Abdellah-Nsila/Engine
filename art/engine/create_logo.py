# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Draws the logo of the engine: a cube with an E on its side.

Writes assets/engine/Logo.svg and Logo.png. The PNG needs the Python package Pillow.
usage: python3 art/engine/create_logo.py
"""

import math
import os

from PIL import Image, ImageDraw

SIZE = 256
CENTER = SIZE / 2
RADIUS = 118
WIDTH = RADIUS * math.cos(math.radians(30))

# The corners of the cube, seen from above
top = (CENTER, CENTER - RADIUS)
top_left = (CENTER - WIDTH, CENTER - RADIUS / 2)
top_right = (CENTER + WIDTH, CENTER - RADIUS / 2)
middle = (CENTER, CENTER)
bottom_left = (CENTER - WIDTH, CENTER + RADIUS / 2)
bottom_right = (CENTER + WIDTH, CENTER + RADIUS / 2)
bottom = (CENTER, CENTER + RADIUS)


def on_left_side(across, down):
    """A point on the left side of the cube. Both values go from 0 to 1."""
    x = top_left[0] + across * (middle[0] - top_left[0])
    y = top_left[1] + across * (middle[1] - top_left[1]) + down * RADIUS
    return (x, y)


# Bars of equal thickness look right only if both directions use the same part of the side.
a, b, bar = 0.2, 0.8, 0.13
half = 0.5 - bar / 2
letter = [
    (a, a), (b, a), (b, a + bar), (a + bar, a + bar), (a + bar, half), (b - 0.1, half),
    (b - 0.1, half + bar), (a + bar, half + bar), (a + bar, b - bar), (b, b - bar), (b, b), (a, b),
]

shapes = [
    ("#FFC46B", [top, top_right, middle, top_left]),
    ("#F58A1F", [top_left, middle, bottom, bottom_left]),
    ("#B9500F", [middle, top_right, bottom_right, bottom]),
    ("#FFFFFF", [on_left_side(across, down) for across, down in letter]),
]

folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/engine")
with open(os.path.join(folder, "Logo.svg"), "w") as file:
    file.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {SIZE} {SIZE}">\n')
    for color, points in shapes:
        text = " ".join(f"{x:.1f},{y:.1f}" for x, y in points)
        # The thin line closes the gaps between the sides.
        file.write(f'\t<polygon points="{text}" fill="{color}" stroke="{color}" stroke-width="0.5"/>\n')
    file.write("</svg>\n")

# Drawn larger and then reduced, for smooth edges
scale = 8
image = Image.new("RGBA", (SIZE * scale, SIZE * scale), (245, 138, 31, 0))
draw = ImageDraw.Draw(image)
for color, points in shapes:
    draw.polygon([(x * scale, y * scale) for x, y in points], fill=color)
image.resize((SIZE, SIZE), Image.LANCZOS).save(os.path.join(folder, "Logo.png"), optimize=True)
