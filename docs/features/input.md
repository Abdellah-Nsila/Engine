# Input

```cpp
if (Input::IsKeyPressed(Key::Space))            // once, when the key goes down
	Jump();
if (Input::IsKeyDown(Key::W))                   // as long as the key is held
	Accelerate();

glm::vec2 look = Input::GetMouseDelta();        // movement since the last update
Input::SetCursorMode(CursorMode::Locked);       // hide the mouse and keep it inside
```

`Released` works like `Pressed`, for the moment a key goes up. The mouse has the same
three functions: `IsMouseButtonDown`, `IsMouseButtonPressed`, `IsMouseButtonReleased`.

All of them also work in `OnFixedUpdate`: every press is seen exactly once there, even
when a frame has no fixed update or several.

## Gamepads

Up to four, numbered from 0 to 3. A player keeps their number until the gamepad is removed.

```cpp
if (Input::IsGamepadButtonPressed(0, GamepadButton::A))
	Jump();
float throttle = Input::GetGamepadAxis(0, GamepadAxis::RightTrigger); // 0 to 1
float steering = Input::GetGamepadAxis(0, GamepadAxis::LeftX);        // -1 to 1
```

Buttons are named after an Xbox gamepad. Sticks have a dead zone, and up is positive.
A gamepad that is not connected reads as zero.

## Notes

- Keys are positions on a US keyboard, so `Key::W` is the key above `Key::S` on every
  keyboard layout. For text, handle `KeyTypedEvent`.
- Clicks and typing in Dear ImGui windows do not reach the game.
- When the window loses focus, every key is released.
- Vibration is not supported, because GLFW does not offer it.
