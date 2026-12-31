#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Draws assets/sandbox/textures/Coins.png: a turning coin, 8 pictures of 32x32 pixels."""

import math
import struct
import zlib
from pathlib import Path

SIZE = 32
PICTURES = 8
OUTLINE = (92, 48, 12, 255)
DARK = (201, 128, 24, 255)
GOLD = (247, 190, 48, 255)
LIGHT = (255, 238, 150, 255)


def get_color(x, y, picture):
    """The color of one pixel, or None outside of the coin. x and y count from the center."""
    width = math.cos(math.pi * picture / PICTURES)
    radius = 14.0
    half_width = max(abs(width) * radius, 2.0)
    distance = math.hypot(x / half_width, y / radius) * radius
    if distance > radius:
        return None
    if distance > radius - 1.6 or abs(x) > half_width - 1.2:
        return OUTLINE
    if distance > radius - 4.0:
        return LIGHT if x + y < -4 else GOLD
    if abs(x) < half_width * 0.22 and abs(y) < 6.5:
        return LIGHT if width > 0 else DARK
    return DARK if x + y > 7 else GOLD


def write_png(path, width, height, rows):
    def chunk(name, data):
        body = name + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    pixels = b"".join(b"\0" + row for row in rows)
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(pixels, 9)) + chunk(b"IEND", b"")
    )


def main():
    rows = []
    for y in range(SIZE):
        row = bytearray()
        for picture in range(PICTURES):
            for x in range(SIZE):
                color = get_color(x - SIZE / 2 + 0.5, y - SIZE / 2 + 0.5, picture)
                # Transparent pixels keep the outline color, so blurred edges do not turn black.
                row += bytes(color or (*OUTLINE[:3], 0))
        rows.append(bytes(row))
    path = Path(__file__).resolve().parents[2] / "assets/sandbox/textures/Coins.png"
    path.parent.mkdir(parents=True, exist_ok=True)
    write_png(path, SIZE * PICTURES, SIZE, rows)
    print(f"Wrote {path}")


if __name__ == "__main__":
    main()
