// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"

#include <cstdint>
#include <string>

namespace Engine
{

	enum class EventType : uint8_t
	{
		WindowClose,
		WindowResize,
		WindowFocus,
		WindowLostFocus,
		FilesDropped,
		KeyPressed,
		KeyReleased,
		KeyTyped,
		MouseButtonPressed,
		MouseButtonReleased,
		MouseMoved,
		MouseScrolled,
		GamepadConnected,
		GamepadDisconnected
	};

	// One event can belong to several categories.
	enum EventCategory : uint32_t
	{
		EventCategoryApplication = ENGINE_BIT(0),
		EventCategoryInput = ENGINE_BIT(1),
		EventCategoryKeyboard = ENGINE_BIT(2),
		EventCategoryMouse = ENGINE_BIT(3),
		EventCategoryMouseButton = ENGINE_BIT(4),
		EventCategoryGamepad = ENGINE_BIT(5)
	};

	// clang-format off
#define EVENT_CLASS_TYPE(type) \
	static constexpr EventType GetStaticType() { return EventType::type; } \
	EventType GetEventType() const override { return GetStaticType(); } \
	const char* GetName() const override { return #type; }

#define EVENT_CLASS_CATEGORY(category) \
	uint32_t GetCategoryFlags() const override { return category; }
	// clang-format on

	// Something that happened to the window or to an input device. Layers receive events
	// from top to bottom, until one of them marks the event as handled.
	class Event
	{
		public:
			virtual ~Event() = default;

			virtual EventType GetEventType() const = 0;
			virtual const char* GetName() const = 0;
			virtual uint32_t GetCategoryFlags() const = 0;
			virtual std::string ToString() const { return GetName(); }

			[[nodiscard]] bool IsInCategory(EventCategory category) const { return GetCategoryFlags() & category; }

			[[nodiscard]] bool IsHandled() const { return m_Handled; }
			void SetHandled() { m_Handled = true; }

		private:
			bool m_Handled = false;
	};

	// Calls a function if the event has the type that the function expects:
	//
	//   EventDispatcher dispatcher(event);
	//   dispatcher.Dispatch<KeyPressedEvent>([this](KeyPressedEvent& e) { return OnKeyPressed(e); });
	//
	// The function returns true when no other layer should see the event.
	class EventDispatcher
	{
		public:
			explicit EventDispatcher(Event& event) : m_Event(event) {}

			template <typename T, typename Function>
			bool Dispatch(Function&& function)
			{
				if (m_Event.GetEventType() != T::GetStaticType())
					return false;

				if (function(static_cast<T&>(m_Event)))
					m_Event.SetHandled();
				return true;
			}

		private:
			Event& m_Event;
	};

}
