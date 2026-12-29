# Context

Working notes, so work can continue after any interruption.
Status and history are in [PROGRESS.md](PROGRESS.md).

## Where we are

- Branch: `feat/m3-renderer-2d`. Next branch: `feat/m4-renderer-3d`.

## How to continue

```bash
git status && git log --oneline -5
cmake --preset debug && cmake --build --preset debug -j4 && ctest --preset debug
```

Then follow "Now" in PROGRESS.md.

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

# At the end of a milestone: all presets, and the sanitizers with a real window
LSAN_OPTIONS=suppressions=Tests/lsan.supp ./build/asan/bin/Sandbox --frames 60
```

## Things learned

- The shell is zsh. Write `${var}:x`, not `$var:x`, because zsh reads `:x` as a modifier.
- GLFW's null platform plus EGL gives an OpenGL 4.6 context with no window, on the real GPU. Headless and
  windowed runs give identical images. The headless surface has a single buffer, and there Mesa ignores
  `glClearBuffer` and `glClearNamedFramebuffer` for the window. Use `glClear`.
- Mesa also reports shader compile errors through the debug callback. We skip those.
- The GPU lowers its clock when it has little to do, so times of a light scene look too high.
- Dear ImGui 1.93 changed `ImDrawList`: `AddLine` no longer adds half a pixel, and closed shapes draw their border inside.
- `glfwSwapBuffers` of the headless window does not send work to the GPU. `Device::Present` calls `glFlush`,
  or two frames would run together and the frame times would be wrong.
- `dist` and `debug` images can differ by one step of brightness in a few pixels, because of rounding.
- Glad is version 1 (0.1.36), so the loader function is `gladLoadGLLoader`.
- The GPU has no bindless textures (`GL_ARB_bindless_texture`). It has S3TC, ASTC, anisotropic filtering,
  shader draw parameters and subgroups.
- Third-party types stay out of public headers. `Log.h` uses `std::format`, not spdlog.
