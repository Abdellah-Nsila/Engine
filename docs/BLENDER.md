# Blender

How to bring models from [Blender](https://www.blender.org) into the engine. Tested with Blender 5.3.

## Export

Tell the script where Blender is, once per terminal, then export:

```bash
export BLENDER_PATH=/path/to/blender
./scripts/export.sh art/sandbox/Windmill.blend
```

This writes `assets/sandbox/Windmill.glb`. A running program loads the new file by itself. If you export by hand,
choose glTF Binary, the lighting mode "Unitless", and switch on cameras, lights, custom properties and "Apply Modifiers".

## Rules

- 1 unit is 1 meter.
- The front of a thing points to **+Y** in Blender. In the engine this is forward, -Z.
- Use the **Principled BSDF** material. These inputs work: base color, metallic, roughness, normal, alpha,
  emission, coat. Each can be a value or an image.
- Switch on **Backface Culling** in the material, unless both sides must be visible. It is faster.
- Alpha: connect a "Greater Than" node for holes with sharp edges. Everything else becomes real transparency, which is slower.
- For soft shadows in corners, add a node group named `glTF Material Output` with an input `Occlusion`.
- Objects that share a mesh (Alt+D in Blender) are drawn together, which is fast.

## Custom properties become components

Add a custom property to an object, in Object Properties. The name is the component, a dot, and the value:

| Property in Blender | Result |
|---|---|
| `Spin.Speed` = 2.0 | The entity gets the component `Spin` with the speed 2 |
| `PointLight.Color` = [1.0, 0.5, 0.0] | A light with this color |
| `Goal` = true | The component `Goal` with its normal values |

Properties with other names are ignored.

## Shapes for physics

These objects become colliders, and nobody sees them. See [physics](features/physics.md).

| Name | Shape |
|---|---|
| `COL_box_...` | A box around the mesh. The fastest one |
| `COL_hull_...` | The mesh without its holes |
| `COL_mesh_...` | Every triangle. Only for things that do not fall |

Make them children of the object that they belong to. With the custom property `RigidBody.Mass` on the parent, the
whole thing falls. `Collider.IsTrigger` = true makes a goal or a coin.
An empty with the name `SPAWN_...` marks a place, which a game finds with `scene.FindEntity("SPAWN_player")`.

## Limits

- No skeletons, animations or shape keys yet.
- Procedural textures (noise, voronoi, ...) must be baked into an image first.
- Curves and text become meshes. Hair and particles are left out.
