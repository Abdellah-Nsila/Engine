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

## Next steps

- [Application and layers](docs/features/application.md)
- [Input](docs/features/input.md)
- [Graphics interface](docs/features/graphics.md) and [shaders](docs/features/shaders.md)
- [Finding problems](docs/features/debugging.md)
