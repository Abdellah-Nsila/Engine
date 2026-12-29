# Context

Working notes, so work can continue after any interruption.
Status and history are in [PROGRESS.md](PROGRESS.md).

## Where we are

- Branch: `feat/m0-foundation`

## How to continue

```bash
git status && git log --oneline -5
cmake --preset debug && cmake --build --preset debug -j4 && ctest --preset debug
```

Then follow "Now" in PROGRESS.md.

## Things learned

- The shell is zsh. Write `${var}:x`, not `$var:x`, because zsh reads `:x` as a modifier.
- GLFW's null platform plus EGL gives an OpenGL 4.6 context with no window (Mesa surfaceless).
- Dear ImGui 1.93 changed `ImDrawList`: `AddLine` no longer adds half a pixel, and closed shapes draw their border inside.
- Glad is version 1 (0.1.36), so the loader function is `gladLoadGLLoader`.
