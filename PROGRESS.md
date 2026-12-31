# Progress

Read [CLAUDE.md](CLAUDE.md) first, then this file, then [context.md](context.md).

## Now

Each feature gets a branch `feature/...`, which is merged into `develop` when it is tested.

Milestones 0 to 7 are done and tagged, and so are both games that the owner asked for. Nothing is half finished.
Possible next steps, when the owner wants them: play both games with a real gamepad and tune them, then milestone 11.

## What the owner asked for

Added on 2026-12-30. This is newer than CLAUDE.md, so it wins where they differ.

- **Git flow**: a branch `feature/...` for every feature, merged into `develop` when it works. `develop` can always be
  tried out. Nothing is pushed, the owner does that. Keep the workspace clean, without unneeded files.
- **Only the features that are needed, and those must work very well.** Milestones 11 to 14 have to wait.
- **The editor** must be solid and fast, with a layout that adapts to the window, a simple and smooth UX, a dark and a
  light theme, settings, and a logo with an icon.
- **Two games to test the engine**: one that plays like the official Rocket League, and a 2D one in the style of
  Hollow Knight. Names, art and sound are our own.
- **Existing libraries** for physics, 3D sound and similar things. Nothing big from scratch.

## Done

- **Wickling**, the 2D action game: six rooms, run, jump, wall jump, dash, strikes with a bounce, wax that mends or
  becomes a flare, four kinds of creatures, a queen at the end, lanterns that save, four saved games, options with keys to
  change, music and sounds. 284 FPS at 1920x1080 in release, 144 MB. Start it with
  `./scripts/run.sh wickling --preset release`. A test searches a way through every room, and a simple player in a
  test wins against the queen. Gamepads are tested without a real one, and nobody has listened to the sounds yet.
- **CarBall** (milestone 10): matches from 1v1 to 3v3 with bots of three skills, a split screen, practice, boost, flips,
  flying, demolitions, overtime, ball camera, menus and settings, keyboard, mouse and gamepads. The physics follow the
  measured values of the original. 119 FPS at 1920x1080 on Medium with 6 cars, 126 MB. Start it with
  `./scripts/run.sh carball --preset release`. Gamepads are tested without a real one.
- **UI of games** (milestone 9 is complete): a canvas with the same size in every window, menus for keyboard, gamepad and
  mouse, and parts of the screen for several players.
- **Particles** (part of milestone 9): one component for fire, smoke, sparks, trails and snow, in 3D and 2D. Effects that
  happen once remove themselves. They fly in the editor while you change them. The Sandbox demo `particles` shows it.
- **Sound** (part of milestone 9): short sounds with one line, motors and music as components, 3D with several listeners,
  groups with volume and pause, .wav .ogg .mp3 .flac, changes while the game runs. The editor plays files and places
  them. 64 sounds in 3D need 0.4 ms per frame, on their own thread. The Sandbox demo `sounds` shows it.
- **Physics** (part of milestone 8): Jolt in 3D and Box2D in 2D, used through components: colliders, rigid bodies, triggers,
  contacts, groups, rays. Smooth motion between two steps. Colliders from Blender by name. 1000 falling boxes need
  0.4 ms per step. The Sandbox demos `bricks` and `bricks-1000` show it.
- **Milestone 7, editor** (`m7-done`): scene tree, view with arrows, inspector, assets, log, undo, play and stop, 2D view,
  settings, dark and light theme, logo and icon, work that survives a crash. It is tested like a person would use it.
  With 10,000 entities it needs 3.8 ms of the processor per frame. A code review found nine bugs, all fixed with a test.
- **Milestones 5 and 6, scenes and assets** (`m6-done`): entities with components, hierarchy, prefabs, scene files in YAML,
  a renderer for whole scenes in 3D and 2D. Images, skies, fonts, materials and .glb models load in the background and
  again when they change. One command exports from Blender, and custom properties become components.
  10,000 moving entities need 4.4 ms per frame.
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
