# Architecture

## Structure

```
Games, Editor, Sandbox   ->   Engine   ->   Platform (GLFW, OpenGL)
```

Dependencies go one way only. The engine never includes editor or game code.

- `Engine/src/Engine/` is what games use.
- `Engine/src/Platform/` holds code for one system or graphics API.

| Folder in `Engine/src/Engine/` | Content |
|---|---|
| `Core/` | Application, layers, events, input, time, log, files |
| `RHI/` | The graphics interface: device, buffers, textures, pipelines, passes |
| `Renderer/` | What draws with it: the 2D and 3D renderers, cameras, materials, sky, fonts, shader files, images |
| `Scene/` | Entities, components, scene files, and the renderer for whole scenes |
| `Assets/` | Loads files in the background and hands out handles |
| `Physics/` | Moves the entities of a scene, in 3D and in 2D |
| `Audio/` | Plays sounds and music, and the sounds of a scene |
| `UI/` | Draws scores, bars and menus of games |
| `ImGui/` | Connects Dear ImGui to the application |
| `Debug/` | Profiler marks, speed statistics, the debug overlay |

## One frame

1. Read the window events and the gamepads.
2. Add and remove layers.
3. Run `OnFixedUpdate` zero or more times, always with the same time step.
4. Start the frame on the GPU. This waits if the GPU is more than one frame behind.
5. Run `OnUpdate` once. Layers draw here.
6. Run `OnImGuiRender` once, on top of everything.
7. Show the image.

## Decisions

**The graphics interface follows Vulkan, not OpenGL.** Settings are fixed pipeline objects,
drawing happens in passes that say what they clear, and shaders read bind groups. OpenGL can
do all of that, while the opposite direction would be hard. We did not add barriers or
descriptor pools, because no current backend needs them.

**The backend is chosen once**, in `Device::Create`. Virtual calls happen per pass, pipeline
and draw call. Batches keep the number of draw calls low.

**One convention for images: the first row is the top.** OpenGL starts at the bottom.
`glClipControl` turns that around for our own framebuffers, so nobody has to flip images.
Only the window itself keeps the direction of OpenGL.

**Reversed depth with an infinite far plane.** Near is 1 and far is 0 in a float buffer. This
keeps precision at any distance, which a large world needs, and costs nothing.

**Two frames in flight.** The processor prepares one frame while the GPU draws the one before.
A third would add delay between the gamepad and the picture.

**State is cached in the command list**, so renderers can set everything and pay only for
changes. Deleting any object clears the cache, because OpenGL reuses the numbers of objects.

**The 2D renderer sends one small record per picture**, and the vertex shader makes the four
corners. Shapes, sprites and text share one shader, so they can share a draw call in any
order. A `switch` in the shader chooses between 16 images, because the GPU has no way to
use an unlimited number of them.

**The 3D renderer lights every object while it draws it** (Forward+). A grid divides the view into
cells, and each pixel checks only the lamps of its cell. Drawing materials into several images first
(deferred) needs more memory bandwidth, which an integrated GPU does not have, and has problems with glass.

**The camera is the center of the world for the GPU.** All positions are relative to it, so nothing
shakes at the far end of a large map.

**The CPU sorts and groups objects.** Draw calls went from thousands to dozens with that alone, so GPU
culling and indirect draws can wait until a profile asks for them.

**Components are plain structs without a base class.** The compiler finds functions such as `OnUpdate` by their name.
A component lists its values once, in `VisitFields`, and saving, loading, copying and the editor all use that list.
Hazel has a separate class for scripts and writes the code for saving by hand for every component.

**Nothing disappears from a scene during an update.** Destroyed entities wait until the end, so no loop
needs special care.

**Physics compares instead of being told.** Before each step it looks at every collider and body, and changes only
what is different from last time. Components stay plain structs without setters, and everything works: the editor,
undo, scene files and games all just write values. Looking at 10,000 colliders costs 1.6 ms.

**3D and 2D physics share their logic.** One template finds the bodies, compares and writes back. Jolt and Box2D
only fill in a small list of functions, so both worlds follow the same rules.

**Drawing shows a place between the last two physics steps.** The transform always holds the real place. Only the
renderer sees the smooth one, so game code never gets values that physics did not calculate.

**Sound is mixed by us and only then given to the sound card.** miniaudio can do both in one step, but like this
every run without a card does the same, and tests can read the samples: is it loud, on the left, over in time? We use
its low-level parts, because its own file loading would be a second asset manager.

**The processor moves the particles.** They are drawn like sprites, in one draw call per image. 10,000 of them are cheap
enough, they work in 2D and 3D, and game code can read them. Moving them on the graphics card would only pay off for
many more.

**The editor stores undo steps as whole scenes.** Copying 10,000 entities takes 5 ms, and everything can be undone
without extra code for each action. Playing also uses a copy, so stopping restores everything.

**A component needs no code for the editor.** The inspector draws the fields that `VisitFields` lists, so components
of a game appear there by themselves.

**The editor is a library with a small program around it.** Tests start all of it without a window, find buttons by
their names, and click, drag and type like a person.

**A model is a scene.** Importing a .glb gives entities with normal components. There is no second kind of object tree.

**The handle of an asset is calculated from its name.** There is no database of assets that could get lost or cause
conflicts in Git. The price: renaming a file breaks the links to it, which show up as something pink.

**Threads only read files.** Everything that touches the graphics card happens on the main thread, in small steps
that take at most 3 ms per frame.

**Edges are smoothed by color, not by brightness.** The original FXAA misses a beige wall in front of a
blue sky, because both are equally bright.

**Letters are stored as distances to their edge.** One image then gives sharp text at all
sizes, with outlines and glow for free. Normal letter images would need one per size.

**Dear ImGui draws with its official OpenGL backend**, not through our interface. It is
maintained by others, and a new graphics API gets its own official backend.

**Image tests compare averages of small blocks.** Graphics cards filter textures differently.
The same reference images work with Intel hardware and Mesa's software renderer.

**Our own log functions around spdlog.** Games do not see spdlog, and messages use
`std::format` from the standard library. Replacing the logger touches one file.

**Input state is built from events, not asked from GLFW.** It can be tested without a
window, and it knows what was "just pressed". Fixed updates have their own memory of that,
because a frame can contain none or several of them.

**Headless mode uses the same window code.** GLFW has a "null" platform that gives a real
OpenGL context without a window. Tests therefore run the code that players run.

**Asserts exist only in debug builds.** Errors that a user can cause are handled in every build.

**Static library.** The engine is linked into each app. The first version was a shared
library, which needed the file copied next to every app and exported symbols.
We gain simple builds and better optimization. We lose replacing the engine without
rebuilding the game, which nobody needs.

**CMake with presets, not Premake.** Every library we use supports CMake, so we no longer
need private forks that only added Premake files.

**Third-party code is optimized in debug builds.** Physics and UI stay fast while our own
code keeps full debug information.

**AVX2 baseline.** We compile for `x86-64-v3` (Intel since 2013, AMD since 2015).
Change `ENGINE_CPU_BASELINE` for older computers.

**Compiler cache inside `build/`.** `ccache` normally writes to the home folder. Keeping
it here makes it easy to delete, and it is limited to 2 GB.
