# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Creates Stadium.blend: the field, the goals, the glass, the stands and the people.

blender --background --factory-startup --python art/carball/create_stadium.py
./scripts/export.sh art/carball/Stadium.blend

The numbers of the field are the same as in Games/CarBall/src/Field.h. In Blender the orange goal is at +Y.
"""

import math
import os
import random
import sys

import bpy
from mathutils import Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from shapes import Shape, material, save, srgb

HALF_WIDTH, HALF_LENGTH, HEIGHT, CORNER_SUM = 40.96, 51.20, 20.44, 80.64
CORNER_ROUNDING, ROUNDING = 6.0, 2.56
GOAL_HALF, GOAL_HEIGHT, GOAL_DEPTH, GOAL_ROUNDING = 8.93, 6.43, 8.80, 1.5
GRASS_SIZE, HEXAGON, NET_SIZE = 5.0, 1.7, 0.75

random.seed(4)
bpy.ops.wm.read_factory_settings(use_empty=True)

BLUE, ORANGE = srgb(0x1466FF), srgb(0xFF6A0A)
root = bpy.data.objects.new("Stadium", None)
bpy.context.collection.objects.link(root)
shapes = []


def shape(*arguments, **options):
    shapes.append(Shape(*arguments, **options))
    return shapes[-1]


def pair(name, make, **options):
    """The same thing for the blue and the orange half."""
    return {side: shape(f"{name}{team}", make(f"{name}{team}", color), **options)
            for side, team, color in ((-1, "Blue", BLUE), (1, "Orange", ORANGE))}


def blend(a, b, part):
    return tuple(x + (y - x) * part for x, y in zip(a, b))


# ---- The outline: the walls seen from above, as (x, y, inwards x, inwards y, way so far) -------


def create_outline():
    cut = CORNER_SUM - HALF_WIDTH
    end = CORNER_SUM - HALF_LENGTH
    quarter = [(HALF_WIDTH, cut), (end, HALF_LENGTH)]
    corners = quarter + [(-x, y) for x, y in reversed(quarter)]
    corners += [(-x, -y) for x, y in corners]
    points = []
    for i, corner in enumerate(corners):
        before, after = Vector(corners[i - 1]), Vector(corners[(i + 1) % 8])
        corner = Vector(corner)
        ways = [(corner - before).normalized(), (after - corner).normalized()]
        inwards = [Vector((-w.y, w.x)) for w in ways]
        middle = (inwards[0] + inwards[1]).normalized()
        center = corner + middle * CORNER_ROUNDING / middle.dot(inwards[0])
        for k in range(9):
            angle = math.atan2(-inwards[0].y, -inwards[0].x) + k / 8 * math.pi / 4
            outwards = Vector((math.cos(angle), math.sin(angle)))
            points.append((*(center + outwards * CORNER_ROUNDING), *-outwards))
        # Straight pieces have extra points: the posts of the goals, and the border between the halves.
        last, following = points[-1], corner + (after - corner)
        if abs(ways[1].x) > 0.99:
            sign = 1 if ways[1].x > 0 else -1
            for x in (-20, -GOAL_HALF, 0, GOAL_HALF, 20):
                points.append((x * sign, last[1], *inwards[1]))
        elif abs(ways[1].y) > 0.99:
            sign = 1 if ways[1].y > 0 else -1
            for y in (-26, -13, 0, 13, 26):
                points.append((last[0], y * sign, *inwards[1]))
    way, result = 0, []
    for i, p in enumerate(points):
        if i:
            way += math.hypot(p[0] - points[i - 1][0], p[1] - points[i - 1][1])
        result.append((*p, way))
    first = result[0]
    result.append((*first[:4], way + math.hypot(first[0] - points[-1][0], first[1] - points[-1][1])))
    return result


OUTLINE = create_outline()


def at(point, inset, height):
    return (point[0] + point[2] * inset, point[1] + point[3] * inset, height)


def segments():
    """Neighbours on the outline, the half that they belong to, and whether they are above a goal."""
    for a, b in zip(OUTLINE, OUTLINE[1:]):
        middle = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
        is_goal = abs(middle[1]) > HALF_LENGTH - 0.01 and abs(middle[0]) < GOAL_HALF
        yield a, b, 1 if middle[1] > 0 else -1, is_goal


def curve(count, radius=ROUNDING):
    """From the ground to the wall, as (inset, height)"""
    return [(radius * (1 - math.sin(i / count * math.pi / 2)), radius * (1 - math.cos(i / count * math.pi / 2)))
            for i in range(count + 1)]


INSIDE = (0, 0, 9)
RAMP = curve(20)
TOP = [(d, HEIGHT - h) for d, h in reversed(RAMP)]

# ---- The surface that the ball and the cars touch ------------------------------------------------

collision = shape("COL_mesh_Arena", material("Collision"), is_smooth=True, has_shadow=True)
for a, b, side, is_goal in segments():
    profile = ([(0, GOAL_HEIGHT)] if is_goal else RAMP) + TOP
    for (d1, h1), (d2, h2) in zip(profile, profile[1:]):
        collision.add([at(a, d1, h1), at(b, d1, h1), at(b, d2, h2), at(a, d2, h2)], INSIDE)
    collision.add([at(a, ROUNDING, 0), at(b, ROUNDING, 0), (0, 0, 0)], INSIDE)
    collision.add([at(a, ROUNDING, HEIGHT), at(b, ROUNDING, HEIGHT), (0, 0, HEIGHT)], INSIDE)


def goal_profile(count):
    """The inside of a goal from the ground to its roof, as (depth, height)"""
    low = [(GOAL_DEPTH - d, h) for d, h in curve(count, GOAL_ROUNDING)]
    return [(0, 0)] + low + [(d, GOAL_HEIGHT - h) for d, h in reversed(low)] + [(0, GOAL_HEIGHT)]


for side in (-1, 1):
    inside = (0, side * (HALF_LENGTH + 4), 3)
    y = side * HALF_LENGTH
    collision.add([(-GOAL_HALF, y, 0), (GOAL_HALF, y, 0), (GOAL_HALF, y - side * ROUNDING, 0),
                   (-GOAL_HALF, y - side * ROUNDING, 0)], INSIDE)
    profile = goal_profile(10)
    for (d1, h1), (d2, h2) in zip(profile, profile[1:]):
        collision.add([(x, y + side * d, h) for x, d, h in ((-GOAL_HALF, d1, h1), (GOAL_HALF, d1, h1),
                                                            (GOAL_HALF, d2, h2), (-GOAL_HALF, d2, h2))], inside)
    for x in (-GOAL_HALF, GOAL_HALF):
        for (d1, h1), (d2, h2) in zip(profile, profile[1:]):
            collision.add([(x, y + side * d1, h1), (x, y + side * d2, h2), (x, y + side * 3, 3)], inside)
        for (d1, h1), (d2, h2) in zip(RAMP, RAMP[1:]): # The end of the curve next to the post
            collision.add([(x, y, 0), (x, y - side * d1, h1), (x, y - side * d2, h2)], (0, y, 1))

# ---- The field ----------------------------------------------------------------------------------

UP = (0, 0, 1000)
grass = [shape("GrassLight", material("GrassLight", (1.0, 1.0, 1.0), 0.95, image="Grass")),
         shape("GrassDark", material("GrassDark", (0.62, 0.70, 0.62), 0.95, image="Grass"))]


def add_grass(target, points):
    target.add([(*p[:2], 0) for p in points], UP, [(p[0] / GRASS_SIZE, p[1] / GRASS_SIZE) for p in points])


def clip(points, low, high):
    """The part of a convex polygon between two values of y"""
    for sign, limit in ((1, low), (-1, -high)):
        result = []
        for a, b in zip(points, points[1:] + points[:1]):
            start, end = a[1] * sign - limit, b[1] * sign - limit
            if start >= 0:
                result.append(a)
            if start * end < 0:
                part = start / (start - end)
                result.append((a[0] + (b[0] - a[0]) * part, a[1] + (b[1] - a[1]) * part))
        points = result
    return points


floor = [at(p, ROUNDING, 0)[:2] for p in OUTLINE[:-1]]
stripes = 20
for i in range(stripes):
    low = -HALF_LENGTH + i * 2 * HALF_LENGTH / stripes
    part = clip(floor, low, low + 2 * HALF_LENGTH / stripes)
    if len(part) > 2:
        add_grass(grass[i % 2], part)
goal_floor = pair("GoalFloor", lambda n, c: material(n, blend((0.5, 0.5, 0.5), c, 0.55), 0.9, image="Grass"))
for side in (-1, 1):
    y = side * HALF_LENGTH
    corners = [(-GOAL_HALF, y - side * ROUNDING), (GOAL_HALF, y - side * ROUNDING),
               (GOAL_HALF, y + side * GOAL_DEPTH), (-GOAL_HALF, y + side * GOAL_DEPTH)]
    add_grass(goal_floor[side], corners)

white = shape("LinesWhite", material("LinesWhite", (0.9, 0.95, 1.0), 0.6, glow=0.25))
lines = pair("Lines", lambda n, c: material(n, blend(c, (1, 1, 1), 0.25), 0.6, glow=0.9))
LINE_HEIGHT = 0.006


def add_strip(target, points, width):
    """A line on the ground through some points"""
    for a, b in zip(points, points[1:]):
        a, b = Vector(a), Vector(b)
        side = (b - a).normalized() * width / 2
        side = Vector((-side.y, side.x))
        target.add([(*p, LINE_HEIGHT) for p in (a - side, b - side, b + side, a + side)], UP)


def add_ring(target, center, radius, width, start=0.0, end=2 * math.pi, count=72):
    steps = [start + (end - start) * i / count for i in range(count + 1)]
    for a, b in zip(steps, steps[1:]):
        target.add([(center[0] + math.cos(t) * r, center[1] + math.sin(t) * r, LINE_HEIGHT)
                    for t, r in ((a, radius - width / 2), (b, radius - width / 2),
                                 (b, radius + width / 2), (a, radius + width / 2))], UP)


border = HALF_WIDTH - ROUNDING
add_strip(white, [(-border, 0), (-9.3, 0)], 0.22)
add_strip(white, [(9.3, 0), (border, 0)], 0.22)
add_ring(white, (0, 0), 9.3, 0.22)
add_ring(white, (0, 0), 1.3, 0.14, count=36)
for side in (-1, 1):
    y = side * HALF_LENGTH
    target = lines[side]
    for half, depth in ((GOAL_HALF, 7.0), (18.0, 15.5)):
        near = y - side * (ROUNDING if half > GOAL_HALF else 0)
        add_strip(target, [(-half, near), (-half, y - side * depth), (half, y - side * depth), (half, near)], 0.2)
    start = math.pi if side > 0 else 0
    add_ring(target, (0, y - side * 15.5), 6.0, 0.2, start, start + math.pi, 36)
    add_strip(target, [(-GOAL_HALF, y), (GOAL_HALF, y)], 0.3)
for a, b, side, is_goal in segments():
    lines[side].add([at(a, ROUNDING + d, LINE_HEIGHT) for d in (0.05, 0.25)] +
                    [at(b, ROUNDING + d, LINE_HEIGHT) for d in (0.25, 0.05)], UP)

# ---- Walls --------------------------------------------------------------------------------------

ramps = pair("Ramp", lambda n, c: material(n, blend((0.75, 0.75, 0.8), c, 0.35), 0.42, 0.3, image="Panel"),
             is_smooth=True)
strips = pair("Strip", lambda n, c: material(n, c, 0.5, glow=5.0))
glass = pair("Glass", lambda n, c: material(n, blend((1, 1, 1), c, 0.45), 0.25, image="Hexagons", alpha="blend"),
             is_smooth=True)
frame = shape("Frame", material("Frame", srgb(0x20242C), 0.45, 0.7))
STRIP = 0.16
low_curve = curve(10)
for a, b, side, is_goal in segments():
    if not is_goal:
        way = 0
        for (d1, h1), (d2, h2) in zip(low_curve, low_curve[1:]):
            size = 2 * ROUNDING
            step = math.hypot(d2 - d1, h2 - h1) / ROUNDING
            ramps[side].add([at(a, d1, h1), at(b, d1, h1), at(b, d2, h2), at(a, d2, h2)], INSIDE,
                            [(a[4] / size, way), (b[4] / size, way), (b[4] / size, way + step), (a[4] / size, way + step)])
            way += step
        strips[side].add([at(p, d, h) for p, d, h in ((a, 0, ROUNDING), (b, 0, ROUNDING), (b, 0, ROUNDING + STRIP),
                                                      (a, 0, ROUNDING + STRIP))], INSIDE)
    start = GOAL_HEIGHT if is_goal else ROUNDING + STRIP
    profile = [(0, start)] + [(d, HEIGHT - h) for d, h in reversed(low_curve)]
    way = start
    for (d1, h1), (d2, h2) in zip(profile, profile[1:]):
        step = math.hypot(d2 - d1, h2 - h1)
        v1, v2 = way / HEXAGON / math.sqrt(3), (way + step) / HEXAGON / math.sqrt(3)
        glass[side].add([at(a, d1, h1), at(b, d1, h1), at(b, d2, h2), at(a, d2, h2)], INSIDE,
                        [(a[4] / HEXAGON, v1), (b[4] / HEXAGON, v1), (b[4] / HEXAGON, v2), (a[4] / HEXAGON, v2)])
        way += step
    for d1, d2, h1, h2 in ((-0.35, -0.05, HEIGHT - ROUNDING - 0.2, HEIGHT - ROUNDING + 0.2),):
        frame.add([at(a, d2, h1), at(b, d2, h1), at(b, d2, h2), at(a, d2, h2)], INSIDE)
        frame.add([at(a, d2, h1), at(b, d2, h1), at(b, d1, h1), at(a, d1, h1)], (0, 0, 0))

# Posts behind the glass
length = OUTLINE[-1][4]
count = 44
for i in range(count):
    way = (i + 0.5) * length / count
    for a, b, side, is_goal in segments():
        if a[4] <= way < b[4]:
            part = (way - a[4]) / (b[4] - a[4])
            p = blend(a, b, part)
            if abs(p[0]) > GOAL_HALF + 1 or abs(p[1]) < HALF_LENGTH - 1:
                frame.box(at(p, -0.3, HEIGHT / 2), (0.22, 0.3, HEIGHT), (-p[3], p[2], 0))
            break

goal_frame = pair("GoalFrame", lambda n, c: material(n, c, 0.4, glow=6.0))
post = pair("Post", lambda n, c: material(n, blend(srgb(0x2A2F3A), c, 0.25), 0.4, 0.5))
net = pair("Net", lambda n, c: material(n, blend((0.9, 0.9, 0.9), c, 0.3), 0.7, image="Net", alpha="holes",
                                        double_sided=True))
for side in (-1, 1):
    y = side * HALF_LENGTH
    front = (0, 0, 3)
    for inner, outer, depth, target in ((0.0, 0.2, 0.05, goal_frame), (0.2, 0.75, 0.03, post)):
        for x in (-1, 1):
            points = [(x * (GOAL_HALF + o), y - side * depth, h) for o, h in
                      ((inner, 0 if inner else ROUNDING), (outer, 0 if inner else ROUNDING),
                       (outer, GOAL_HEIGHT + outer), (inner, GOAL_HEIGHT + inner))]
            target[side].add(points, front)
        target[side].add([(-(GOAL_HALF + inner), y - side * depth, GOAL_HEIGHT + inner),
                          (GOAL_HALF + inner, y - side * depth, GOAL_HEIGHT + inner),
                          (GOAL_HALF + outer, y - side * depth, GOAL_HEIGHT + outer),
                          (-(GOAL_HALF + outer), y - side * depth, GOAL_HEIGHT + outer)], front)
    for x in (-GOAL_HALF, GOAL_HALF):
        for (d1, h1), (d2, h2) in zip(low_curve, low_curve[1:]):
            post[side].add([(x, y, 0), (x, y - side * d1, h1), (x, y - side * d2, h2)], (0, y, 1))
            # A bright edge along the curve
            wide = [(x * (1 + 0.0), y - side * d, h) for d, h in ((d1, h1), (d2, h2))]
            thin = [(x + (0.12 if x > 0 else -0.12), p[1] - side * 0.01, p[2] + 0.01) for p in wide]
            goal_frame[side].add([wide[0], wide[1], thin[1], thin[0]], (0, 0, 8))
    way = 0
    profile = goal_profile(4)
    for (d1, h1), (d2, h2) in zip(profile[1:], profile[2:]):
        step = math.hypot(d2 - d1, h2 - h1)
        net[side].add([(-GOAL_HALF, y + side * d1, h1), (GOAL_HALF, y + side * d1, h1),
                       (GOAL_HALF, y + side * d2, h2), (-GOAL_HALF, y + side * d2, h2)], (0, y, 3),
                      [(-GOAL_HALF / NET_SIZE, way / NET_SIZE), (GOAL_HALF / NET_SIZE, way / NET_SIZE),
                       (GOAL_HALF / NET_SIZE, (way + step) / NET_SIZE), (-GOAL_HALF / NET_SIZE, (way + step) / NET_SIZE)])
        way += step
        for x in (-GOAL_HALF, GOAL_HALF):
            corners = [(d1, h1), (d2, h2), (3, 3)]
            net[side].add([(x, y + side * d, h) for d, h in corners], (0, y, 3),
                          [(d / NET_SIZE, h / NET_SIZE) for d, h in corners])
    for x in (-GOAL_HALF, GOAL_HALF):
        corners = [(0, 0), (GOAL_DEPTH - GOAL_ROUNDING, 0), (3, 3)], [(0, 0), (0, GOAL_HEIGHT), (3, 3)]
        for part in corners:
            net[side].add([(x, y + side * d, h) for d, h in part], (0, y, 3),
                          [(d / NET_SIZE, h / NET_SIZE) for d, h in part])

# ---- Around the field -----------------------------------------------------------------------------

ground = shape("Ground", material("Ground", srgb(0x23272E), 0.9))
for a, b, side, is_goal in segments():
    ground.add([at(a, 0.0, -0.05), at(b, 0.0, -0.05), at(b, -8.0, -0.05), at(a, -8.0, -0.05)], UP)
    ground.add([at(a, -8.0, -0.05), at(b, -8.0, -0.05), at(b, -140.0, -0.05), at(a, -140.0, -0.05)], UP)
boards = pair("Board", lambda n, c: material(n, blend(c, (0, 0, 0), 0.45), 0.5, glow=1.2))
concrete = shape("Stands", material("Stands", srgb(0x4A505C), 0.9))
seats = pair("Seats", lambda n, c: material(n, blend(c, (0.02, 0.02, 0.03), 0.62), 0.7))
light = shape("Lights", material("Lights", (1.0, 0.97, 0.9), 0.5, glow=9.0))
bands = pair("Band", lambda n, c: material(n, c, 0.5, glow=3.0))

rows = [(10.5 + i * 0.95, 1.6 + i * 0.6) for i in range(10)] + [(21.5 + i * 0.95, 10.2 + i * 0.78) for i in range(9)]
crowd = [shape(f"Crowd{i}", material(f"Crowd{i}", has_colors=True, roughness=0.9), has_uv=False)
         for i in range(4)]
skins = [srgb(c) for c in (0xF1C9A5, 0xD9A074, 0xA8713F, 0x6B4423, 0x3F2A1D)]
shirts = [srgb(c) for c in (0xE8E8E8, 0x30343C, 0x8A1C2C, 0xD8B42A, 0x2C6E49, 0x707884)]


def add_ring_face(target, a, b, d1, h1, d2, h2, towards):
    target.add([at(a, -d1, h1), at(b, -d1, h1), at(b, -d2, h2), at(a, -d2, h2)], towards)


for a, b, side, is_goal in segments():
    add_ring_face(boards[side], a, b, 6.0, 0.0, 6.0, 1.1, INSIDE)
    add_ring_face(concrete, a, b, 6.0, 1.1, 6.4, 1.1, UP)
    add_ring_face(concrete, a, b, 9.6, 0.0, 9.6, 1.6, INSIDE)
    for start in (0, 10):
        tier = rows[start:start + 10]
        for i, (d, h) in enumerate(tier):
            if i:
                add_ring_face(seats[side], a, b, d, tier[i - 1][1], d, h, INSIDE)
            add_ring_face(concrete, a, b, d if i else d - 0.95, h, d + 0.95, h, UP)
    add_ring_face(concrete, a, b, 20.4, 6.0, 20.4, 9.3, INSIDE)
    add_ring_face(bands[side], a, b, 20.38, 9.3, 20.38, 10.2, INSIDE)
    # The roof, with lights along its edge, and the wall behind everything
    add_ring_face(concrete, a, b, 30.6, 16.0, 30.6, 24.5, INSIDE)
    add_ring_face(frame, a, b, 15.0, 27.0, 31.0, 24.5, (0, 0, 0))
    add_ring_face(frame, a, b, 15.0, 27.0, 15.0, 28.2, INSIDE)
    add_ring_face(light, a, b, 15.6, 26.88, 16.6, 26.72, (0, 0, 0))

for i, (d, h) in enumerate(rows):
    way = random.random()
    for a, b, side, is_goal in segments():
        size = math.hypot(b[0] - a[0] - (b[2] - a[2]) * d, b[1] - a[1] - (b[3] - a[3]) * d)
        while way < size:
            place = a[4] + way
            if random.random() < 0.66 and place % 13.0 > 1.1:
                p = blend(a, b, way / size)
                team = BLUE if side < 0 else ORANGE
                shirt = blend(team, (1, 1, 1), random.random() * 0.4) if random.random() < 0.5 else random.choice(shirts)
                shirt = tuple(c * random.uniform(0.7, 1.0) for c in shirt)
                target = random.choice(crowd)
                right = (p[3], -p[2], 0)
                tall = random.uniform(0.85, 1.1)
                x, y, _ = at(p, -d - 0.45 + random.uniform(-0.08, 0.08), 0)
                # Nobody sees the back and the feet. The front of the box points to the field.
                target.box((x, y, h + tall / 2), (0.44, 0.26, tall), right, shirt, ("back", "bottom"))
                target.box((x, y, h + tall + 0.12), (0.21, 0.2, 0.25), right, random.choice(skins), ("back", "bottom"))
            way += random.uniform(0.75, 1.05)
        way -= size

for item in shapes:
    item.create(root)
print("Triangles:", sum(len(f) - 2 for s in shapes for f in s.faces), "people:", sum(len(c.faces) for c in crowd) // 8)
save("Stadium")
