# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""What the scripts for the models of CarBall share: materials, and meshes made from lists of faces."""

import os

import bpy
from mathutils import Vector

FOLDER = os.path.dirname(os.path.abspath(__file__))
TEXTURES = os.path.join(FOLDER, "../../assets/carball/textures")


def srgb(code):
    """The linear color of a web color such as 0xFF8000."""
    parts = [((code >> shift) & 255) / 255 for shift in (16, 8, 0)]
    return tuple(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in parts)


def material(name, color=(1, 1, 1), roughness=0.8, metallic=0.0, glow=0.0, coat=0.0, image=None, alpha=None,
             has_colors=False, double_sided=False):
    """alpha is None, "blend" for glass or "holes" for a net. has_colors uses the colors of the corners."""
    result = bpy.data.materials.new(name)
    result.use_nodes = True
    result.use_backface_culling = not double_sided
    nodes, links = result.node_tree.nodes, result.node_tree.links
    shader = nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*color, 1)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Coat Weight"].default_value = coat
    if glow > 0:
        shader.inputs["Emission Color"].default_value = (*color, 1)
        shader.inputs["Emission Strength"].default_value = glow
    if image:
        texture = nodes.new("ShaderNodeTexImage")
        texture.image = bpy.data.images.load(os.path.join(TEXTURES, image + ".png"), check_existing=True)
        texture.image.pack()
        tint = nodes.new("ShaderNodeMix")
        tint.data_type = "RGBA"
        tint.blend_type = "MULTIPLY"
        tint.inputs["Factor"].default_value = 1
        links.new(texture.outputs["Color"], tint.inputs[6])
        tint.inputs[7].default_value = (*color, 1)
        links.new(tint.outputs[2], shader.inputs["Base Color"])
        if alpha == "blend":
            links.new(texture.outputs["Alpha"], shader.inputs["Alpha"])
            result.surface_render_method = "BLENDED"
        elif alpha == "holes":
            cut = nodes.new("ShaderNodeMath")
            cut.operation = "GREATER_THAN"
            cut.inputs[1].default_value = 0.5
            links.new(texture.outputs["Alpha"], cut.inputs[0])
            links.new(cut.outputs[0], shader.inputs["Alpha"])
    if has_colors:
        colors = nodes.new("ShaderNodeVertexColor")
        colors.layer_name = "Color"
        links.new(colors.outputs["Color"], shader.inputs["Base Color"])
    return result


class Shape:
    """Collects faces. Points at the same place are one vertex, so smooth surfaces are smooth."""

    def __init__(self, name, material, is_smooth=False, has_shadow=False, has_uv=True):
        self.name, self.material = name, material
        self.is_smooth, self.has_shadow, self.has_uv = is_smooth, has_shadow, has_uv
        self.points, self.faces, self.places, self.colors = [], [], [], []
        self.numbers = {}

    def add(self, points, towards=None, uv=None, color=None):
        """One face. `towards` is a point on its visible side."""
        points = [Vector(p) for p in points]
        uv = list(uv) if uv else [(0, 0)] * len(points)
        # Corners at the same place would make a damaged face.
        kept = [i for i in range(len(points)) if (points[i] - points[i - 1]).length > 1e-5]
        if len(kept) < 3:
            return
        points, uv = [points[i] for i in kept], [uv[i] for i in kept]
        if towards is not None:
            normal = Vector((0, 0, 0))
            for i in range(1, len(points) - 1):
                normal += (points[i] - points[0]).cross(points[i + 1] - points[0])
            if normal.dot(Vector(towards) - points[0]) < 0:
                points.reverse()
                uv.reverse()
        face = []
        for point in points:
            key = tuple(round(c, 4) for c in point) if self.is_smooth else len(self.points)
            if key not in self.numbers:
                self.numbers[key] = len(self.points)
                self.points.append(point)
            face.append(self.numbers[key])
        self.faces.append(face)
        self.places += uv
        self.colors += [(*(color or (1, 1, 1)), 1)] * len(face)

    def box(self, center, size, right=(1, 0, 0), color=None, skip=()):
        """A box that stands upright. `right` is the direction of its width. `skip` leaves out sides."""
        center, right, up = Vector(center), Vector(right).normalized(), Vector((0, 0, 1))
        ahead = up.cross(right)
        axes = [right * size[0] / 2, ahead * size[1] / 2, up * size[2] / 2]
        for name, a, b, c in (("right", 0, 1, 2), ("front", 1, 0, 2), ("top", 2, 0, 1)):
            for sign, side in ((1, name), (-1, {"right": "left", "front": "back", "top": "bottom"}[name])):
                if side in skip:
                    continue
                middle = center + axes[a] * sign
                corners = [middle - axes[b] - axes[c], middle + axes[b] - axes[c],
                           middle + axes[b] + axes[c], middle - axes[b] + axes[c]]
                self.add(corners, middle + axes[a] * sign, [(0, 0), (1, 0), (1, 1), (0, 1)], color)

    def create(self, parent=None):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.points, [], self.faces)
        if self.has_uv:
            mesh.uv_layers.new(name="UV").data.foreach_set("uv", [c for uv in self.places for c in uv])
        if any(color != (1, 1, 1, 1) for color in self.colors):
            attribute = mesh.color_attributes.new("Color", "BYTE_COLOR", "CORNER")
            attribute.data.foreach_set("color", [c for color in self.colors for c in color])
        mesh.materials.append(self.material)
        mesh.polygons.foreach_set("use_smooth", [self.is_smooth] * len(mesh.polygons))
        mesh.update()
        item = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(item)
        item.parent = parent
        if not self.has_shadow:
            item["Mesh.CastsShadow"] = False
        return item


def save(name):
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(FOLDER, name + ".blend"), compress=True)
