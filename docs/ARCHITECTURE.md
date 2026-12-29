# Architecture

## Structure

```
Games, Editor, Sandbox   ->   Engine   ->   Platform (GLFW, OpenGL)
```

Dependencies go one way only. The engine never includes editor or game code.

- `Engine/src/Engine/` is what games use.
- `Engine/src/Platform/` holds code for one system or graphics API.

## Decisions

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
