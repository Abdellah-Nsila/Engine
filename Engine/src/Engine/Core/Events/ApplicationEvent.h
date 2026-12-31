// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Events/Event.h"

#include <string>
#include <utility>
#include <vector>

namespace Engine
{

	// Somebody wants to close the window. A layer that handles the event keeps it open, for
	// example to ask whether changes should be saved.
	class WindowCloseEvent : public Event
	{
		public:
			EVENT_CLASS_TYPE(WindowClose)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	};

	// The size is in pixels, which is what rendering needs. On a scaled display it is
	// larger than the size of the window in desktop units.
	class WindowResizeEvent : public Event
	{
		public:
			WindowResizeEvent(uint32_t width, uint32_t height) : m_Width(width), m_Height(height) {}

			[[nodiscard]] uint32_t GetWidth() const { return m_Width; }
			[[nodiscard]] uint32_t GetHeight() const { return m_Height; }

			std::string ToString() const override;

			EVENT_CLASS_TYPE(WindowResize)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)

		private:
			uint32_t m_Width;
			uint32_t m_Height;
	};

	class WindowFocusEvent : public Event
	{
		public:
			EVENT_CLASS_TYPE(WindowFocus)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	};

	class WindowLostFocusEvent : public Event
	{
		public:
			EVENT_CLASS_TYPE(WindowLostFocus)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	};

	// Files were dragged from another program into the window.
	class FilesDroppedEvent : public Event
	{
		public:
			explicit FilesDroppedEvent(std::vector<std::string> paths) : m_Paths(std::move(paths)) {}

			[[nodiscard]] const std::vector<std::string>& GetPaths() const { return m_Paths; }

			EVENT_CLASS_TYPE(FilesDropped)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)

		private:
			std::vector<std::string> m_Paths;
	};

}
