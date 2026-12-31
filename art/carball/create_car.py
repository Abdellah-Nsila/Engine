# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Creates Car.blend: a small buggy with a rocket. The game colors the object "Paint" and moves the wheels.

blender --background --factory-startup --python art/carball/create_car.py
./scripts/export.sh art/carball/Car.blend

The origin is the center of mass, 17 cm above the ground, and the front points to +Y. The wheels stand where the
springs in Games/CarBall/src/Car.cpp are.
"""

import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from shapes import material, save, srgb

bpy.ops.wm.read_factory_settings(use_empty=True)
root = bpy.data.objects.new("Car", None)
bpy.context.collection.objects.link(root)

PAINT = material("Paint", (1, 1, 1), 0.32, 0.25, coat=1.0)
ACCENT = material("Accent", srgb(0xF2F4F8), 0.35, 0.1, coat=1.0)
DARK = material("Dark", srgb(0x1A1D23), 0.55, 0.2)
GLASS = material("Glass", srgb(0x0A1018), 0.06, 0.4, coat=1.0)
METAL = material("Metal", srgb(0xA8AEB8), 0.28, 1.0)
FRONT_LIGHT = material("FrontLight", srgb(0xE8F4FF), 0.4, glow=9.0)
BACK_LIGHT = material("BackLight", srgb(0xFF1A10), 0.4, glow=7.0)
NOZZLE = material("NozzleGlow", srgb(0xFF9A3C), 0.4, glow=6.0)
TIRE = material("Tire", srgb(0x15161A), 0.88)

parts = {}


def link(name, points, faces, mat, group=None):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.validate()
    mesh.materials.append(mat)
    item = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(item)
    parts.setdefault(group or mat.name, []).append(item)
    return item


def smooth(item, levels=0, bevel=0.0, angle=38):
    bpy.context.view_layer.objects.active = item
    bpy.ops.object.select_all(action="DESELECT")
    item.select_set(True)
    if levels:
        item.modifiers.new("Smooth", "SUBSURF").levels = levels
    if bevel:
        modifier = item.modifiers.new("Bevel", "BEVEL")
        modifier.width, modifier.segments, modifier.limit_method = bevel, 2, "ANGLE"
    bpy.ops.object.convert(target="MESH")
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(angle))
    return item


def loft(name, stations, mat, levels=2, closed_bottom=True):
    """A smooth body through cross-sections: (y, [(x, z), ...]) from the bottom to the middle of the top."""
    points, faces = [], []
    count = len(stations[0][1])
    ring = 2 * count - 1
    for y, half in stations:
        points += [(x, y, z) for x, z in half]
        points += [(-x, y, z) for x, z in reversed(half[:-1])]
    for i in range(len(stations) - 1):
        for k in range(ring if closed_bottom else ring - 1):
            a, b = i * ring + k, i * ring + (k + 1) % ring
            faces.append((a, b, b + ring, a + ring))
    faces.append(tuple(range(ring)))
    faces.append(tuple(reversed(range((len(stations) - 1) * ring, len(stations) * ring))))
    item = link(name, points, faces, mat)
    # Blender finds out which side is outside.
    bpy.context.view_layer.objects.active = item
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    return smooth(item, levels, angle=60)


def box(name, center, size, mat, bevel=0.008, turn=(0, 0, 0), taper=1.0):
    """taper makes the front (+Y) narrower."""
    x, y, z = (s / 2 for s in size)
    points = [(sx * x * (taper if sy > 0 else 1), sy * y, sz * z) for sz in (-1, 1) for sy in (-1, 1) for sx in (-1, 1)]
    faces = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    item = link(name, points, faces, mat)
    matrix = Matrix.Translation(center)
    for angle, axis in zip(turn, "XYZ"):
        matrix = matrix @ Matrix.Rotation(angle, 4, axis)
    item.data.transform(matrix)
    return smooth(item, bevel=bevel)


def turned(name, profile, mat, center, axis="Y", count=32, group=None, angle=38):
    """Turns a line around an axis: [(distance from the axis, position along it), ...]"""
    points, faces = [], []
    size = len(profile)
    for i in range(count):
        t = i / count * 2 * math.pi
        for radius, along in profile:
            a, b = radius * math.cos(t), radius * math.sin(t)
            points.append((a, along, b) if axis == "Y" else (along, a, b))
    for i in range(count):
        for k in range(size - 1):
            a, b = i * size + k, (i + 1) % count * size + k
            faces.append((a, a + 1, b + 1, b))
    item = link(name, points, faces, mat, group)
    item.data.transform(Matrix.Translation(center))
    bpy.context.view_layer.objects.active = item
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.remove_doubles(threshold=0.0001)
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    return smooth(item, angle=angle)


def mirrored(function, name, center, *arguments, turn=(0, 0, 0), **options):
    for side in (-1, 1):
        function(f"{name} {side}", (center[0] * side, center[1], center[2]), *arguments,
                 turn=(turn[0], turn[1] * side, turn[2] * side), **options)


# ---- Body ---------------------------------------------------------------------------------------

loft("Body", [
    (-0.470, [(0.12, 0.000), (0.18, 0.020), (0.19, 0.090), (0.15, 0.150), (0, 0.160)]),
    (-0.400, [(0.16, -0.050), (0.22, 0.000), (0.23, 0.105), (0.18, 0.185), (0, 0.200)]),
    (-0.200, [(0.17, -0.085), (0.23, -0.040), (0.24, 0.100), (0.20, 0.190), (0, 0.205)]),
    (-0.090, [(0.24, -0.095), (0.325, -0.050), (0.335, 0.055), (0.25, 0.165), (0, 0.190)]),
    (0.130, [(0.24, -0.095), (0.320, -0.055), (0.325, 0.045), (0.24, 0.150), (0, 0.175)]),
    (0.290, [(0.20, -0.090), (0.215, -0.045), (0.215, 0.060), (0.18, 0.140), (0, 0.165)]),
    (0.480, [(0.18, -0.080), (0.200, -0.040), (0.200, 0.040), (0.17, 0.105), (0, 0.130)]),
    (0.650, [(0.17, -0.070), (0.215, -0.040), (0.215, 0.010), (0.17, 0.055), (0, 0.075)]),
    (0.735, [(0.14, -0.055), (0.185, -0.035), (0.185, -0.005), (0.14, 0.020), (0, 0.032)]),
], PAINT)
loft("Cabin", [
    (-0.330, [(0.150, 0.150), (0.150, 0.185), (0.125, 0.205), (0, 0.212)]),
    (-0.230, [(0.185, 0.150), (0.172, 0.250), (0.130, 0.310), (0, 0.325)]),
    (-0.050, [(0.200, 0.140), (0.182, 0.265), (0.132, 0.345), (0, 0.362)]),
    (0.110, [(0.195, 0.130), (0.172, 0.225), (0.122, 0.300), (0, 0.318)]),
    (0.300, [(0.160, 0.110), (0.150, 0.135), (0.110, 0.150), (0, 0.160)]),
], GLASS)
loft("Roof", [
    (-0.270, [(0.100, 0.262), (0.128, 0.272), (0.100, 0.292), (0, 0.300)]),
    (-0.200, [(0.110, 0.300), (0.138, 0.318), (0.105, 0.342), (0, 0.352)]),
    (-0.050, [(0.110, 0.325), (0.138, 0.342), (0.105, 0.364), (0, 0.376)]),
    (0.050, [(0.100, 0.310), (0.126, 0.324), (0.095, 0.346), (0, 0.357)]),
    (0.090, [(0.090, 0.304), (0.108, 0.313), (0.085, 0.327), (0, 0.334)]),
], PAINT)
# Stripes along the hood and the roof
box("Hood stripe", (0, 0.42, 0.146), (0.085, 0.33, 0.012), ACCENT, 0.003, (math.radians(-10.5), 0, 0), 0.8)
box("Roof stripe", (0, -0.06, 0.374), (0.085, 0.20, 0.010), ACCENT, 0.003, (math.radians(-1), 0, 0))
mirrored(box, "Pod", (0.300, 0.02, -0.060), (0.075, 0.36, 0.050), DARK, 0.012)
mirrored(box, "Pod stripe", (0.334, 0.02, 0.005), (0.012, 0.21, 0.030), ACCENT, 0.004)
mirrored(box, "Intake", (0.215, -0.13, 0.150), (0.060, 0.13, 0.060), DARK, 0.012, turn=(0, 0, 0.12))

box("Bumper", (0, 0.728, -0.045), (0.40, 0.055, 0.035), DARK, 0.010)
box("Grille", (0, 0.728, -0.012), (0.19, 0.045, 0.030), DARK, 0.006)
mirrored(box, "Bumper end", (0.205, 0.690, -0.030), (0.045, 0.11, 0.045), DARK, 0.012, turn=(0, 0, 0.35))
mirrored(box, "Head light", (0.142, 0.700, 0.026), (0.085, 0.050, 0.020), FRONT_LIGHT, 0.006, turn=(-0.45, 0.10, 0.20))
mirrored(box, "Tail light", (0.140, -0.470, 0.105), (0.080, 0.025, 0.024), BACK_LIGHT, 0.006)
box("Back plate", (0, -0.462, 0.010), (0.34, 0.040, 0.060), DARK, 0.012)

# The wing
box("Wing", (0, -0.440, 0.345), (0.60, 0.120, 0.016), PAINT, 0.006, (math.radians(8), 0, 0))
box("Wing edge", (0, -0.492, 0.345), (0.60, 0.022, 0.034), ACCENT, 0.006, (math.radians(8), 0, 0))
mirrored(box, "Wing end", (0.305, -0.445, 0.330), (0.014, 0.155, 0.085), DARK, 0.006)
mirrored(box, "Wing post", (0.120, -0.410, 0.265), (0.016, 0.060, 0.160), DARK, 0.005, turn=(0.25, 0, 0))

# The engine and the rocket
box("Engine", (0, -0.355, 0.215), (0.190, 0.120, 0.060), METAL, 0.012)
for i in range(3):
    box(f"Engine fin {i}", (0, -0.315 - i * 0.04, 0.250), (0.150, 0.014, 0.030), DARK, 0.003)
turned("Rocket", [(0.0, 0.00), (0.055, 0.00), (0.062, -0.02), (0.060, -0.06), (0.080, -0.125), (0.072, -0.125),
                  (0.050, -0.06), (0.0, -0.05)], METAL, (0, -0.455, 0.062))
turned("Rocket glow", [(0.0, -0.062), (0.049, -0.062), (0.053, -0.075), (0.0, -0.068)], NOZZLE, (0, -0.455, 0.062))
mirrored(lambda name, center, turn: turned(name, [(0.0, 0.0), (0.022, 0.0), (0.024, -0.07), (0.018, -0.07), (0.0, -0.05)],
                                           METAL, center, count=16), "Exhaust", (0.105, -0.445, 0.035))

# ---- Wheels -------------------------------------------------------------------------------------

WHEELS = {"FL": (-0.315, 0.5125, -0.045, 0.125, 0.125), "FR": (0.315, 0.5125, -0.045, 0.125, 0.125),
          "BL": (-0.335, -0.3375, -0.020, 0.150, 0.150), "BR": (0.335, -0.3375, -0.020, 0.150, 0.150)}


def fender(name, x, y, z, radius, width, start, end):
    inner, outer, count = radius + 0.022, radius + 0.044, 14
    points, faces = [], []
    side = 1 if x > 0 else -1
    for i in range(count + 1):
        t = math.radians(start + (end - start) * i / count)
        for r, along in ((inner, -width / 2), (outer, -width / 2), (outer, width / 2), (inner, width / 2)):
            # It becomes narrower towards the ground.
            narrow = 1 - 0.25 * abs(2 * i / count - 1) ** 3
            points.append((x + along * narrow * side, y + math.cos(t) * r, z + math.sin(t) * r))
    for i in range(count):
        for k in range(4):
            a, b = i * 4 + k, i * 4 + (k + 1) % 4
            faces.append((a, b, b + 4, a + 4))
    faces += [(0, 1, 2, 3), tuple(count * 4 + k for k in (3, 2, 1, 0))]
    item = link(name, points, faces, PAINT)
    bpy.context.view_layer.objects.active = item
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    smooth(item, bevel=0.006)


for name, (x, y, z, radius, width) in WHEELS.items():
    is_front = name[0] == "F"
    fender(f"Fender {name}", x * 0.985, y, z + 0.012, radius, width * 1.05, *((-2, 170) if is_front else (12, 186)))
    box(f"Arm {name}", (x * 0.62, y, z + 0.02), (abs(x) * 0.7, 0.045, 0.028), DARK, 0.006)

    group = f"Wheel {name}"
    w, r = width / 2, radius
    turned(group + " tire", [(r * 0.66, -w * 0.86), (r * 0.86, -w), (r * 0.965, -w * 0.86), (r, -w * 0.55), (r, w * 0.55),
                             (r * 0.965, w * 0.86), (r * 0.86, w), (r * 0.66, w * 0.86)], TIRE, (0, 0, 0), "X", 32, group, 50)
    side = 1 if x > 0 else -1
    face = side * w
    turned(group + " rim", [(r * 0.68, face * 0.90), (r * 0.62, face * 0.92), (r * 0.58, face * 0.55),
                            (r * 0.56, face * 0.1), (0.0, face * 0.1)], DARK, (0, 0, 0), "X", 32, group)
    turned(group + " ring", [(r * 0.70, face * 0.86), (r * 0.70, face * 0.97), (r * 0.62, face * 0.97),
                             (r * 0.60, face * 0.86)], METAL, (0, 0, 0), "X", 32, group)
    turned(group + " hub", [(r * 0.16, face * 0.2), (r * 0.14, face * 0.92), (0.0, face * 0.96)], METAL, (0, 0, 0), "X", 16,
           group)
    for i in range(5):
        angle = i / 5 * 2 * math.pi
        a, b = r * 0.10, r * 0.62
        points = [(face * depth, dist, s * half) for depth in (0.45, 0.88) for dist, half in ((a, r * 0.085), (b, r * 0.055))
                  for s in (-1, 1)]
        faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 2, 6, 4), (1, 5, 7, 3), (0, 4, 5, 1), (2, 3, 7, 6)]
        if side < 0:
            faces = [tuple(reversed(f)) for f in faces]
        spoke = link(f"{group} spoke {i}", points, faces, METAL, group)
        spoke.data.transform(Matrix.Rotation(angle, 4, "X"))
        smooth(spoke, bevel=0.003)

# ---- One object for every material, and one for every wheel ---------------------------------------

triangles = 0
for group, items in parts.items():
    bpy.ops.object.select_all(action="DESELECT")
    for item in items:
        item.select_set(True)
    bpy.context.view_layer.objects.active = items[0]
    bpy.ops.object.join()
    item = items[0]
    item.name = item.data.name = group
    item.parent = root
    if group.startswith("Wheel"):
        item.location = WHEELS[group[-2:]][:3]
    triangles += sum(len(p.vertices) - 2 for p in item.data.polygons)
print("Triangles:", triangles)
save("Car")
