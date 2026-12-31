# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

"""Exports the open .blend file as a .glb for the engine.

Use scripts/export.sh, which starts Blender with this script.
"""

import sys

import bpy


def export(path):
    bpy.ops.export_scene.gltf(
        filepath=path,
        export_format="GLB",
        use_visible=False,
        use_renderable=False,
        export_apply=True,  # Modifiers become part of the mesh.
        export_yup=True,
        export_cameras=True,
        export_lights=True,
        export_import_convert_lighting_mode="COMPAT",  # The engine expects these units.
        export_extras=True,  # Custom properties become components.
        export_image_format="AUTO",
        export_vertex_color="MATERIAL",
        export_tangents=False,  # The engine calculates them.
    )


if __name__ == "__main__":
    arguments = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    if len(arguments) != 1:
        sys.exit("usage: blender --background model.blend --python export.py -- model.glb")
    export(arguments[0])
