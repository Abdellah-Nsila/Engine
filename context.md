# Context

Working notes, so work can continue after any interruption.
Status and history are in [PROGRESS.md](PROGRESS.md).

## Where we are

- Branches: `feature/<name>` from `develop`, merged back with `--no-ff` when tested and then deleted.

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
- **Sound** (done): miniaudio behind `Audio`, see [sound.md](docs/features/sound.md). We mix, and the sound card only gets
  the result. Runs with `--headless` or `--frames` have no card, so tests read the samples. `UpdateSounds` at the end of
  `Scene::Update` follows the sources. Split screen has to set all listeners at once, which belongs to CarBall.
- **Particles** (done): `ParticleEmitterComponent`, see [particles.md](docs/features/particles.md).
- **UI of games** (done): `UiCanvas` and `UiMenu`, see [ui.md](docs/features/ui.md). Split screen: one `SceneRenderer` and one
  image per player, drawn with `UiCanvas::DrawImage`.
- **Games are static libraries plus a small program**, so the editor can contain their components.

### CarBall

How to play and what is in which file: [Games/CarBall/README.md](Games/CarBall/README.md). All numbers and rules, compared
with public sources, are in [docs/CARBALL.md](docs/CARBALL.md).

- The car is not the vehicle of Jolt: rays, springs and grip as described there, with the measured values as tests.
- **A fixed step** (`Match::Update`, then `Scene::FixedUpdate`): phase, returning cars, prediction, controls, cars, ball,
  hits, bumps, pads, goals. A crash slows both cars down in the physics, so `UpdateBumps` looks one step ahead.
- **`Match` knows no pictures and sounds.** It fills a list of `MatchEvent`, and `Session` gives them to the view, the
  sounds and the displays. So a test plays minutes of a match in a second.
- **Bots** think 60 times per second about one shared prediction of the ball. `Match: better bots win` compares them.
- **For pictures**: `--play match --autopilot --skip 16 --frames 38` always shows the same moment. The log says when goals
  happen.

### Wickling, the 2D action game

A small candle with a pin explores dark caves: run, jump of variable height, slide and jump at walls, dash (found on the
way), strikes in four directions with a bounce, wax that heals, creatures, thorns, lanterns to rest, and a moth queen.

- **Rooms are text files** in `assets/wickling/rooms/`, one letter per square meter. `Room` makes the colliders. Every
  room is a scene of its own, so leaving one frees everything.
- **The hero and the creatures move by searching** (`MoveBox`, with `CastBox` of the engine), not by being pushed. So a
  jump has the same height every time, and platforms work from below. Their bodies are kinematic, and get the
  velocity for the way that is free. So the engine can smooth the motion.
- **`HeroComponent::Step` needs only the physics world.** A test searches with it whether all rooms can be crossed.
- **`World` knows no pictures and sounds**, like `Match` of CarBall. It fills a list of `WorldEvent`.
- **Rock** is drawn between the centers of four fields, see `rock()` in `tools/art/wickling.py`. So 16 pictures are enough
  for all shapes, and they follow the colliders.
- **Rules follow Hollow Knight, art and names are ours**: 5 flames of life, 11% wax per hit, 33% to heal (hold) or to throw a
  flare (tap), thorns cost one flame and bring the hero back to safe ground, lanterns save, death returns to the last one.
  Keys are the same: arrows, Z jump, X strike, C dash, A heal and flare. Menus: start, four profiles, options, quit.
- **Files**: `Room`, `MoveBox`, `Hero`, `Creature`, `World` (rules), `WorldView`, `WorldSounds`, `Hud`, `Session`,
  `GameSettings` (with `SaveGames`), `PlayerInput`, `GameLayer`, `WicklingApp`.
- **`WorldView` belongs to one room.** `Session` makes a new one when `World` reports `RoomEntered`, because the scene is new.
- **Look at a place**: `--room garden --place 12,4 --everything --skip 2 --script "right:1,strike:0.1" --saves none`, together with
  `--headless --frames 3 --screenshot x.png`.
- **Six rooms in a row**: hearth, chimney, garden, windhall (dash), bridge, throne (queen).
- **Not ours, all listed in `assets/CREDITS.md`**: fonts Cinzel and EB Garamond (OFL), music and some sounds (CC0).
- **Commits have no line about Claude.** The owner asked for that on 2026-12-31.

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

# All tests in half the time: two halves next to each other, with -j2 when memory is short
ctest --preset debug -R "^Editor" -j2 & ctest --preset debug -E "^Editor" -j2; wait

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
- `dist` has no tests, but its own warnings: functions that only asserts or reloading use. Build it before a milestone
  ends, and compare its pictures with those of `release`.
- Do not use `fract(sin(x))` for random numbers in shaders. The result depends on the graphics card.
- Glad is version 1 (0.1.36), so the loader function is `gladLoadGLLoader`.
- The GPU has no bindless textures (`GL_ARB_bindless_texture`). It has S3TC, ASTC, anisotropic filtering,
  shader draw parameters and subgroups.
- Third-party types stay out of public headers. `Log.h` uses `std::format`, not spdlog.
- miniaudio 0.11.26 ties every sound to the first listener, and its setter refuses "the closest one". `Audio.cpp` sets the
  field directly. Code that includes `miniaudio.h` needs the same `MA_NO_...` options as the library, or structs differ.
- Dear ImGui gets its time from the application, so a frame of an automatic run is 1/60 s for it too. Four clicks within
  0.3 s are not two double clicks.
- Give every member of a component a default value (`= {}`), or `Add<T>({ .A = 1 })` warns about the missing ones.
- Small test programs outside of the application have to call `AssetManager::Update()` in their loop. Without it, no file
  ever finishes loading.
