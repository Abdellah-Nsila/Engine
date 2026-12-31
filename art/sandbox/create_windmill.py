# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Creates Windmill.blend. The custom property on the sails becomes a component of the Sandbox.

blender --background --factory-startup --python art/sandbox/create_windmill.py
./scripts/export.sh art/sandbox/Windmill.blend
"""

import math
import os

import bpy

bpy.ops.wm.read_factory_settings(use_empty=True)
add = bpy.ops.mesh


def make_material(name, color, roughness=0.8):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    shader = material.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*color, 1)
    shader.inputs["Roughness"].default_value = roughness
    material.use_backface_culling = True
    return material


def finish(name, material, parent=None):
    """Names the new object and gives it a material and soft edges."""
    item = bpy.context.object
    item.name = name
    item.data.name = name
    item.data.materials.append(material)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    bevel = item.modifiers.new("Bevel", "BEVEL")
    bevel.width = 0.03
    bevel.segments = 2
    if parent:
        item.parent = parent
    return item


stone = make_material("Stone", (0.75, 0.7, 0.6))
wood = make_material("Wood", (0.25, 0.12, 0.05))
roof = make_material("Roof", (0.5, 0.08, 0.05), 0.6)
cloth = make_material("Cloth", (0.9, 0.88, 0.8), 0.95)

add.primitive_cone_add(vertices=12, radius1=1.5, radius2=1.0, depth=4, location=(0, 0, 2))
tower = finish("Tower", stone)
add.primitive_cone_add(vertices=12, radius1=1.25, radius2=0, depth=1.2, location=(0, 0, 2.6))
finish("Cap", roof, tower)
add.primitive_cube_add(size=1, location=(0, 1.4, -1.35), scale=(0.7, 0.2, 1.3))
finish("Door", wood, tower)

# The front of a model points to +Y in Blender, which is -Z in the engine.
add.primitive_cylinder_add(vertices=12, radius=0.18, depth=0.7, location=(0, 1.3, 1.5), rotation=(math.pi / 2, 0, 0))
sails = finish("Sails", wood, tower)
sails["Spin.Speed"] = 1.0
sails["Spin.Axis"] = [0.0, 0.0, 1.0]
for i in range(4):
    turn = i * math.pi / 2 + 0.3
    across, up = math.sin(turn), math.cos(turn)
    add.primitive_cube_add(size=1, location=(across * 1.4, 0.2, up * 1.4), rotation=(0, turn, 0), scale=(0.1, 0.1, 2.6))
    finish(f"Beam {i + 1}", wood, sails)
    side, down = math.cos(turn) * 0.3, -math.sin(turn) * 0.3
    add.primitive_cube_add(
        size=1,
        location=(across * 1.7 + side, 0.2, up * 1.7 + down),
        rotation=(0, turn, 0),
        scale=(0.55, 0.04, 1.9),
    )
    finish(f"Sail {i + 1}", cloth, sails)

folder = os.path.dirname(os.path.abspath(__file__))
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(folder, "Windmill.blend"), compress=True)
