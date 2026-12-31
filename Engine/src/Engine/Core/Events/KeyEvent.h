// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Events/Event.h"
#include "Engine/Core/KeyCodes.h"

namespace Engine
{

	class KeyEvent : public Event
	{
		public:
			[[nodiscard]] Key GetKey() const { return m_Key; }

			EVENT_CLASS_CATEGORY(EventCategoryKeyboard | EventCategoryInput)

		protected:
			explicit KeyEvent(Key key) : m_Key(key) {}

			Key m_Key;
	};

	class KeyPressedEvent : public KeyEvent
	{
		public:
			explicit KeyPressedEvent(Key key, bool isRepeat = false) : KeyEvent(key), m_IsRepeat(isRepeat) {}

			// True when the key is held and the system sends it again, as when typing.
			[[nodiscard]] bool IsRepeat() const { return m_IsRepeat; }

			std::string ToString() const override;

			EVENT_CLASS_TYPE(KeyPressed)

		private:
			bool m_IsRepeat;
	};

	class KeyReleasedEvent : public KeyEvent
	{
		public:
			explicit KeyReleasedEvent(Key key) : KeyEvent(key) {}

			std::string ToString() const override;

			EVENT_CLASS_TYPE(KeyReleased)
	};

	// A character was typed. Use it for text fields: it follows the keyboard layout.
	class KeyTypedEvent : public Event
	{
		public:
			explicit KeyTypedEvent(uint32_t codepoint) : m_Codepoint(codepoint) {}

			[[nodiscard]] uint32_t GetCodepoint() const { return m_Codepoint; }

			std::string ToString() const override;

			EVENT_CLASS_TYPE(KeyTyped)
			EVENT_CLASS_CATEGORY(EventCategoryKeyboard | EventCategoryInput)

		private:
			uint32_t m_Codepoint;
	};

}
