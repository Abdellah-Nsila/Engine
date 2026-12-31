// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/InputState.h"
#include "Engine/Core/Window.h"

#include <array>

namespace Engine
{

	// Gives each connected gamepad a number from 0 to 3 and keeps it until the gamepad
	// is removed, so players do not swap places when another gamepad appears.
	class GlfwGamepads
	{
		public:
			void Read(InputState& input, const Window::EventCallback& sendEvent);

		private:
			static constexpr int Empty = -1;

			std::array<int, InputState::MaxGamepads> m_Joysticks = { Empty, Empty, Empty, Empty };
	};

}
