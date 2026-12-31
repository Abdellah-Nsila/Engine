// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "PlayerInput.h"

#include <algorithm>
#include <cmath>

using namespace Engine;

namespace CarBall
{

	static constexpr int GamepadCount = InputState::MaxGamepads;

	static float GetAxis(bool negative, bool positive)
	{
		return (positive ? 1.0f : 0.0f) - (negative ? 1.0f : 0.0f);
	}

	static float GetStronger(float a, float b)
	{
		return std::abs(b) > std::abs(a) ? b : a;
	}

	bool PlayerInput::Uses(int gamepad) const
	{
		if (!m_Input.IsGamepadConnected(gamepad))
			return false;
		if (m_IsAlone)
			return true;
		// The first of two people has the better half of the keyboard. So the only gamepad is for the other one.
		int number = 0;
		int count = 0;
		for (int i = 0; i < GamepadCount; i++)
		{
			if (!m_Input.IsGamepadConnected(i))
				continue;
			if (i < gamepad)
				number++;
			count++;
		}
		return m_Player == (count == 1 ? 1 : number);
	}

	CarControls PlayerInput::Read() const
	{
		CarControls controls;
		float steer = 0.0f;
		float ahead = 0.0f; // Of the stick. In the air, this lowers the nose.
		const auto readKeys = [&](Key up, Key down, Key left, Key right)
		{
			steer = GetStronger(steer, GetAxis(m_Input.IsKeyDown(left), m_Input.IsKeyDown(right)));
			ahead = GetStronger(ahead, GetAxis(m_Input.IsKeyDown(down), m_Input.IsKeyDown(up)));
			controls.Throttle = ahead;
		};
		if (m_Player == 0)
		{
			readKeys(Key::W, Key::S, Key::A, Key::D);
			controls.Roll = GetAxis(m_Input.IsKeyDown(Key::Q), m_Input.IsKeyDown(Key::E));
			controls.Jump = m_Input.IsKeyDown(Key::Space) || m_Input.IsMouseButtonDown(MouseButton::Right);
			controls.Boost = m_Input.IsKeyDown(Key::LeftShift) || m_Input.IsMouseButtonDown(MouseButton::Left);
			controls.Drift = m_Input.IsKeyDown(Key::LeftControl) || m_Input.IsKeyDown(Key::X);
		}
		if (m_Player == 1 || m_IsAlone)
		{
			readKeys(Key::Up, Key::Down, Key::Left, Key::Right);
			controls.Jump |= m_Input.IsKeyDown(Key::Enter) || m_Input.IsKeyDown(Key::Keypad0);
			controls.Boost |= m_Input.IsKeyDown(Key::RightShift) || m_Input.IsKeyDown(Key::KeypadEnter);
			controls.Drift |= m_Input.IsKeyDown(Key::RightControl) || m_Input.IsKeyDown(Key::Minus);
			controls.Roll =
				GetStronger(controls.Roll, GetAxis(m_Input.IsKeyDown(Key::Comma), m_Input.IsKeyDown(Key::Period)));
		}
		for (int i = 0; i < GamepadCount; i++)
		{
			if (!Uses(i))
				continue;
			steer = GetStronger(steer, m_Input.GetGamepadAxis(i, GamepadAxis::LeftX));
			ahead = GetStronger(ahead, m_Input.GetGamepadAxis(i, GamepadAxis::LeftY));
			controls.Throttle = GetStronger(
				controls.Throttle, m_Input.GetGamepadAxis(i, GamepadAxis::RightTrigger) -
									   m_Input.GetGamepadAxis(i, GamepadAxis::LeftTrigger));
			controls.Jump |= m_Input.IsGamepadButtonDown(i, GamepadButton::A);
			controls.Boost |= m_Input.IsGamepadButtonDown(i, GamepadButton::B);
			controls.Drift |= m_Input.IsGamepadButtonDown(i, GamepadButton::X);
			controls.Roll = GetStronger(
				controls.Roll, GetAxis(
								   m_Input.IsGamepadButtonDown(i, GamepadButton::LeftBumper),
								   m_Input.IsGamepadButtonDown(i, GamepadButton::RightBumper)));
		}
		controls.Steer = steer;
		controls.Pitch = -ahead;
		// Drifting makes no sense in the air, so there the same button turns steering into rolling.
		if (controls.Drift)
			controls.Roll = GetStronger(controls.Roll, steer);
		else
			controls.Yaw = steer;
		return controls;
	}

	bool PlayerInput::IsCameraPressed() const
	{
		bool isPressed = false;
		if (m_Player == 0)
			isPressed = m_Input.IsKeyPressed(Key::C) || m_Input.IsMouseButtonPressed(MouseButton::Middle);
		if (m_Player == 1 || m_IsAlone)
			isPressed |= m_Input.IsKeyPressed(Key::Backspace) || m_Input.IsKeyPressed(Key::KeypadDecimal);
		for (int i = 0; i < GamepadCount; i++)
			isPressed |= Uses(i) && m_Input.IsGamepadButtonPressed(i, GamepadButton::Y);
		return isPressed;
	}

	bool PlayerInput::IsBallPressed() const
	{
		bool isPressed = m_Input.IsKeyPressed(Key::R);
		for (int i = 0; i < GamepadCount; i++)
			isPressed |= Uses(i) && m_Input.IsGamepadButtonPressed(i, GamepadButton::Up);
		return isPressed;
	}

	bool PlayerInput::IsPausePressed(const InputState& input)
	{
		bool isPressed = input.IsKeyPressed(Key::Escape) || input.IsKeyPressed(Key::P);
		for (int i = 0; i < GamepadCount; i++)
			isPressed |= input.IsGamepadButtonPressed(i, GamepadButton::Start);
		return isPressed;
	}

}
