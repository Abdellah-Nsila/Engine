# CLAUDE.md: Engine

A C++ game engine for 3D and 2D games, inspired by TheCherno's Hazel. This file is the source of truth for how to work here. `PROGRESS.md` says where the work stands. Read both before doing anything.

**For everything about the code, read the knowledge graph (section 19) instead of the whole project.**

## 1. Goal

- Make real games in C++ on a solid runtime, with a Hazel-style visual editor on top.
- First target: a **Rocket League style car-ball game**. Later: arena shooter, N64-style platformer with modern graphics, open-world adventure, small 2D games.
- Easy for a new user: a small game should need one `Application`, one scene and a few components.
- Models, materials and animations come from Blender with no manual fixing.
- Fast on a weak laptop. Performance is a feature.
- Linux and OpenGL now. Vulkan, DirectX and Windows must be possible later without rewriting game code.

Use good existing libraries instead of writing physics, audio, model loading or math from scratch. Write the parts that make this an engine: architecture, renderer, scene, assets, editor, gameplay API.

work on a separate branch
the final game assets must be as the real game, same behabire and physics, 
if i terrupt u u must keep the congtext in a ontext.md  so when i said contiue u read the context then continue

### Not now
Vulkan/DirectX/Windows backends, networking, scripting languages, consoles, mobile, ray tracing. Keep the interfaces ready for new backends, but do not write empty backend classes.

## 2. Decisions already made by the owner

| Topic | Decision |
|---|---|
| Build system | Move from Premake to **CMake** |
| Work style | Just build. Short docs after every feature. Do not stop between features |
| First game | Rocket League style game |
| Workflow | C++ first with a solid runtime, plus a Hazel-like editor for visual control |
| Platform | Linux + OpenGL first |

Do not reopen these. Defaults chosen by Claude, which the owner may change:

- C++20, engine built as a **static library** (it is a `SharedLib` today).
- The name and namespace stay `Engine`.
- Scenes are saved as YAML, like Hazel.
- Editor layout and look follow Hazel, dark theme.

## 3. Target machine

Checked on 2026-12-29:

- Intel i5-1135G7 (4 cores, 8 threads), integrated Iris Xe, **7 GB RAM** shared with the GPU
- Ubuntu 26.04.1, GNOME on Wayland, GCC 15.2
- OpenGL **4.6 core**, Mesa 26.0.8
- Blender 5.3.1 in `~/Downloads/blender-5.3.1-linux-x64/`. It runs headless with `--background`

Consequences:

- Build with **at most 4 jobs** (`-j4`), or `-j2` if memory is low. Never use `-j$(nproc)`.
- Never run two heavy builds at once.
- Prefer small textures, compressed formats and instancing.

## 4. Setup

The system packages need the owner's password, so Claude cannot install them alone:

```bash
sudo apt install -y cmake ninja-build ccache mold clang clang-format clang-tidy \
  libgl1-mesa-dev libegl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev \
  libxcursor-dev libxi-dev libxfixes-dev libwayland-dev libxkbcommon-dev \
  wayland-protocols pkg-config
```

If a tool is missing and sudo is unavailable, look for a user-level install (`pipx install cmake ninja`). Never ask for, store or guess the password.

Commands to provide in milestone 0, and keep working from then on:

```bash
git submodule update --init --recursive
cmake --preset debug && cmake --build --preset debug -j4
ctest --preset debug
./scripts/run.sh editor        # or: sandbox, carball
```

Presets: `debug` (asserts, symbols), `asan` (address + undefined sanitizers), `release` (optimized, profiler available), `dist` (no asserts, logs or profiler).

## 5. Dependencies

Git submodules in `Engine/vendor/`, each **pinned to a release tag**. Never track a branch head. Versions below were the latest releases on 2026-12-29.

| Library | Version | Used for |
|---|---|---|
| GLFW | 3.5.1 | Window, input, gamepads |
| Glad | already vendored, GL 4.6 core | OpenGL loader |
| GLM | 1.0.3 | Math |
| spdlog | 1.17.0 | Logging |
| Dear ImGui | tag `v1.93.1-docking` | Editor and debug UI |
| ImGuizmo | 1.10 | Move/rotate/scale gizmos |
| EnTT | 4.0.0 | Entity component system |
| Jolt Physics | 5.7.0 | 3D physics, vehicles, characters |
| Box2D | 3.2.0 | 2D physics |
| fastgltf | 1.0.3 | Loading glTF from Blender |
| stb | pinned commit | Images, fonts |
| meshoptimizer | 1.3 | Mesh optimization and LODs |
| miniaudio | 0.11.26 | Audio, 3D sound |
| yaml-cpp | 0.9.0 | Scenes and settings |
| Tracy | 0.15.1 | Profiler, off in `dist` |
| doctest | 2.5.3 | Tests |
| Recast/Detour | 1.6.0 | AI navigation, only when the shooter needs it |

Rules:

- GLFW and ImGui currently point to the owner's forks, which hold Premake files. With CMake, move to the official repos.
- Add a library only in the milestone that uses it. Before adding: check its license, that it is maintained, and its build cost.
- Record every library, version, license and reason in `docs/DEPENDENCIES.md`.
- Never edit vendor code. If a patch is unavoidable, keep it as a documented patch file.
- For APIs you are not sure about, read the vendored headers and examples. Several of these versions are recent, so do not trust memory.

## 6. Architecture

```
Engine/src/Engine/
  Core/       Application, Layer, Log, Assert, Timestep, Events, Input, UUID
  Renderer/   Public renderer: Renderer, Renderer2D, Material, Mesh, Camera, passes
  RHI/        Thin graphics interface: Device, Buffer, Texture, Shader, Pipeline, Framebuffer
  Scene/      Scene, Entity, Components, serializer, prefabs
  Assets/     AssetManager, importers, handles, cache
  Physics/    3D (Jolt) and 2D (Box2D) behind engine types
  Audio/      Animation/      UI/      Debug/
Engine/src/Platform/
  GLFW/       Window and input (shared by desktop systems)
  OpenGL/     The only place that may call OpenGL
Editor/       The visual editor application
Sandbox/      Small feature demos
Games/CarBall/
Tests/        docs/        assets/        tools/blender/
```

### Rules

1. **Dependencies go one way:** Games and Editor -> Engine -> Platform interfaces. The engine never includes editor code. The runtime builds without the editor.
2. **`gl*` calls only in `Platform/OpenGL/`.** GLFW only in `Platform/GLFW/` and the ImGui integration.
3. **Third-party types stay out of the public API**, except GLM and EnTT internals behind `Entity`. A game must not include Jolt or fastgltf headers.
4. **Choose the backend once**, when the device is created. No virtual calls per vertex, sprite or entity; virtual calls per pass or batch are fine.
5. **Design the graphics interface around modern APIs:** pipeline state objects, explicit render passes, descriptors for resources. This keeps Vulkan possible. Do not copy OpenGL global state into it.
6. **Fixed physics step** (120 Hz for the car game), with interpolated rendering. Gameplay forces run in the fixed step.
7. **Assets are handles** (`AssetHandle` with a UUID), never raw paths inside components.
8. **Scene data is plain components.** Logic goes in systems or `ScriptableEntity`-style C++ classes.
9. **Loading must not freeze the game.** Decode on worker threads, upload to the GPU on the main thread.
10. Add an abstraction only when it has a real user today.

Record important choices in `docs/ARCHITECTURE.md`: what was chosen, why, and what was rejected. A few lines each.

## 7. OpenGL rules

- Request a **4.6 core** context, with a debug context in `debug`. Route GL debug messages to the log; high-severity messages fail tests.
- Use direct state access (`glCreate*`, `glNamed*`). No bind-to-edit code.
- Per-frame data in uniform buffers, per-object data in storage buffers. Avoid many single `glUniform` calls.
- Reduce draw calls: sort by pipeline and material, use instancing, then multi-draw indirect if profiling shows a need.
- sRGB textures for color, linear for normal/roughness data. Light in HDR, then tone map.
- Reverse-Z with a float depth buffer, for large worlds.
- Use the framebuffer size for the viewport, not the window size, because of display scaling.
- Every GL object has one RAII owner and a debug label.

### Rendering plan
Forward+ style renderer with physically based materials, one cascaded sun shadow, image-based lighting, bloom, tone mapping and FXAA. Quality settings Low/Medium/High; **Low must stay playable**. Expensive effects (SSAO, volumetrics, SSR) are optional and off by default.

## 8. Performance budgets

Starting targets on this laptop in `release`. Measure them, then adjust with evidence.

| Item | Target |
|---|---|
| Car game, 1920x1080, Medium | 60 FPS (16.6 ms) |
| CPU per frame | under 6 ms |
| GPU per frame | under 12 ms |
| Draw calls | under 1000 |
| Game memory | under 700 MB |
| Editor memory | under 1 GB |
| Rebuild after one `.cpp` change | under 10 s |

- Measure before optimizing: Tracy for CPU, GL timer queries for GPU. Put before/after numbers in the commit message.
- No heap allocation in per-frame hot paths. Use contiguous data.
- Frustum culling from the first 3D scene. LODs and streaming when the open-world work needs them.
- The debug overlay always shows FPS, CPU ms, GPU ms, draw calls, triangles and memory.
- Laptops throttle when hot: warm up, then compare medians of several runs.

## 9. Blender workflow

- Format: **glTF 2.0 binary (`.glb`)**. It carries PBR materials, skeletons and animations. No FBX.
- 1 Blender unit = 1 meter. glTF and the engine are Y-up; the exporter converts the axes.
- `tools/blender/export.py` runs Blender headless and exports a `.blend` to `assets/`, so export is one command. The editor later gets a "Reimport" action.
- Name conventions, handled on import: `COL_box_*`, `COL_hull_*`, `COL_mesh_*` for collision, `SPAWN_*` for spawn points, `*_LOD1` for detail levels. Hide collision meshes.
- Blender custom properties are exported as glTF `extras` and become component values.
- Test every import feature with a small `.blend` made by script and committed with its `.glb`.
- Missing texture or unsupported feature: log a clear warning and show a pink fallback. Never crash.
- Read Blender's path from `BLENDER_PATH`. Never hard-code the Downloads folder.

## 10. Known problems in the current code

Seen by reading the code. Fix them in milestone 1, with a test where possible:

- `Layer::GetName()` calls itself forever. It must return `m_DebugName`.
- `LayerStack` keeps an iterator into a vector; `PushOverLay` can invalidate it. Store an index.
- `LayerStack` never calls `OnDetach`, and `ImGuiLayer::OnDetach` is empty, so ImGui is never shut down.
- `LinuxWindow` ignores the `glfwInit` result, does not check for a null window, and requests no GL version.
- There is no delta time, so movement would depend on frame rate.
- The viewport is updated by the ImGui layer. This belongs to the application/renderer.
- Asserts are enabled in every configuration, including `Dist`.
- `EntryPoint.h` and `Input` only support Linux by name, though the code is really GLFW. Rename to `Platform/GLFW`.
- The ImGui OpenGL backend is copied into the engine source. Use the official GLFW and OpenGL3 backends.
- `imgui.ini` is ignored but still tracked by Git.

## 11. Roadmap

Work in order. A milestone is done only when its **Done when** line is true and section 12 passes.

| # | Milestone | Done when |
|---|---|---|
| 0 | **Foundation:** CMake, presets, pinned submodules, tests, `.clang-format`, CI, README | Clean clone builds and tests pass; the old Sandbox still runs; Premake files are removed |
| 1 | **Core cleanup:** section 10, timestep, UUID, profiling macros, gamepad input | No sanitizer errors in our code; clean shutdown |
| 2 | **Graphics interface:** buffers, shaders with hot reload, textures, framebuffers, pipelines | Textured cube renders with no GL errors; image test passes |
| 3 | **2D renderer:** batched quads, sprites, sprite sheets, text, 2D camera | 10,000 sprites at 60 FPS |
| 4 | **3D renderer:** meshes, PBR, lights, sun shadow, sky, HDR, debug lines | Lit test scene inside the GPU budget |
| 5 | **Scenes:** EnTT, entities, hierarchy, YAML save/load | Save then load gives the same scene |
| 6 | **Assets and Blender:** asset manager, glTF, export script, async loading | A `.blend` appears in the engine with one command |
| 7 | **Editor v1:** docking, viewport, scene tree, inspector, content browser, gizmos, play/stop, undo | A scene can be built, saved, played and stopped without code |
| 8 | **Physics:** Jolt bodies, colliders, triggers, raycasts, character, vehicle, debug drawing; Box2D | Stable stack of boxes; drivable car in the Sandbox |
| 9 | **Audio, particles, game UI** | 3D engine sound, boost particles, score display |
| 10 | **CarBall game** | See below |
| 11 | **Animation:** skeletons, blending, state machine | Blender character walks, runs and jumps |
| 12 | **Shooter features:** first-person controller, weapons, navigation, enemy AI | Small playable arena |
| 13 | **Platformer features:** follow camera, moving platforms, collectibles | One playable level |
| 14 | **Open world:** streaming, LODs, terrain, vegetation, day/night | Large map within memory budget and no visible stalls |

**CarBall done when:** one arena, car with throttle, steering, drift, jump, double jump, flip, boost and air control; ball physics; goals, score, timer, kickoff reset; boost pads; ball camera; simple AI opponent; local split screen; keyboard and gamepad; menu; 60 FPS on Medium.

Car handling is arcade style: tune it with exposed values in the editor, not realistic tire simulation. "Realistic physics" means stable, believable collisions and motion.

All games use **original names, art, sound and levels**. Copy the genre and feel, not another company's assets or trademarks. Downloaded assets must have a clear license, recorded in `assets/CREDITS.md`.

## 12. After every feature

1. Build `debug` with no new warnings in our code (`-Wall -Wextra -Wpedantic`; vendor warnings are silenced).
2. Add tests and run all of `ctest`.
3. Run the affected app for a few seconds and check the log. For visual work, save a screenshot **and look at it**.
4. Run the tests under `asan` for changes to memory, threads or resource lifetime, and always at the end of a milestone. Leaks inside Mesa may be suppressed; ours may not.
5. For renderer or physics work, compare with the budgets.
6. Fix every bug found **before** starting the next feature. A bug fix comes with a test that failed before it.
7. Update the docs in section 14 and `PROGRESS.md`, then the knowledge graph: `graphify update .` (section 19).
8. Commit.

Testing notes:

- Unit tests cover math, events, layers, serialization, assets and gameplay rules.
- Rendering tests draw offscreen and compare with reference images, with a small tolerance. A windowless EGL 4.6 context works on this machine, so tests need no visible window.
- All apps support `--frames N` and `--screenshot file.png`, so they can be tested automatically.
- Physics tests run a fixed number of steps and check the result within a tolerance.
- Never delete, skip or weaken a test to make it pass. Never claim something works without running it.

## 13. Working without the owner

The owner wants continuous progress, including overnight.

- Do not stop to ask between features or milestones. Pick the sensible default, write it under "Decisions" in `PROGRESS.md`, and go on.
- **Stop asking, not checking.** Section 12 always applies. A smaller finished feature is better than several broken ones.
- Truly blocked (password, missing hardware, paid service)? Write it under "Needs owner" and continue with other work.
- After three failed attempts at one problem, record what was tried and choose a simpler approach or another task.
- Work in small steps, so an interruption loses little. Update `PROGRESS.md` **before** starting a long task and after each commit.

`PROGRESS.md` format:

```
## Now            the current task and the exact next step
## Done           finished features, newest first, with commit
## Known issues   bugs and limits
## Decisions      defaults chosen without the owner
## Needs owner    questions and blocked items
```

**On resume** (new session, usage reset or context summary): read this file, `PROGRESS.md` and `context.md`, check `git status` and `git log -5`, build, run the tests, then continue from "Now". Look up code in the knowledge graph (section 19). Do not read the whole project again. If a tree is half finished, complete or repair it. Do not throw it away without looking.

### Never, even when unattended
- Push, publish, open pull requests or make releases, unless the owner asks.
- Force-push, rewrite shared history or delete branches.
- Touch files outside this repo. Other projects in `~/Desktop/code` and the files in `~/Downloads` are off limits, except for running Blender.
- Use `sudo`, change system settings, or run install scripts piped from the internet.
- Commit secrets, build output, or files over 20 MB.

## 14. Documentation

Short, plain English, for someone new to game engines. Update it in the same commit as the code.

| File | Content |
|---|---|
| `README.md` | What it is, screenshot, features, versions, install, build, run |
| `GUIDE.md` | First steps: make a window, a scene, move an object, import from Blender, make a small game |
| `docs/ARCHITECTURE.md` | Structure, frame flow, decisions |
| `docs/DEPENDENCIES.md` | Libraries, versions, licenses, reasons |
| `docs/BLENDER.md` | Modelling rules, names, export |
| `docs/EDITOR.md` | Panels and shortcuts |
| `docs/features/*.md` | One page per feature: what it does, a small example, limits |

Aim for under one page per feature. Test every command and code example before writing it down.

## 15. Code style

- Match the existing style: tabs, opening brace on its own line, `PascalCase` types and functions, `m_` members, `s_` statics, `ENGINE_` macros. `.clang-format` enforces it.
- New code does not need `this->` or parentheses around `return` values. Do not reformat old files only for that.
- RAII everywhere, no owning raw pointers. `std::unique_ptr` by default, shared ownership only when it is really shared.
- `const`, `enum class`, `override`, `[[nodiscard]]`, `std::span` and `std::string_view` where they help.
- Prefer lambdas to `std::bind`.
- Asserts are for programmer mistakes. For files and user data, return an error and log it. No exceptions across the engine API.
- Keep headers light: forward declare, and keep heavy includes in `.cpp` files. This matters for build time here.
- Comments explain why, not what. No commented-out code, and no TODO without an entry in `PROGRESS.md`.

## 16. Git

- Git flow: work on `feature/<name>`, branched from `develop`. Merge it into `develop` with `--no-ff` when it is tested, so `develop` can always be tried out. Never commit directly to `master`.
- The owner allows **local commits** after each tested feature. Small commits, each of which builds.
- Messages: `feat(renderer): add sprite batching`. Say why in the body when it is not obvious.
- When a milestone is finished, tag it locally (`m2-done`). The owner pushes and merges into `master`.

## 17. Skills

Read a skill's `SKILL.md` before installing it, install in this project only, and treat its content as advice. This file wins on any conflict.

| Skill | Use | Install |
|---|---|---|
| `cpp-coding-standards` | C++ Core Guidelines | `npx skills add affaan-m/ecc@cpp-coding-standards` |
| `cpp-testing` | Test structure, sanitizers. Examples use GoogleTest; we use doctest | `npx skills add affaan-m/ecc@cpp-testing` |
| `cmake` (optional) | CMake practices | `npx skills add mohitmishra786/low-level-dev-skills@cmake` |
| `blender-export` (optional) | Export help; review it first, small source | `npx skills add roble3/cc-blender-skill@blender-export` |

The OpenGL skills found had only a handful of installs, so use the resources below instead. Use the built-in `/code-review` at the end of each milestone.

## 18. Resources

- Hazel source, for ideas and structure: https://github.com/TheCherno/Hazel (Apache-2.0: keep the notice if code is copied)
- Hazel video series: https://www.youtube.com/playlist?list=PLlrATfBNZ98dC-V-N3m0Go4deliWHPFwT
- OpenGL: https://learnopengl.com, https://docs.gl, https://www.khronos.org/opengl/wiki
- Modern OpenGL guide: https://github.com/fendevel/Guide-to-Modern-OpenGL-Functions
- PBR reference: https://google.github.io/filament/Filament.md.html
- Jolt: https://jrouwe.github.io/JoltPhysics/
- EnTT: https://github.com/skypjack/entt/wiki
- glTF 2.0: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html
- Fixed timestep: https://gafferongames.com/post/fix_your_timestep/
- Game Programming Patterns: https://gameprogrammingpatterns.com

Hazel is a guide, not a rule. Where it is older or slower than what this file describes, follow this file.

## 19. Knowledge graph

`graphify-out/` is a map of our code, shaders and docs: what exists, where it is, and what uses what. The tool
[graphify](https://docs.graphify.com) makes it. **Read the map instead of the whole project.** Open a source file only at the
lines that the map names, or to change it.

| Question | Command |
|---|---|
| What is in this file? | `graphify outline Engine/src/Engine/Physics/PhysicsWorld.h` |
| Where is it? | `graphify def SceneBodies` |
| Who calls it, and what does it call? | `graphify callers Commit`, `graphify callees Commit` |
| Which tests cover it? | `graphify tests AssetManager` |
| What does a chapter of the docs say? | `graphify section "Design of the editor"` |
| How do several parts work together? | `graphify query "how are assets loaded" --budget 1500` |
| What are the big parts? | The first 150 lines of `graphify-out/GRAPH_REPORT.md` |

- **After every feature, before the commit: `graphify update .`** It needs 3 seconds, no network and no key.
- The folder is not in Git, because it is generated. If it is missing, the same command makes it.
- `.graphifyignore` lists what stays out: libraries, pictures and models. `.graphifyrc` makes it read shaders.
- Macros hide a few names from it, such as the event classes. If a name is not found, use `grep`.
- It knows names and calls, not reasons. Those are in `context.md` and `docs/ARCHITECTURE.md`.
