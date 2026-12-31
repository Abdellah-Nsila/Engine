// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/GamepadCodes.h"
#include "Engine/Core/KeyCodes.h"
#include "Engine/Core/MouseCodes.h"

#include <string>

#include <glm/vec2.hpp>

namespace Engine
{

	class InputState;
	enum class CursorMode : uint8_t;

	// Asks about the keyboard, the mouse and the gamepads.
	//
	//   Down:     held right now
	//   Pressed:  went down since the last update, so it is true only once
	//   Released: went up since the last update
	//
	// Every function also works in OnFixedUpdate. Input that the debug UI uses, such as
	// typing in a text field, is hidden from the game.
	class Input
	{
		public:
			[[nodiscard]] static bool IsKeyDown(Key key);
			[[nodiscard]] static bool IsKeyPressed(Key key);
			[[nodiscard]] static bool IsKeyReleased(Key key);

			[[nodiscard]] static bool IsMouseButtonDown(MouseButton button);
			[[nodiscard]] static bool IsMouseButtonPressed(MouseButton button);
			[[nodiscard]] static bool IsMouseButtonReleased(MouseButton button);

			// Measured from the top left corner of the window.
			[[nodiscard]] static glm::vec2 GetMousePosition();
			// The movement and the wheel since the last update.
			[[nodiscard]] static glm::vec2 GetMouseDelta();
			[[nodiscard]] static glm::vec2 GetMouseScroll();

			static void SetCursorMode(CursorMode mode);

			// Gamepads are numbered from 0 to 3. A gamepad that is not there reads as zero.
			[[nodiscard]] static bool IsGamepadConnected(int gamepad);
			[[nodiscard]] static const std::string& GetGamepadName(int gamepad);
			[[nodiscard]] static bool IsGamepadButtonDown(int gamepad, GamepadButton button);
			[[nodiscard]] static bool IsGamepadButtonPressed(int gamepad, GamepadButton button);
			[[nodiscard]] static bool IsGamepadButtonReleased(int gamepad, GamepadButton button);
			[[nodiscard]] static float GetGamepadAxis(int gamepad, GamepadAxis axis);
	};

}
