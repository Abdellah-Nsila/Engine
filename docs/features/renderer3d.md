# 3D renderer

![The lighting demo of the Sandbox](../images/lighting.jpg)

Draws meshes with physically based materials, sunlight with shadows, a sky, lamps and glow.

## Example

```cpp
class GameLayer : public Layer
{
	public:
		void OnAttach() override
		{
			m_Ground = CreateRef<Mesh>(CreatePlane({ 20.0f, 20.0f }));
			m_Ball = CreateRef<Mesh>(CreateSphere(1.0f));
			m_Gold = CreateRef<Material>(
				Material{ .BaseColor = Color::Hex(0xFFC860), .Metallic = 1.0f, .Roughness = 0.2f });
			m_Camera.Position = { 0.0f, 3.0f, 8.0f };
			m_Camera.LookAt({ 0.0f, 1.0f, 0.0f });
		}

		void OnUpdate(Timestep) override
		{
			m_Renderer.Begin(m_Camera);
			m_Renderer.DrawMesh(m_Ground, glm::mat4(1.0f));
			m_Renderer.DrawMesh(
				m_Ball, glm::translate(glm::mat4(1.0f), { 0.0f, 1.0f, 0.0f }), { .Material = m_Gold });
			m_Renderer.AddLight(PointLight{ .Position = { 2.0f, 1.0f, 2.0f }, .Color = { 1.0f, 0.3f, 0.1f } });
			m_Renderer.End();
		}

	private:
		Renderer3D m_Renderer;
		Camera m_Camera;
		Ref<Mesh> m_Ground;
		Ref<Mesh> m_Ball;
		Ref<Material> m_Gold;
};
```

This needs `#include <glm/gtc/matrix_transform.hpp>`. Units are meters, and +Y is up.

## What you can change

| Where | What |
|---|---|
| `Material` | Color, metal, roughness, images, bumps, glow, clear paint, transparency |
| `View3D`, for `Begin` | Target, sun, sky, exposure, bloom, tone mapping |
| `renderer.Settings` | Quality: `RenderSettings::Low()`, `Medium()` or `High()`, and every single value |

- **Light**: a sun with intensity 1 makes a white surface that faces it exactly white. A lamp with
  intensity 1 does that at a distance of 1 meter. The sun starts at 1.2.
- **Sky**: calculated from the direction of the sun, with haze and clouds. For a photo in the `.hdr`
  format, use `view.Environment = Environment::Load(path)`. Keep it; do not load it every frame.
- **Shapes**: `CreateBox`, `CreatePlane`, `CreateSphere`, `CreateCylinder`, `CreateCone`, `CreateCapsule`.
- **Lines** for finding problems: fill a `DebugLines` and call `renderer.DrawLines(lines)`.
- Draw menus on top with `Renderer2D` after `End`.

## Speed

Time of the graphics card for one image, on an Intel Iris Xe at 1920x1080, in `release`:

| Scene | Low | Medium | High |
|---|---|---|---|
| Sandbox `lighting`, by day | 4.1 ms | 7.1 ms | 6.9 ms |
| Sandbox `night`, 50 lights | 4.8 ms | 9.2 ms | 9.6 ms |

The processor needs about 1 ms for these scenes, and 2.6 ms for 10,000 moving objects. Measure it with
`./scripts/run.sh sandbox --preset release -- --headless --size 1920x1080 --frames 300 --stats --demo night --quality low`.

- The same mesh with the same material is one draw call, however often you draw it.
- A small `Range` makes lamps cheap. Hundreds are fine if few of them overlap.
- Changing the direction of the sun redraws the sky, which costs about 9 ms in that frame.

## Limits

- Only the sun throws shadows. Lamps shine through walls.
- Reflections show the sky, not other objects.
- `Environment::Load` waits until the photo is loaded. During play, use `AssetManager::Get<Environment>`.
- Transparent things are sorted by their center. Large ones that cross each other can look wrong.
