// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Events/Event.h"
#include "Engine/Core/MouseCodes.h"

namespace Engine
{

	class MouseMovedEvent : public Event
	{
		public:
			MouseMovedEvent(float x, float y) : m_X(x), m_Y(y) {}

			[[nodiscard]] float GetX() const { return m_X; }
			[[nodiscard]] float GetY() const { return m_Y; }

			std::string ToString() const override;

			EVENT_CLASS_TYPE(MouseMoved)
			EVENT_CLASS_CATEGORY(EventCategoryMouse | EventCategoryInput)

		private:
			float m_X;
			float m_Y;
	};

	class MouseScrolledEvent : public Event
	{
		public:
			MouseScrolledEvent(float xOffset, float yOffset) : m_XOffset(xOffset), m_YOffset(yOffset) {}

			[[nodiscard]] float GetXOffset() const { return m_XOffset; }
			[[nodiscard]] float GetYOffset() const { return m_YOffset; }

			std::string ToString() const override;

			EVENT_CLASS_TYPE(MouseScrolled)
			EVENT_CLASS_CATEGORY(EventCategoryMouse | EventCategoryInput)

		private:
			float m_XOffset;
			float m_YOffset;
	};

	class MouseButtonEvent : public Event
	{
		public:
			[[nodiscard]] MouseButton GetMouseButton() const { return m_Button; }

			EVENT_CLASS_CATEGORY(EventCategoryMouse | EventCategoryMouseButton | EventCategoryInput)

		protected:
			explicit MouseButtonEvent(MouseButton button) : m_Button(button) {}

			MouseButton m_Button;
	};

	class MouseButtonPressedEvent : public MouseButtonEvent
	{
		public:
			explicit MouseButtonPressedEvent(MouseButton button) : MouseButtonEvent(button) {}

			std::string ToString() const override;

			EVENT_CLASS_TYPE(MouseButtonPressed)
	};

	class MouseButtonReleasedEvent : public MouseButtonEvent
	{
		public:
			explicit MouseButtonReleasedEvent(MouseButton button) : MouseButtonEvent(button) {}

			std::string ToString() const override;

			EVENT_CLASS_TYPE(MouseButtonReleased)
	};

}
