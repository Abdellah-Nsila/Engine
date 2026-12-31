# Dependencies

Every library is a Git submodule in `Engine/vendor/`, pinned to a release tag.
We never edit third-party code.

| Library | Version | License | Why we use it |
|---|---|---|---|
| [GLFW](https://github.com/glfw/glfw) | 3.5.1 | zlib | Windows, keyboard, mouse, gamepads. Works on X11 and Wayland, and can run with no window for tests |
| [Glad](https://github.com/Dav1dde/glad) | 0.1.36, generated for GL 4.6 core | MIT, public domain output | Loads the OpenGL functions. The generated files are stored in this repo |
| [GLM](https://github.com/g-truc/glm) | 1.0.3 | MIT | Vector and matrix math with the same names as GLSL |
| [spdlog](https://github.com/gabime/spdlog) | 1.17.0 | MIT | Fast logging |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.1-docking | MIT | Editor and debug windows |
| [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) | 1.10 | MIT | Arrows and rings that move things in the editor |
| [EnTT](https://github.com/skypjack/entt) | 4.0.0 | MIT | Stores entities and components in compact arrays. Only headers |
| [Jolt Physics](https://github.com/jrouwe/JoltPhysics) | 5.7.0 | MIT | 3D physics. Fast, stable, and used in large games |
| [Box2D](https://github.com/erincatto/box2d) | 3.2.0 | MIT | 2D physics |
| [miniaudio](https://github.com/mackron/miniaudio) | 0.11.26 | MIT-0 or public domain | Sound: devices, mixing, 3D, and reading .wav, .mp3 and .flac. One file. With `stb_vorbis` (in its repo, same licenses) for .ogg |
| [yaml-cpp](https://github.com/jbeder/yaml-cpp) | 0.9.0 | MIT | Reads and writes scene files that people can read and compare |
| [fastgltf](https://github.com/spnda/fastgltf) | 1.0.3 | MIT | Reads the .glb files that Blender exports. Small, fast, and does not use exceptions |
| [simdjson](https://github.com/simdjson/simdjson) | 5.3.0 | Apache 2.0 or MIT | fastgltf needs it to read JSON |
| [simdutf](https://github.com/simdutf/simdutf) | 9.3.3 | Apache 2.0 or MIT | fastgltf needs it to decode text |
| [stb](https://github.com/nothings/stb) | commit `2186693` (2026-12-11) | MIT or public domain | Reads and writes image files, and draws the letters of fonts. It has no releases, so we pin a commit |
| [Tracy](https://github.com/wolfpld/tracy) | 0.15.1 | BSD 3-clause | Profiler. Only in the `release` preset |
| [doctest](https://github.com/doctest/doctest) | 2.5.3 | MIT | Tests. Compiles faster than the alternatives |

simdjson and simdutf are not submodules. fastgltf downloads these exact versions when you configure a preset for
the first time, and checks their hashes.

## Updating a library

```bash
cd Engine/vendor/GLFW
git fetch --depth 1 origin tag 3.5.1
git checkout 3.5.1
cd -
git add Engine/vendor/GLFW
```

Then update the table above, build every preset and run the tests.
Always use a release tag, never the newest commit of a branch.

## System libraries

OpenGL, EGL, X11, Wayland and xkbcommon come from the Linux distribution.
GLFW loads them when the program starts.
