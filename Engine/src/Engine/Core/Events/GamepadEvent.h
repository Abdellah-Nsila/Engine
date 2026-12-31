// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Events/Event.h"

namespace Engine
{

	class GamepadEvent : public Event
	{
		public:
			// The number to use with the gamepad functions of Input.
			[[nodiscard]] int GetGamepad() const { return m_Gamepad; }

			std::string ToString() const override;

			EVENT_CLASS_CATEGORY(EventCategoryGamepad | EventCategoryInput)

		protected:
			explicit GamepadEvent(int gamepad) : m_Gamepad(gamepad) {}

			int m_Gamepad;
	};

	class GamepadConnectedEvent : public GamepadEvent
	{
		public:
			explicit GamepadConnectedEvent(int gamepad) : GamepadEvent(gamepad) {}

			EVENT_CLASS_TYPE(GamepadConnected)
	};

	class GamepadDisconnectedEvent : public GamepadEvent
	{
		public:
			explicit GamepadDisconnectedEvent(int gamepad) : GamepadEvent(gamepad) {}

			EVENT_CLASS_TYPE(GamepadDisconnected)
	};

}
