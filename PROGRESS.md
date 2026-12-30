# Progress

Read [CLAUDE.md](CLAUDE.md) first, then this file, then [context.md](context.md).

## Now

Milestone 5, scenes, on `feat/m5-scenes`. Order: add EnTT and yaml-cpp; `Scene`, `Entity` and components; hierarchy with
world transforms; drawing a scene; C++ behaviors; YAML save and load; prefabs; demo and docs.

## Done

- **Milestone 4, 3D renderer** (`m4-done`): meshes and basic shapes, physically based materials, sun with
  cascaded shadows, calculated or photographed sky, many lamps, bloom, tone mapping, smooth edges,
  debug lines, Low, Medium and High. The night scene with 50 lights needs 9.2 ms of GPU time on Medium.
- **Milestone 3, 2D renderer** (`m3-done`): rectangles, circles, lines, sprites, sprite sheets, animations and text in one
  draw call, a 2D camera, colors, random numbers, `--help`, automatic start tests for every demo.
  10,000 sprites need 2.1 ms per frame at 1920x1080.
- **Milestone 2, graphics interface** (`m2-done`): `Engine/src/Engine/RHI/` with an OpenGL backend, shader files
  with includes and hot reload, GPU timing, the debug overlay (F3), image tests, packaging of
  programs with their assets.
- **Milestone 1, core cleanup** (`m1-done`): everything in CLAUDE.md section 10 is fixed and tested.
  New: fixed and variable updates, typed input codes, gamepads, UUID, command line arguments for
  automatic runs, headless mode, screenshots, profiler marks, file helpers.
- **Milestone 0, foundation** (`m0-done`): CMake with presets, pinned submodules, tests, format rules,
  CI file, README. A clean clone was built and tested.

## Known issues

- The CI file has never run, because nothing has been pushed yet.
- Gamepad code is tested with fake data only. No gamepad was connected to this machine.
- `Environment::Load` (sky photos) blocks until the file is decoded. Milestone 6 moves it to worker threads.
- `release` starts 0.1 seconds slower than the others, because the profiler measures its clock.

## Decisions

Defaults chosen without the owner. Change any of them.

- **Assets** live in `assets/engine/`, `assets/sandbox/`, `assets/carball/` and so on, one folder per program.
- **Shaders and draw code use Vulkan-like rules**: images start at the top left and depth is reversed.
- **Warnings are errors** in the `debug` and `asan` presets, so new warnings cannot slip in. Turn off with `-DENGINE_WARNINGS_AS_ERRORS=OFF`.
- **`context.md`** holds the working notes needed to continue after an interruption. This file holds the status.
- **CLAUDE.md is committed**, because it calls itself the source of truth for the repo.
- New code uses one space between a type and a name. `clang-format` cannot keep the tab used in the old files.
- **Input names changed**: `IsKeyDown` means held, `IsKeyPressed` means "just now". Key codes are typed: `Key::W` instead of `ENGINE_KEY_W`.
- **Layers are owned by the application**: `PushLayer<GameLayer>()` instead of `PushLayer(new GameLayer())`.
- **The skills in CLAUDE.md section 17 are not installed.** I read both. They are short summaries of the C++ Core Guidelines and GoogleTest, which add nothing to CLAUDE.md, and installing them runs a third-party program.
- **Text uses distance images that we draw ourselves** from the outlines that stb_truetype reads. No separate font library.
- **AVX2 is required** (`x86-64-v3`). Change `ENGINE_CPU_BASELINE` for older computers.

## Needs owner

Nothing.
