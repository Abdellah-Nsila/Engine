// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/InputState.h"
#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/Events/MouseEvent.h"

#include <glm/geometric.hpp>

namespace Engine
{

	void InputState::OnEvent(const Event& event, bool isForUI)
	{
		switch (event.GetEventType())
		{
			case EventType::KeyPressed:
			{
				// A repeat is not a new press. It would look like one if the first press went to the UI.
				const auto& pressed = static_cast<const KeyPressedEvent&>(event);
				if (!isForUI && !pressed.IsRepeat())
					m_Keys.Set(Index(pressed.GetKey()), true);
				break;
			}
			case EventType::KeyReleased:
				m_Keys.Set(Index(static_cast<const KeyReleasedEvent&>(event).GetKey()), false);
				break;
			case EventType::MouseButtonPressed:
				if (!isForUI)
					m_Mouse.Set(Index(static_cast<const MouseButtonPressedEvent&>(event).GetMouseButton()), true);
				break;
			case EventType::MouseButtonReleased:
				m_Mouse.Set(Index(static_cast<const MouseButtonReleasedEvent&>(event).GetMouseButton()), false);
				break;
			case EventType::MouseMoved:
			{
				const auto& moved = static_cast<const MouseMovedEvent&>(event);
				const glm::vec2 position(moved.GetX(), moved.GetY());
				// The first position is not a movement. Without this check the camera would jump.
				if (m_HasMousePosition && !isForUI)
				{
					for (Motion& motion : m_Motion)
						motion.Delta += position - m_MousePosition;
				}
				m_MousePosition = position;
				m_HasMousePosition = true;
				break;
			}
			case EventType::MouseScrolled:
			{
				if (isForUI)
					break;
				const auto& scrolled = static_cast<const MouseScrolledEvent&>(event);
				for (Motion& motion : m_Motion)
					motion.Scroll += glm::vec2(scrolled.GetXOffset(), scrolled.GetYOffset());
				break;
			}
			case EventType::WindowLostFocus: ReleaseAll(); break;
			default: break;
		}
	}

	void InputState::SetGamepad(int gamepad, const GamepadSnapshot& snapshot)
	{
		if (gamepad < 0 || gamepad >= MaxGamepads)
			return;

		Gamepad& state = m_Gamepads[static_cast<size_t>(gamepad)];
		if (!snapshot.IsConnected)
		{
			// Release the buttons, so nothing stays stuck after the cable is pulled out.
			state.Buttons.ReleaseAll();
			state.Axes = {};
			state.IsConnected = false;
			return;
		}

		if (!state.IsConnected)
			state.Name = snapshot.Name;
		state.IsConnected = true;
		for (size_t i = 0; i < GamepadSnapshot::ButtonCount; i++)
			state.Buttons.Set(i, snapshot.Buttons[i]);

		state.Axes = snapshot.Axes;
		for (size_t x : { Index(GamepadAxis::LeftX), Index(GamepadAxis::RightX) })
		{
			const glm::vec2 stick = ApplyDeadzone({ snapshot.Axes[x], snapshot.Axes[x + 1] });
			state.Axes[x] = stick.x;
			state.Axes[x + 1] = stick.y;
		}
	}

	void InputState::ReleaseAll()
	{
		m_Keys.ReleaseAll();
		m_Mouse.ReleaseAll();
		m_HasMousePosition = false;
	}

	void InputState::EndPhase()
	{
		m_Keys.ForgetChanges(m_Phase);
		m_Mouse.ForgetChanges(m_Phase);
		m_Motion[Index(m_Phase)] = {};
		for (Gamepad& gamepad : m_Gamepads)
			gamepad.Buttons.ForgetChanges(m_Phase);
	}

	const InputState::Gamepad& InputState::GetGamepad(int gamepad) const
	{
		static const Gamepad s_Disconnected;
		if (gamepad < 0 || gamepad >= MaxGamepads)
			return s_Disconnected;
		return m_Gamepads[static_cast<size_t>(gamepad)];
	}

	bool InputState::IsGamepadConnected(int gamepad) const
	{
		return GetGamepad(gamepad).IsConnected;
	}

	const std::string& InputState::GetGamepadName(int gamepad) const
	{
		return GetGamepad(gamepad).Name;
	}

	bool InputState::IsGamepadButtonDown(int gamepad, GamepadButton button) const
	{
		return GetGamepad(gamepad).Buttons.IsDown(Index(button));
	}

	bool InputState::IsGamepadButtonPressed(int gamepad, GamepadButton button) const
	{
		return GetGamepad(gamepad).Buttons.IsPressed(Index(button), m_Phase);
	}

	bool InputState::IsGamepadButtonReleased(int gamepad, GamepadButton button) const
	{
		return GetGamepad(gamepad).Buttons.IsReleased(Index(button), m_Phase);
	}

	float InputState::GetGamepadAxis(int gamepad, GamepadAxis axis) const
	{
		return GetGamepad(gamepad).Axes[Index(axis)];
	}

	glm::vec2 InputState::ApplyDeadzone(glm::vec2 stick, float inner, float outer)
	{
		const float length = glm::length(stick);
		if (length <= inner)
			return { 0.0f, 0.0f };

		const float scaled = std::min((length - inner) / (outer - inner), 1.0f);
		return stick / length * scaled;
	}

}
