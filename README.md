# Engine

[![CI](https://github.com/Abdellah-Nsila/Engine/actions/workflows/ci.yml/badge.svg)](https://github.com/Abdellah-Nsila/Engine/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/Abdellah-Nsila/Engine)](https://github.com/Abdellah-Nsila/Engine/releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

A C++20 game engine for 3D and 2D games, inspired by [TheCherno's Hazel](https://github.com/TheCherno/Hazel).
It runs on Linux with OpenGL 4.6.

Two games are built with it: **[CarBall](Games/CarBall/README.md)**, football with rocket cars, and
**[Wickling](Games/Wickling/README.md)**, a 2D action game in dark caves.

![CarBall](docs/images/carball.gif)

![Wickling](docs/images/wickling.gif)

![The editor](docs/images/editor.jpg)

Ready programs for Linux are on the [releases page](https://github.com/Abdellah-Nsila/Engine/releases). [CHANGELOG.md](CHANGELOG.md) lists what changed.

## Install

Ubuntu packages:

```bash
sudo apt install -y cmake ninja-build ccache mold clang clang-format clang-tidy \
  libgl1-mesa-dev libegl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev \
  libxcursor-dev libxi-dev libxfixes-dev libwayland-dev libxkbcommon-dev \
  wayland-protocols pkg-config
```

You need CMake 3.25 or newer, and a compiler with C++20 (GCC 13+ or Clang 17+).
`ccache` and `mold` are optional. They make rebuilds much faster.

## Build

```bash
git clone <this repository>
cd Engine
git submodule update --init --recursive

cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

| Preset | Use it for |
|---|---|
| `debug` | Daily work: asserts and symbols |
| `asan` | Finding memory errors and undefined behaviour |
| `release` | Measuring performance: optimized, profiler available |
| `dist` | Giving the game to players: no asserts, logs or profiler |

## Run

```bash
./scripts/run.sh carball --preset release
./scripts/run.sh wickling --preset release
./scripts/run.sh editor --preset release
./scripts/run.sh sandbox --preset release
./scripts/run.sh sandbox --preset release --demo night
```

The script builds the app first if needed. In every app, F3 shows the speed.

To give a program to somebody else, copy it with its assets into one folder:

```bash
cmake --preset dist
cmake --build --preset dist
cmake --install build/dist --component Applications --prefix MyFolder
```

## Project layout

| Folder | Content |
|---|---|
| `Engine/` | The engine library and its third-party code in `Engine/vendor/` |
| `Editor/` | The visual editor |
| `Games/` | Games made with the engine. [CarBall](Games/CarBall/README.md) in 3D and [Wickling](Games/Wickling/README.md) in 2D |
| `Sandbox/` | Small demos of engine features |
| `Tests/` | Automatic tests |
| `assets/` | Shaders, images, models and sounds |
| `art/` | The Blender files that the models come from |
| `tools/` | Scripts that make models, pictures and sounds |
| `docs/` | How the engine works |
| `scripts/`, `cmake/` | Build and run helpers |

## Documentation

- [Guide](GUIDE.md): your first application
- [Editor](docs/EDITOR.md): panels, shortcuts and settings
- Features: [application and layers](docs/features/application.md), [input](docs/features/input.md),
  [scenes](docs/features/scenes.md), [assets](docs/features/assets.md), [physics](docs/features/physics.md),
  [sound](docs/features/sound.md), [particles](docs/features/particles.md), [game UI](docs/features/ui.md), [2D renderer](docs/features/renderer2d.md),
  [3D renderer](docs/features/renderer3d.md), [graphics interface](docs/features/graphics.md),
  [shaders](docs/features/shaders.md), [finding problems](docs/features/debugging.md)
- [Blender](docs/BLENDER.md): how to export models
- [Architecture](docs/ARCHITECTURE.md): structure and decisions
- [Dependencies](docs/DEPENDENCIES.md): libraries, versions and licenses

## Contributing and license

Read [CONTRIBUTING.md](CONTRIBUTING.md) before you send a change.

The code and our own pictures, models and sounds are under the [MIT license](LICENSE). Libraries and files made by
others keep their own licenses, see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) and [assets/CREDITS.md](assets/CREDITS.md).
