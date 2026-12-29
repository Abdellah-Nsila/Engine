#include <doctest/doctest.h>

#include "Engine/Events/ApplicationEvent.h"
#include "Engine/Events/KeyEvent.h"
#include "Engine/Events/MouseEvent.h"

using namespace Engine;

TEST_CASE("Events: dispatcher calls only the handler of the matching type")
{
	KeyPressedEvent	event(65, 0);
	EventDispatcher	dispatcher(event);

	bool	wrongHandlerCalled = false;
	CHECK_FALSE(dispatcher.Dispatch<WindowCloseEvent>([&](WindowCloseEvent&) { wrongHandlerCalled = true; return true; }));
	CHECK_FALSE(wrongHandlerCalled);
	CHECK_FALSE(event.IsHandled());

	int	receivedKey = 0;
	CHECK(dispatcher.Dispatch<KeyPressedEvent>([&](KeyPressedEvent& e) { receivedKey = e.GetKeyCode(); return true; }));
	CHECK(receivedKey == 65);
	CHECK(event.IsHandled());
}

TEST_CASE("Events: categories can be combined")
{
	MouseScrolledEvent	event(0.0f, 1.0f);

	CHECK(event.IsInCategory(EventCategoryMouse));
	CHECK(event.IsInCategory(EventCategoryInput));
	CHECK_FALSE(event.IsInCategory(EventCategoryKeyboard));
}

TEST_CASE("Events: text form is readable in the log")
{
	CHECK(WindowResizeEvent(1280, 720).ToString() == "WindowResizeEvent: 1280, 720");
	CHECK(WindowCloseEvent().ToString() == "WindowClose");
}
