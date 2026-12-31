// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstdint>

namespace Engine
{

	// Named after an Xbox gamepad. Other gamepads use the button in the same place:
	// A is the cross on a PlayStation gamepad.
	enum class GamepadButton : uint8_t
	{
		A = 0,
		B = 1,
		X = 2,
		Y = 3,
		LeftBumper = 4,
		RightBumper = 5,
		Back = 6,
		Start = 7,
		Guide = 8,
		LeftStick = 9,
		RightStick = 10,
		Up = 11,
		Right = 12,
		Down = 13,
		Left = 14
	};

	// Sticks go from -1 to 1, with up and right positive. Triggers go from 0 to 1.
	enum class GamepadAxis : uint8_t
	{
		LeftX = 0,
		LeftY = 1,
		RightX = 2,
		RightY = 3,
		LeftTrigger = 4,
		RightTrigger = 5
	};

}
