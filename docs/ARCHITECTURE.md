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
| `Renderer/` | Images; the renderer comes with milestone 2 |
| `ImGui/` | Connects Dear ImGui to the application |
| `Debug/` | Profiler marks |

## One frame

1. Read the window events and the gamepads.
2. Add and remove layers.
3. Run `OnFixedUpdate` zero or more times, always with the same time step.
4. Run `OnUpdate` once. Layers draw here.
5. Run `OnImGuiRender` once, on top of everything.
6. Show the image.

## Decisions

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
