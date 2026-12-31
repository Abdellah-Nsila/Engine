// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Platform/GLFW/GlfwGamepads.h"

#include "Engine/Core/Events/GamepadEvent.h"
#include "Engine/Core/Log.h"

#include <GLFW/glfw3.h>

namespace Engine
{

	static_assert(GamepadSnapshot::ButtonCount == GLFW_GAMEPAD_BUTTON_LAST + 1);
	static_assert(GamepadSnapshot::AxisCount == GLFW_GAMEPAD_AXIS_LAST + 1);
	static_assert(static_cast<int>(GamepadButton::Left) == GLFW_GAMEPAD_BUTTON_DPAD_LEFT);
	static_assert(static_cast<int>(GamepadAxis::RightTrigger) == GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER);

	static GamepadSnapshot ReadSnapshot(int joystick)
	{
		GamepadSnapshot snapshot;
		GLFWgamepadstate state;
		if (!glfwGetGamepadState(joystick, &state))
			return snapshot;

		snapshot.IsConnected = true;
		if (const char* name = glfwGetGamepadName(joystick))
			snapshot.Name = name;
		for (size_t i = 0; i < GamepadSnapshot::ButtonCount; i++)
			snapshot.Buttons[i] = state.buttons[i] == GLFW_PRESS;
		std::ranges::copy(state.axes, snapshot.Axes.begin());

		// GLFW uses down as positive for sticks, and -1 to 1 for triggers.
		snapshot.Axes[GLFW_GAMEPAD_AXIS_LEFT_Y] *= -1.0f;
		snapshot.Axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] *= -1.0f;
		for (int trigger : { GLFW_GAMEPAD_AXIS_LEFT_TRIGGER, GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER })
			snapshot.Axes[static_cast<size_t>(trigger)] = state.axes[trigger] * 0.5f + 0.5f;
		return snapshot;
	}

	void GlfwGamepads::Read(InputState& input, const Window::EventCallback& sendEvent)
	{
		for (int slot = 0; slot < InputState::MaxGamepads; slot++)
		{
			int& joystick = m_Joysticks[static_cast<size_t>(slot)];
			if (joystick != Empty && !glfwJoystickIsGamepad(joystick))
			{
				ENGINE_CORE_INFO("Gamepad {} disconnected: {}", slot, input.GetGamepadName(slot));
				joystick = Empty;
				input.SetGamepad(slot, {});
				GamepadDisconnectedEvent event(slot);
				sendEvent(event);
			}
		}

		for (int joystick = GLFW_JOYSTICK_1; joystick <= GLFW_JOYSTICK_LAST; joystick++)
		{
			if (!glfwJoystickIsGamepad(joystick))
				continue;

			auto slot = std::ranges::find(m_Joysticks, joystick);
			const bool isNew = slot == m_Joysticks.end();
			if (isNew)
				slot = std::ranges::find(m_Joysticks, Empty);
			if (slot == m_Joysticks.end())
				continue;

			*slot = joystick;
			const int gamepad = static_cast<int>(slot - m_Joysticks.begin());
			input.SetGamepad(gamepad, ReadSnapshot(joystick));
			if (isNew)
			{
				ENGINE_CORE_INFO("Gamepad {} connected: {}", gamepad, input.GetGamepadName(gamepad));
				GamepadConnectedEvent event(gamepad);
				sendEvent(event);
			}
		}
	}

}
