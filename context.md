# Context

Working notes, so work can continue after any interruption.
Status and history are in [PROGRESS.md](PROGRESS.md).

## Where we are

- Branch: `develop`, for everything. The old `feat/m*` branches are part of it. Deleting them is up to the owner.

## How to continue

```bash
git status && git log --oneline -5
cmake --preset debug && cmake --build --preset debug -j4 && ctest --preset debug
```

Then follow "Now" in PROGRESS.md.

## Design of the editor

- **`Document`** has the open scene, the selection, undo and play mode. It knows no windows, so tests use it directly.
  Undo keeps a copy of the whole scene per step. Panels change the scene first and then call `Commit("Move Box")`.
- **Playing** runs a copy of the scene. Stop throws the copy away.
- **Panels** are in `Editor/src/Panels/`, one class each: viewport, scene tree, inspector, assets, log.
  `EditorLayer` has the frame around them: top bar, dock space, status bar, dialogs and shortcuts.
- **The inspector** is a `FieldVisitor` that draws one widget per value, so components of games appear by themselves.
- **The layout** keeps its proportions when the window changes its size. "Reset layout" restores it.
- **Settings, layout and unsaved scenes** are in `.editor/` next to `assets/`. Git ignores the folder. Headless runs do
  not read or write it.
- **UI tests** find buttons by their name (`Engine/ImGui/ImGuiItems.h`) and click on them with fake mouse events.
- **The editor is a library with a small program.** Tests link the library. Games will be libraries too, so the editor
  can contain their components.
- Do not use `ImGuizmo::ViewManipulate`: Autodesk has a patent on this cube.

## Design of physics, sound, particles and game UI

- **`SceneBodies<Library>`** (`Engine/Physics/SceneBodies.h`) has the logic for both worlds: find bodies, compare with last
  time, write back. `PhysicsWorld.cpp` (Jolt) and `PhysicsWorld2D.cpp` (Box2D) fill in the library part.
- **A fixed update**: start components, read the scene, `OnFixedUpdate` of all, read again, step, write back, contacts.
- **Vehicles and characters are not in the engine.** An arcade car is rays plus velocities and belongs to the game.
- **Sound (next)**: miniaudio behind `Audio`. `Audio::Play(sound, options)` for short sounds, `SoundSourceComponent` for
  things that make noise, the active camera listens. No device when headless, so tests read the samples.
- **Particles**: `ParticleEmitterComponent`, moved by the processor, drawn as pictures that face the camera.
- **UI of games**: a component function like `OnDrawUi(Entity, UiCanvas&)` over `Renderer2D`. Coordinates as if the window
  were 1080 high. Cameras get a part of the window, for split screen.
- **Games are static libraries plus a small program**, so the editor can contain their components.

### Numbers for CarBall

1 unit of the real game is 1 cm. Gravity 6.5 m/s2, car at most 23 m/s, supersonic from 22, boost 9.9 m/s2 (33.3 of 100 per
second), jump 2.92 m/s plus 14.6 m/s2 while held for up to 0.2 s, second jump 2.92 m/s, dodge about 5 m/s, spin at most
5.5 rad/s, air turning 12.5 / 9.1 / 38.3 rad/s2 (pitch, yaw, roll). Ball: radius 0.92 m, bounce 0.6, at most 60 m/s and 6 rad/s.
Field: 81.9 x 102.4 x 20.4 m with cut corners, goals 17.9 wide, 6.4 high, 8.8 deep. 28 small pads (12, back after 4 s) and
6 large ones (100, 10 s). Friction and bounce by pair: car and ball 2 / 0, car and field 0.3 / 0.3, two cars 0.09 / 0.1.
These are from memory. Compare them with a public source before use.

### The 2D action game

Run, jump of variable height, dash, wall slide and jump, attack in four directions with a bounce, a few enemies, health and
healing, rooms with camera limits, layered backgrounds, particles. The player is a dynamic body without rotation and
friction. `CastBox` finds the ground, `FindInBox` the victims of an attack.

## Design of milestone 5

- **A component is a plain struct.** Functions that it may have, found at compile time, no base class:
  `VisitFields(FieldVisitor&)` (then it is saved and the editor can show it), `OnStart(Entity)`,
  `OnFixedUpdate(Entity, Timestep)`, `OnUpdate(Entity, Timestep)`, `OnDestroy(Entity)`.
- **`FieldVisitor`** goes through the fields of a component. YAML writer, YAML reader, the editor's inspector (M7) and
  the replacement of ids after copying are visitors. So a component lists its fields only once.
- **`ComponentRegistry`** knows every component type by name, with functions to add, copy, visit and update it.
  Games call `ComponentRegistry::Register<Spin>("Spin")` before they load a scene that contains it.
- **`Entity`** is a scene pointer and an EnTT number. `Scene.h` has both classes, because their templates need each other.
- **Nothing disappears during an update.** Destroyed entities and removed components go away when the outermost
  `Update`, `FixedUpdate` or `Each` ends, so loops stay valid.
- **Hierarchy** is a linked list (parent, first and last child, previous, next). The order is kept and saved.
- **`Transform`** is relative to the parent. `WorldTransformComponent` is calculated before drawing.
- **References**: other entities by `UUID`, assets by `AssetHandle`. Both survive copying and saving.
- **A prefab is a scene** that is put into another scene: `scene.Instantiate(prefab)`. An imported .glb (M6) is one too.
- **`SceneRenderer`** draws a scene from any camera into any target. One per view.
- **Scene files** are YAML. Components that the program does not know are kept as text and saved again.
- **`AssetManager`**: names are paths in the asset folder, handles are hashes of the names. Worker threads read files,
  the main thread creates the graphics objects. Parts of a model: `x/Car.glb/meshes/Wheel`.
- **Art** is in `art/<program>/`, made by Python scripts for Blender. `scripts/export.sh` writes `assets/<program>/`.

## Useful commands

```bash
# Look at an app without opening a window
./build/debug/bin/Sandbox --headless --frames 30 --screenshot build/shots/sandbox.png

# Before every commit
./scripts/format.sh && cmake --build --preset debug -j4 && ctest --preset debug

# Speed of an app
./build/release/bin/Sandbox --headless --size 1920x1080 --frames 600 --stats

# Rendering tests with Mesa's software renderer, like on the CI computers
LIBGL_ALWAYS_SOFTWARE=1 ctest --preset debug

# At the end of a milestone: all presets, and the sanitizers with a real window
LSAN_OPTIONS=suppressions=Tests/lsan.supp ./build/asan/bin/Sandbox --frames 60
```

## Things learned

- The shell is zsh. Write `${var}:x`, not `$var:x`, because zsh reads `:x` as a modifier. `cd` stays active between commands.
- GLFW's null platform plus EGL gives an OpenGL 4.6 context with no window, on the real GPU. Headless and
  windowed runs give identical images. The headless surface has a single buffer, and there Mesa ignores
  `glClearBuffer` and `glClearNamedFramebuffer` for the window. Use `glClear`.
- Mesa also reports shader compile errors through the debug callback. We skip those.
- The GPU lowers its clock when it has little to do, so times of a light scene look too high.
- Dear ImGui 1.93 changed `ImDrawList`: `AddLine` no longer adds half a pixel, and closed shapes draw their border inside.
- `glfwSwapBuffers` of the headless window does not send work to the GPU. `Device::Present` calls `glFlush`,
  or two frames would run together and the frame times would be wrong.
- `dist` and `debug` images can differ by one step of brightness in a few pixels, because of rounding.
- Do not use `fract(sin(x))` for random numbers in shaders. The result depends on the graphics card.
- Glad is version 1 (0.1.36), so the loader function is `gladLoadGLLoader`.
- The GPU has no bindless textures (`GL_ARB_bindless_texture`). It has S3TC, ASTC, anisotropic filtering,
  shader draw parameters and subgroups.
- Third-party types stay out of public headers. `Log.h` uses `std::format`, not spdlog.
