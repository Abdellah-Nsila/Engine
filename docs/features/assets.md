# Assets

Loads images, models and everything else from the folder `assets/`. Each file is read once, on another thread,
so the game never stops.

## Example

```cpp
const AssetHandle car = AssetManager::GetHandle("mygame/Car.glb");

// Later, in OnUpdate. The result is null until the file is there.
if (const Ref<Scene> model = AssetManager::Get<Scene>(car))
	scene.Instantiate(*model);

// Or wait for it, for example at the start of a level.
const Ref<Texture> image = AssetManager::Load<Texture>("mygame/Grass.png");
```

Components contain handles: `entity.Add<SpriteComponent>({ .Image = AssetManager::GetHandle("mygame/Hero.png") })`.

## What can be loaded

| Files | Type |
|---|---|
| `.png` `.jpg` `.jpeg` `.tga` `.bmp` | `Texture` |
| `.glb` `.gltf` | `Scene`, with its meshes and materials. See [Blender](../BLENDER.md) |
| `.scene` | `Scene` |
| `.material` | `Material`. The editor writes these files |
| `.hdr` | `Environment`, a photo of a sky |
| `.ttf` `.otf` | `Font` |

- **Names** are paths in the asset folder. Parts of a model follow after the file:
  `mygame/Car.glb/meshes/Wheel`, `mygame/Car.glb/materials/Paint`.
- **Basic shapes** are always there: `BasicShapes::Box`, `Sphere`, `Plane`, `Cylinder`, `Cone`, `Capsule`.
- **Your own objects** can get a name too: `AssetManager::Add("mygame/Gold", material)`.
- **Changed files** are loaded again while the game runs. Not in `dist`.
- **Missing or damaged files** show something pink, and the log says why.

## Limits

- Nothing is unloaded before the program ends.
- Models have no skeletons and animations yet.
- Images are not compressed in memory. One with 2048x2048 pixels needs 22 MB.
