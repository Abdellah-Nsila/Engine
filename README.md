# Engine

A C++20 game engine for 3D and 2D games, inspired by [TheCherno's Hazel](https://github.com/TheCherno/Hazel).
It runs on Linux with OpenGL 4.6.

The first game built with it is **CarBall**, an arcade car-and-ball game.

> The engine is under construction. [PROGRESS.md](PROGRESS.md) shows what works today and what comes next.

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
./scripts/run.sh sandbox
./scripts/run.sh sandbox --preset release
```

The script builds the app first if needed.

## Project layout

| Folder | Content |
|---|---|
| `Engine/` | The engine library and its third-party code in `Engine/vendor/` |
| `Sandbox/` | Small demos of engine features |
| `Tests/` | Automatic tests |
| `docs/` | How the engine works |
| `scripts/`, `cmake/` | Build and run helpers |

## Documentation

- [Guide](GUIDE.md): your first application
- Features: [application and layers](docs/features/application.md), [input](docs/features/input.md), [finding problems](docs/features/debugging.md)
- [Architecture](docs/ARCHITECTURE.md): structure and decisions
- [Dependencies](docs/DEPENDENCIES.md): libraries, versions and licenses
