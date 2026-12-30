# Context

Working notes, so work can continue after any interruption.
Status and history are in [PROGRESS.md](PROGRESS.md).

## Where we are

- Branch: `feat/m4-renderer-3d`. Next branch: `feat/m5-scenes`.

## How to continue

```bash
git status && git log --oneline -5
cmake --preset debug && cmake --build --preset debug -j4 && ctest --preset debug
```

Then follow "Now" in PROGRESS.md.

## Design of milestone 4

`Renderer3D` works like `Renderer2D`: `Begin(camera, view settings)`, `DrawMesh`, `AddLight`, `End`. `End` does
everything: cull, sort, upload, shadow passes, scene pass, effects, output to the window or an RGBA8 image.

- **Relative to the camera**: all matrices for the GPU have the camera at the origin. Keeps precision in large worlds.
- **Objects**: 64 bytes each (three rows of the transform, one color) in a storage buffer. Every pass has a list of
  object numbers as a per-instance attribute, so one upload serves all passes.
- **Sorting**: pipeline, material, mesh, part. Equal neighbours become one instanced draw call.
- **Vertices**: positions alone (12 bytes, enough for shadows), other attributes packed into 20 bytes.
- **Slots**: textures 0-7, uniform buffer 0 and storage buffers belong to the frame. Textures 8-15 and uniform
  buffer 1 belong to the material.
- **Material**: base color, one image with occlusion (R), roughness (G), metallic (B), normal map, emissive, clearcoat,
  alpha mode. Flags in the uniform buffer choose the features, no shader variants except for alpha masks.
- **Light units**: a sun with intensity 1 makes a white surface that faces it exactly white. A point light with
  intensity 1 does that at a distance of 1 meter.
- **Sky**: calculated from the sun direction, or an HDR image. Turned into a cubemap, then filtered for reflections
  (one mip per roughness) and for diffuse light (small cubemap).
- **Shadows**: 2 to 4 cascades in a depth array, fixed to the shadow pixels so edges do not crawl, soft comparison.
- **Many lights**: the view is divided into a 3D grid on the CPU, and every cell has a list of its lights.
- **After the scene**: bloom, tone mapping to sRGB, FXAA. The scene can have a lower resolution than the window.
- **Own surface shaders** later: a shader file includes the engine files and changes the surface before lighting.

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
- Do not use `fract(sin(x))` for random numbers in shaders. The result depends on the graphics card.
- Glad is version 1 (0.1.36), so the loader function is `gladLoadGLLoader`.
- The GPU has no bindless textures (`GL_ARB_bindless_texture`). It has S3TC, ASTC, anisotropic filtering,
  shader draw parameters and subgroups.
- Third-party types stay out of public headers. `Log.h` uses `std::format`, not spdlog.
