# Application and layers

`Application` owns the window and the main loop. Your code goes into layers: one for the
game world, one for the menu, and so on.

| Function of a layer | When it runs | Use it for |
|---|---|---|
| `OnAttach`, `OnDetach` | Once at the start and once at the end | Loading and freeing things |
| `OnFixedUpdate(step)` | 120 times per second, at any frame rate | Physics and gameplay forces |
| `OnUpdate(timestep)` | Once per frame | Cameras and drawing |
| `OnImGuiRender()` | Once per frame | Debug windows with Dear ImGui |
| `OnEvent(event)` | When something happens | Resizing, typing, menus |

Layers update from bottom to top and receive events from top to bottom. Overlays always
stay above normal layers:

```cpp
application->PushLayer<GameLayer>();
application->PushOverlay<MenuLayer>();
```

A layer can call `Application::Get().PushLayer`, `PushOverlay` and `PopLayer` at any time.
The change happens at the start of the next frame.

## Events

```cpp
void OnEvent(Event& event) override
{
	EventDispatcher dispatcher(event);
	dispatcher.Dispatch<WindowResizeEvent>(
		[](WindowResizeEvent& e)
		{
			ENGINE_INFO("{}x{} pixels", e.GetWidth(), e.GetHeight());
			return false; // true stops the event here
		});
}
```

## Smooth motion

Physics runs at its own rate, so a frame usually falls between two physics steps.
`Application::Get().GetInterpolation()` says how far, from 0 to 1. Keep the last two
positions and draw the blend:

```cpp
glm::vec3 drawn = glm::mix(previousPosition, currentPosition, Application::Get().GetInterpolation());
```

## Arguments

Every application understands these, which makes automatic tests possible:

| Argument | Effect |
|---|---|
| `--help` | Show all arguments, also the ones of the program itself |
| `--frames N` | Close after N frames. Each frame counts as 1/60 of a second |
| `--screenshot file.png` | Save the last frame |
| `--headless` | Do not show a window |
| `--size 1920x1080` | Set the window size |
| `--no-vsync` | Do not wait for the monitor |
| `--overlay` | Show the debug overlay |
| `--stats` | Print the speed at the end |
| `--graphics-debug` | Report wrong use of the graphics driver. Always on in debug builds |

## Limits

- One window per application.
- After a stall longer than 8 fixed steps the game slows down instead of catching up.
