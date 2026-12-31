// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Input.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/InputState.h"
#include "Engine/Core/Window.h"

namespace Engine
{

	static const InputState& State()
	{
		return Application::Get().GetInputState();
	}

	bool Input::IsKeyDown(Key key)
	{
		return State().IsKeyDown(key);
	}

	bool Input::IsKeyPressed(Key key)
	{
		return State().IsKeyPressed(key);
	}

	bool Input::IsKeyReleased(Key key)
	{
		return State().IsKeyReleased(key);
	}

	bool Input::IsMouseButtonDown(MouseButton button)
	{
		return State().IsMouseButtonDown(button);
	}

	bool Input::IsMouseButtonPressed(MouseButton button)
	{
		return State().IsMouseButtonPressed(button);
	}

	bool Input::IsMouseButtonReleased(MouseButton button)
	{
		return State().IsMouseButtonReleased(button);
	}

	glm::vec2 Input::GetMousePosition()
	{
		return State().GetMousePosition();
	}

	glm::vec2 Input::GetMouseDelta()
	{
		return State().GetMouseDelta();
	}

	glm::vec2 Input::GetMouseScroll()
	{
		return State().GetMouseScroll();
	}

	void Input::SetCursorMode(CursorMode mode)
	{
		Application::Get().GetWindow().SetCursorMode(mode);
	}

	bool Input::IsGamepadConnected(int gamepad)
	{
		return State().IsGamepadConnected(gamepad);
	}

	const std::string& Input::GetGamepadName(int gamepad)
	{
		return State().GetGamepadName(gamepad);
	}

	bool Input::IsGamepadButtonDown(int gamepad, GamepadButton button)
	{
		return State().IsGamepadButtonDown(gamepad, button);
	}

	bool Input::IsGamepadButtonPressed(int gamepad, GamepadButton button)
	{
		return State().IsGamepadButtonPressed(gamepad, button);
	}

	bool Input::IsGamepadButtonReleased(int gamepad, GamepadButton button)
	{
		return State().IsGamepadButtonReleased(gamepad, button);
	}

	float Input::GetGamepadAxis(int gamepad, GamepadAxis axis)
	{
		return State().GetGamepadAxis(gamepad, axis);
	}

}
