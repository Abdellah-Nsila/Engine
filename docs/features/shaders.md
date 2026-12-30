# Shaders

One file holds all stages of a shader, written in GLSL 4.60:

```glsl
layout(std140, binding = 0) uniform Settings { vec4 u_Color; }; // Both stages see this.

#type vertex
layout(location = 0) in vec2 a_Position;
void main() { gl_Position = vec4(a_Position, 0.0, 1.0); }

#type fragment
layout(location = 0) out vec4 o_Color;
void main() { o_Color = u_Color; }
```

```cpp
Ref<Shader> shader = Renderer::GetShaders().Load("mygame/shaders/Triangle.glsl");
Ref<Shader> soft = Renderer::GetShaders().Load("mygame/shaders/Triangle.glsl", { "SOFT", "SAMPLES 4" });
```

Paths start in the `assets/` folder. The second line adds `#define SOFT` and
`#define SAMPLES 4`, which gives another version of the same shader.

- Do not write a `#version` line. The engine adds it.
- `#include "file.glsl"` looks next to the shader first, then in `assets/`. The file needs
  no include guard.
- `INSTANCE_INDEX` is the number of the instance, including the first instance of the draw call.
- `#include "engine/shaders/Fullscreen.glsl"` is a ready vertex stage for effects that
  cover the whole image. Draw it with `Draw(3)` and no vertex buffer.
- `engine/shaders/Color.glsl` converts between linear and sRGB colors.

## Change them while the program runs

Save a shader in your text editor, and the program uses it within half a second. After a
mistake the log shows the file and the line, and the old version stays active.
The `dist` build does not do this.

## Slots

The engine keeps these numbers free of conflicts. Use the same ones in your shaders:

| Kind | Slots | Content |
|---|---|---|
| Uniform buffer | 0 | Data of the frame or the pass |
| Uniform buffer | 1 | The material |
| Storage buffer | 0 to 3 | Objects, lights and the light grid of the 3D renderer |
| Texture | 0 to 7 | Images of the pass, such as shadows and the sky |
| Texture | 8 to 15 | Images of the material |
