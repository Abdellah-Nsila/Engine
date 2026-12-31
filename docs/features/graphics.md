# Graphics interface

The layer between the renderers and OpenGL, in `Engine/src/Engine/RHI/`. Most games never
need it, because the renderers draw for them. Use it for your own effects.

| Class | What it is |
|---|---|
| `Device` | The graphics card. It creates everything below |
| `Buffer`, `Texture` | Memory on the card |
| `Shader` | A program, usually loaded with `Renderer::GetShaders().Load(...)` |
| `Pipeline` | A shader plus all settings: vertex layout, depth, blending, culling |
| `Framebuffer` | The images that you draw into |
| `BindGroup` | The textures and buffers that a shader reads |
| `CommandList` | Draws, inside a render pass |

## Example

A triangle in the window:

```cpp
void OnAttach() override
{
	const std::array<glm::vec2, 3> corners = { { { 0.0f, 0.5f }, { -0.5f, -0.5f }, { 0.5f, -0.5f } } };
	Device& device = Device::Get();
	m_Corners = device.CreateBuffer(BufferUsage::Vertex, std::span<const glm::vec2>(corners));

	PipelineDescription pipeline;
	pipeline.Shader = Renderer::GetShaders().Load("mygame/shaders/Triangle.glsl");
	pipeline.VertexBuffers = { { VertexFormat::Float2 } };
	pipeline.DepthTest = false;
	m_Pipeline = device.CreatePipeline(pipeline);
}

void OnUpdate(Timestep) override
{
	CommandList& commands = Device::Get().GetCommandList();
	commands.BeginRenderPass({ .Name = "Triangle", .Color = LoadOperation::Keep });
	commands.SetPipeline(*m_Pipeline);
	commands.SetVertexBuffer(0, { m_Corners });
	commands.SetUniforms(0, glm::vec4(1.0f, 0.5f, 0.0f, 1.0f)); // The color
	commands.Draw(3);
	commands.EndRenderPass();
}
```

[Shaders](shaders.md) shows the shader file. `Sandbox/src/Demos/TexturedCube.cpp` is a
complete example with a texture, depth and an own framebuffer.

## Rules

- **Images start at the top left**, in textures, viewports and `v_UV`. In clip space +Y is up.
- **Depth is reversed**: 1 is close and 0 is far. Use `PerspectiveProjection` and
  `OrthographicProjection`, not the functions of GLM.
- Triangles are visible from the side where their corners go counter-clockwise.
- Colors in shaders are linear light. Use an sRGB format for images that contain colors.
- The window has no depth buffer. Draw 3D scenes into a framebuffer, then show it with
  `Renderer::DrawToWindow`.
- C++ structs for `SetUniforms` must follow the std140 rules: `vec3` and `vec4` start at a
  multiple of 16 bytes.
- For data that changes every frame, use `SetUniforms` or `UploadTransient`. They need no
  new memory and never wait for the GPU.
- Drawing works between `Device::BeginFrame` and `EndFrame`. The application does this around `OnUpdate`.
- Release everything in `OnDetach` or the destructor of your layer.

## Limits

- Only the main thread may use the device.
- 16 textures and 8 buffers of each kind can be bound at the same time.
- No compute shaders yet.
