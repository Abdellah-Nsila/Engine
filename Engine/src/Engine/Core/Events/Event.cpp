// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/GamepadEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/Events/MouseEvent.h"

namespace Engine
{

	std::string WindowResizeEvent::ToString() const
	{
		return std::format("{}: {}x{}", GetName(), m_Width, m_Height);
	}

	std::string KeyPressedEvent::ToString() const
	{
		return std::format("{}: {}{}", GetName(), static_cast<int>(m_Key), m_IsRepeat ? " (repeat)" : "");
	}

	std::string KeyReleasedEvent::ToString() const
	{
		return std::format("{}: {}", GetName(), static_cast<int>(m_Key));
	}

	std::string KeyTypedEvent::ToString() const
	{
		return std::format("{}: U+{:04X}", GetName(), m_Codepoint);
	}

	std::string MouseMovedEvent::ToString() const
	{
		return std::format("{}: {}, {}", GetName(), m_X, m_Y);
	}

	std::string MouseScrolledEvent::ToString() const
	{
		return std::format("{}: {}, {}", GetName(), m_XOffset, m_YOffset);
	}

	std::string MouseButtonPressedEvent::ToString() const
	{
		return std::format("{}: {}", GetName(), static_cast<int>(m_Button));
	}

	std::string MouseButtonReleasedEvent::ToString() const
	{
		return std::format("{}: {}", GetName(), static_cast<int>(m_Button));
	}

	std::string GamepadEvent::ToString() const
	{
		return std::format("{}: {}", GetName(), m_Gamepad);
	}

}
