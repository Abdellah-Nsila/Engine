// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include <doctest/doctest.h>

#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/GamepadEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/Events/MouseEvent.h"

using namespace Engine;

TEST_CASE("Events: dispatcher calls only the handler of the matching type")
{
	KeyPressedEvent event(Key::A);
	EventDispatcher dispatcher(event);

	bool wrongHandlerCalled = false;
	CHECK_FALSE(dispatcher.Dispatch<WindowCloseEvent>([&](WindowCloseEvent&) { return wrongHandlerCalled = true; }));
	CHECK_FALSE(wrongHandlerCalled);
	CHECK_FALSE(event.IsHandled());

	Key received = Key::Space;
	CHECK(dispatcher.Dispatch<KeyPressedEvent>(
		[&](KeyPressedEvent& e)
		{
			received = e.GetKey();
			return true;
		}));
	CHECK(received == Key::A);
	CHECK(event.IsHandled());
}

TEST_CASE("Events: dropped files keep their order")
{
	FilesDroppedEvent event({ "/home/me/b.png", "/home/me/a.glb" });
	CHECK(event.GetEventType() == EventType::FilesDropped);
	REQUIRE(event.GetPaths().size() == 2);
	CHECK(event.GetPaths()[0] == "/home/me/b.png");
}

TEST_CASE("Events: a handled event stays handled")
{
	KeyPressedEvent event(Key::A);
	EventDispatcher dispatcher(event);

	dispatcher.Dispatch<KeyPressedEvent>([](KeyPressedEvent&) { return true; });
	dispatcher.Dispatch<KeyPressedEvent>([](KeyPressedEvent&) { return false; });
	CHECK(event.IsHandled());
}

TEST_CASE("Events: categories can be combined")
{
	MouseScrolledEvent scrolled(0.0f, 1.0f);
	CHECK(scrolled.IsInCategory(EventCategoryMouse));
	CHECK(scrolled.IsInCategory(EventCategoryInput));
	CHECK_FALSE(scrolled.IsInCategory(EventCategoryKeyboard));

	MouseButtonPressedEvent pressed(MouseButton::Left);
	CHECK(pressed.IsInCategory(EventCategoryMouse));
	CHECK(pressed.IsInCategory(EventCategoryMouseButton));
}

TEST_CASE("Events: text form is readable in the log")
{
	CHECK(WindowResizeEvent(1280, 720).ToString() == "WindowResize: 1280x720");
	CHECK(WindowCloseEvent().ToString() == "WindowClose");
	CHECK(KeyPressedEvent(Key::A, true).ToString() == "KeyPressed: 65 (repeat)");
	CHECK(KeyTypedEvent(0xE9).ToString() == "KeyTyped: U+00E9");
	CHECK(GamepadConnectedEvent(2).ToString() == "GamepadConnected: 2");
}
