# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Creates Features.blend, which contains everything that the engine can import.

blender --background --factory-startup --python Tests/models/create_features.py
./scripts/export.sh Tests/models/Features.blend Tests/models/Features.glb
"""

import math
import os

import bpy


def make_image(name, size, is_data, get_color):
    image = bpy.data.images.new(name, size, size, alpha=True, is_data=is_data)
    pixels = []
    for y in range(size):  # The bottom row comes first.
        for x in range(size):
            pixels.extend(get_color(x / size, y / size))
    image.pixels = pixels
    image.pack()
    return image


def make_material(name, **values):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    shader = material.node_tree.nodes["Principled BSDF"]
    for key, value in values.items():
        shader.inputs[key.replace("_", " ")].default_value = value
    return material, shader, material.node_tree


def add_image(tree, image):
    node = tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    return node


def make_object(name, data, parent=None, location=(0, 0, 0), rotation=(0, 0, 0), materials=()):
    item = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(item)
    item.parent = parent
    item.location = location
    item.rotation_euler = rotation
    for material in materials:
        data.materials.append(material)
    return item


def make_mesh(name, create, **options):
    create(**options)
    item = bpy.context.object
    mesh = item.data
    mesh.name = name
    bpy.data.objects.remove(item)
    return mesh


bpy.ops.wm.read_factory_settings(use_empty=True)
add = bpy.ops.mesh

# Paint with a clear coat, and a second material on the same mesh
paint, _, _ = make_material(
    "Paint", Base_Color=(0.8, 0.05, 0.02, 1), Metallic=0.5, Roughness=0.4, Coat_Weight=1.0, Coat_Roughness=0.1
)
rubber, _, _ = make_material("Rubber", Base_Color=(0.02, 0.02, 0.02, 1), Roughness=0.9)
paint.use_backface_culling = True
rubber.use_backface_culling = True
body_mesh = make_mesh("BodyMesh", add.primitive_cube_add, size=1)
body_mesh.transform(__import__("mathutils").Matrix.Diagonal((2, 4, 1, 1)))
body = make_object("Body", body_mesh, location=(0, 0, 1), materials=[paint, rubber])
for polygon in body_mesh.polygons:
    polygon.material_index = 1 if polygon.normal.z < -0.5 else 0
body["PointLight.Range"] = 7.5
body["Text.Text"] = "Hello"
body["Text.Layer"] = 3
body["unrelated"] = "ignored"

# The same mesh on two objects that move with the body
wheel_mesh = make_mesh("WheelMesh", add.primitive_cylinder_add, radius=0.5, depth=0.4, vertices=24)
turned = (0, math.pi / 2, 0)
make_object("Wheel L", wheel_mesh, body, (-1.2, 1.5, -0.5), turned, [rubber])
make_object("Wheel R", wheel_mesh, body, (1.2, 1.5, -0.5), turned)

# An image with holes that glows. The top left quarter is red, and the bottom right one is empty.
def get_sign(u, v):
    if u < 0.5:
        return (1, 0, 0, 1) if v > 0.5 else (0, 0, 1, 1)
    return (0, 1, 0, 1) if v > 0.5 else (0, 0, 0, 0)


sign, shader, tree = make_material("Sign", Roughness=0.6, Emission_Strength=0.5)
image = add_image(tree, make_image("SignImage", 32, False, get_sign))
cut = tree.nodes.new("ShaderNodeMath")
cut.operation = "GREATER_THAN"
cut.inputs[1].default_value = 0.5
tree.links.new(image.outputs["Color"], shader.inputs["Base Color"])
tree.links.new(image.outputs["Color"], shader.inputs["Emission Color"])
tree.links.new(image.outputs["Alpha"], cut.inputs[0])
tree.links.new(cut.outputs[0], shader.inputs["Alpha"])
sign_mesh = make_mesh("SignMesh", add.primitive_plane_add, size=2)
make_object("Sign", sign_mesh, None, (-3.5, 0, 1.5), (math.pi / 2, 0, 0), [sign])

# Bumps, roughness, metal and corners without light, from images
def get_normal(u, v):
    x = math.sin(u * math.tau * 4) * 0.5
    y = math.sin(v * math.tau * 4) * 0.5
    z = math.sqrt(1 - x * x - y * y)
    return (x * 0.5 + 0.5, y * 0.5 + 0.5, z * 0.5 + 0.5, 1)


def get_surface(u, v):
    return (0.25 if v < 0.5 else 1, 0.2 if u < 0.5 else 0.8, 1 if v > 0.5 else 0, 1)


plate, shader, tree = make_material("Plate", Base_Color=(0.8, 0.6, 0.3, 1))
normals = add_image(tree, make_image("PlateNormals", 64, True, get_normal))
normal_map = tree.nodes.new("ShaderNodeNormalMap")
normal_map.inputs["Strength"].default_value = 0.75
tree.links.new(normals.outputs["Color"], normal_map.inputs["Color"])
tree.links.new(normal_map.outputs["Normal"], shader.inputs["Normal"])
surface = add_image(tree, make_image("PlateSurface", 32, True, get_surface))
channels = tree.nodes.new("ShaderNodeSeparateColor")
tree.links.new(surface.outputs["Color"], channels.inputs["Color"])
tree.links.new(channels.outputs["Green"], shader.inputs["Roughness"])
tree.links.new(channels.outputs["Blue"], shader.inputs["Metallic"])
output = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
output.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
group = tree.nodes.new("ShaderNodeGroup")
group.node_tree = output
tree.links.new(channels.outputs["Red"], group.inputs["Occlusion"])
plate_mesh = make_mesh("PlateMesh", add.primitive_plane_add, size=2)
make_object("Plate", plate_mesh, None, (3.5, 0, 1.5), (math.pi / 2, 0, 0), [plate])

glass, _, _ = make_material("Glass", Base_Color=(0.2, 0.6, 1, 1), Roughness=0.05, Alpha=0.3)
glass.surface_render_method = "BLENDED"
glass_mesh = make_mesh("GlassMesh", add.primitive_uv_sphere_add, radius=0.8, segments=32, ring_count=16)
for polygon in glass_mesh.polygons:
    polygon.use_smooth = True
make_object("Glass", glass_mesh, None, (0, -3.5, 0.8), materials=[glass])

# Colors that were painted on the mesh
colored, shader, tree = make_material("Colored", Roughness=0.8)
ground_mesh = make_mesh("GroundMesh", add.primitive_plane_add, size=14)
colors = ground_mesh.color_attributes.new("Colors", "FLOAT_COLOR", "POINT")
for i, color in enumerate([(0.1, 0.1, 0.4, 1), (0.4, 0.1, 0.1, 1), (0.1, 0.4, 0.1, 1), (0.4, 0.4, 0.4, 1)]):
    colors.data[i].color = color
attribute = tree.nodes.new("ShaderNodeVertexColor")
attribute.layer_name = "Colors"
tree.links.new(attribute.outputs["Color"], shader.inputs["Base Color"])
make_object("Ground", ground_mesh, materials=[colored])


def make_light(name, kind, energy, color, location, rotation=(0, 0, 0)):
    light = bpy.data.lights.new(name, kind)
    light.energy = energy
    light.color = color
    make_object(name, light, None, location, rotation)
    return light


make_light("Lamp", "POINT", 100, (1, 0.5, 0.25), (0, -1.5, 3.5))
spot = make_light("Spot", "SPOT", 200, (0.5, 0.75, 1), (3.5, -2, 4), (math.radians(35), 0, 0))
spot.spot_size = math.radians(60)
spot.spot_blend = 0.5
make_light("Sun", "SUN", 3, (1, 1, 1), (0, 0, 10), (math.radians(50), 0, math.radians(30)))

camera = bpy.data.cameras.new("Camera")
camera.sensor_fit = "VERTICAL"
camera.angle_y = math.radians(40)
make_object("Camera", camera, None, (0, -12, 6), (math.radians(68), 0, 0))
bpy.context.scene.camera = bpy.data.objects["Camera"]

folder = os.path.dirname(os.path.abspath(__file__))
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(folder, "Features.blend"), compress=True)
