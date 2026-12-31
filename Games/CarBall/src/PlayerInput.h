// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Car.h"

#include <Engine/Core/InputState.h>

namespace CarBall
{

	// The keys and buttons of one person. Somebody who plays alone can use the keyboard, the mouse
	// and every gamepad. Two people share the keyboard, or take gamepads.
	class PlayerInput
	{
		public:
			PlayerInput(const Engine::InputState& input, int player, int playerCount)
				: m_Input(input), m_Player(player), m_IsAlone(playerCount == 1)
			{
			}

			[[nodiscard]] CarControls Read() const;
			[[nodiscard]] bool IsCameraPressed() const;
			// Practice: another ball
			[[nodiscard]] bool IsBallPressed() const;
			[[nodiscard]] static bool IsPausePressed(const Engine::InputState& input);

		private:
			[[nodiscard]] bool Uses(int gamepad) const;

			const Engine::InputState& m_Input;
			int m_Player;
			bool m_IsAlone;
	};

}
