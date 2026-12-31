# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Creates Colliders.blend: shapes for physics, which are recognized by their names.

blender --background --factory-startup --python Tests/models/create_colliders.py
./scripts/export.sh Tests/models/Colliders.blend Tests/models/Colliders.glb
"""

import math
import os

import bpy


def make_object(name, vertices, faces, parent=None, location=(0, 0, 0), rotation=(0, 0, 0), scale=(1, 1, 1)):
    mesh = None
    if vertices:
        mesh = bpy.data.meshes.new(name + " mesh")
        mesh.from_pydata(vertices, [], faces)
    item = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(item)
    item.parent = parent
    item.location = location
    item.rotation_euler = rotation
    item.scale = scale
    return item


def make_box(low, high):
    vertices = [(x, y, z) for x in (low[0], high[0]) for y in (low[1], high[1]) for z in (low[2], high[2])]
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    return vertices, faces


bpy.ops.wm.read_factory_settings(use_empty=True)

# A crate that falls. Its collider is a part of it, and its center is not at the origin.
crate = make_object("Crate", *make_box((-1, -0.5, 0), (1, 0.5, 1)), location=(0, 0, 3))
crate["RigidBody.Mass"] = 12.0
box = make_object("COL_box_crate", *make_box((-0.5, -0.5, 0), (0.5, 0.5, 1)), parent=crate, scale=(2, 1, 1))
box["Collider.Friction"] = 0.25

# A pyramid, and a ramp made of single triangles
make_object(
    "COL_hull_stone",
    [(-1, -1, 0), (1, -1, 0), (1, 1, 0), (-1, 1, 0), (0, 0, 1)],
    [(0, 3, 2, 1), (0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)],
    location=(5, 0, 0),
)
make_object("COL_mesh_ramp", [(-1, -2, 0), (1, -2, 0), (1, 2, 1), (-1, 2, 1)], [(0, 1, 2, 3)], location=(-5, 0, 0))
goal = make_object("COL_box_goal", *make_box((-1, -1, 0), (1, 1, 2)), location=(0, 8, 0))
goal["Collider.IsTrigger"] = True

make_object("SPAWN_player", None, None, location=(2, -4, 0), rotation=(0, 0, math.pi / 2))

bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(os.path.dirname(os.path.abspath(__file__)), "Colliders.blend"))
