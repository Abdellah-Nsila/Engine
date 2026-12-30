# Guide

First steps with the engine. Build it first: see [README.md](README.md).

## 1. Open a window

An application needs one file. Create `MyGame/src/Main.cpp`:

```cpp
#include <Engine.h>
#include <Engine/Core/EntryPoint.h>

using namespace Engine;

class GameLayer : public Layer
{
	public:
		void OnAttach() override { ENGINE_INFO("The game starts"); }

		void OnUpdate(Timestep timestep) override
		{
			if (Input::IsKeyDown(Key::D))
				m_Position += 5.0f * timestep; // 5 meters per second, at any frame rate

			if (Input::IsKeyPressed(Key::Escape))
				Application::Get().Close();
		}

	private:
		float m_Position = 0.0f;
};

Scope<Application> Engine::CreateApplication(const CommandLine& arguments)
{
	ApplicationSpecification specification;
	specification.Name = "My Game";
	specification.Arguments = arguments;

	auto application = CreateScope<Application>(specification);
	application->PushLayer<GameLayer>();
	return application;
}
```

Add `MyGame/CMakeLists.txt`:

```cmake
engine_add_app(MyGame src/Main.cpp)
```

Add the folder to the main `CMakeLists.txt`, next to the Sandbox:

```cmake
add_subdirectory(MyGame)
```

Build and run it:

```bash
cmake --build --preset debug --target MyGame
./build/debug/bin/MyGame
```

## 2. Draw something and move it

Replace the layer with this one. The keys A and D move the square:

```cpp
class GameLayer : public Layer
{
	public:
		void OnUpdate(Timestep timestep) override
		{
			const float direction = float(Input::IsKeyDown(Key::D)) - float(Input::IsKeyDown(Key::A));
			m_Position.x += direction * 5.0f * timestep; // 5 meters per second, at any frame rate

			m_Renderer.Begin(m_Camera, { .ClearColor = Color::Hex(0x203040) });
			m_Renderer.DrawRectangle({ .Position = m_Position }, { .Color = Color::Hex(0xF0A030), .CornerRadius = 0.2f });
			m_Renderer.DrawText(
				*Renderer::GetDefaultFont(), "Press A and D", { 0.0f, 3.0f }, { .Alignment = TextAlignment::Center });
			m_Renderer.End();
		}

	private:
		Renderer2D m_Renderer;
		Camera2D m_Camera; // Shows 10 meters from bottom to top
		glm::vec2 m_Position = { 0.0f, 0.0f };
};
```

Images, animations and more shapes: [2D renderer](docs/features/renderer2d.md).

## 3. The same in 3D

`Renderer3D` works like `Renderer2D`: `Begin` with a camera, then `DrawMesh`, then `End`. You get a
sky, a sun and shadows without any setup. The [3D renderer](docs/features/renderer3d.md) page has a
complete layer to copy.

## 4. A scene

For everything larger than a test, put your things into a scene. It remembers positions, draws
everything, and can be saved to a file. Copy the example from the [scenes](docs/features/scenes.md) page and run it.

Or build it with the mouse in the [editor](docs/EDITOR.md):

```bash
./scripts/run.sh editor --preset release
```

## 5. A model from Blender

```bash
export BLENDER_PATH=/path/to/blender
./scripts/export.sh art/mygame/Car.blend
```

Then load the result, `assets/mygame/Car.glb`, and put it into your scene:

```cpp
const Ref<Scene> car = AssetManager::Load<Scene>("mygame/Car.glb");
Entity entity = m_Scene.Instantiate(*car);
```

The rules for models are in [Blender](docs/BLENDER.md).

## 6. A sound

Put a `.wav` or `.ogg` file into `assets/mygame/`. Then one line plays it:

```cpp
Audio::Play("mygame/Jump.wav");
```

Motors, music and sounds that come from a place are on the page about [sound](docs/features/sound.md).

## Next steps

- [Application and layers](docs/features/application.md)
- [Input](docs/features/input.md)
- [2D renderer](docs/features/renderer2d.md) and [3D renderer](docs/features/renderer3d.md)
- The [editor](docs/EDITOR.md)
- [Scenes](docs/features/scenes.md), [assets](docs/features/assets.md) and [Blender](docs/BLENDER.md)
- [Physics](docs/features/physics.md), [sound](docs/features/sound.md) and [particles](docs/features/particles.md)
- [Graphics interface](docs/features/graphics.md) and [shaders](docs/features/shaders.md)
- [Finding problems](docs/features/debugging.md)
