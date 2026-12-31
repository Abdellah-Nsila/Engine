// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include <doctest/doctest.h>

#include "Engine/Core/Application.h"
#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/Events/MouseEvent.h"
#include "Engine/Core/Input.h"
#include "Engine/Core/Timer.h"
#include "Engine/Core/Window.h"
#include "Engine/ImGui/ImGuiItems.h"
#include "Engine/ImGui/ImGuiLayer.h"
#include "Engine/Renderer/Image.h"
#include "TestFiles.h"

#include <GLFW/glfw3.h>
#include <imgui.h>

#include <algorithm>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

using namespace Engine;

namespace
{

	ApplicationSpecification MakeSpecification(std::initializer_list<const char*> arguments)
	{
		std::vector<const char*> all = { "test", "--headless" };
		all.insert(all.end(), arguments);

		ApplicationSpecification specification;
		specification.Name = "Test";
		specification.Width = 320;
		specification.Height = 200;
		specification.Arguments = CommandLine(static_cast<int>(all.size()), all.data());
		return specification;
	}

	struct Counts
	{
			int Attached = 0;
			int Detached = 0;
			int Updates = 0;
			int FixedUpdates = 0;
			int ImGuiRenders = 0;
			float Time = 0.0f;
			std::function<void(int frame)> OnFrame;
	};

	class CountingLayer : public Layer
	{
		public:
			explicit CountingLayer(Counts& counts) : m_Counts(counts) {}

			void OnAttach() override { m_Counts.Attached++; }
			void OnDetach() override { m_Counts.Detached++; }
			void OnFixedUpdate(Timestep) override { m_Counts.FixedUpdates++; }
			void OnImGuiRender() override { m_Counts.ImGuiRenders++; }
			void OnUpdate(Timestep timestep) override
			{
				m_Counts.Updates++;
				m_Counts.Time += timestep;
				if (m_Counts.OnFrame)
					m_Counts.OnFrame(m_Counts.Updates);
			}

		private:
			Counts& m_Counts;
	};

}

TEST_CASE("Application: runs the asked number of frames and shuts down cleanly")
{
	Counts counts;
	{
		Application application(MakeSpecification({ "--frames", "30" }));
		CHECK(application.GetWindow().GetFramebufferWidth() == 320);
		application.PushLayer<CountingLayer>(counts);
		CHECK(counts.Attached == 1);

		CHECK(application.Run() == 0);
		CHECK(counts.Detached == 1);
	}

	CHECK(counts.Updates == 30);
	CHECK(counts.ImGuiRenders == 30);
	CHECK(counts.FixedUpdates == 60); // 120 per second for half a second
	CHECK(counts.Time == doctest::Approx(0.5f));
	CHECK(counts.Detached == 1);
}

TEST_CASE("Application: can be created again after it was destroyed")
{
	for (int i = 0; i < 2; i++)
	{
		Application application(MakeSpecification({ "--frames", "2" }));
		CHECK(application.Run() == 0);
	}
}

TEST_CASE("Application: closing sets the exit code")
{
	Counts counts;
	counts.OnFrame = [](int frame)
	{
		if (frame == 3)
			Application::Get().Close(7);
	};
	Application application(MakeSpecification({}));
	application.PushLayer<CountingLayer>(counts);
	CHECK(application.Run() == 7);
	CHECK(counts.Updates == 3);
}

TEST_CASE("Application: layers can be added and removed while layers run")
{
	Counts first;
	Counts second;
	Layer* layer = nullptr;
	first.OnFrame = [&](int frame)
	{
		if (frame == 2)
			layer = &Application::Get().PushLayer<CountingLayer>(second);
		if (frame == 5)
			Application::Get().PopLayer(*layer);
	};

	Application application(MakeSpecification({ "--frames", "10" }));
	application.PushLayer<CountingLayer>(first);
	application.Run();

	CHECK(first.Updates == 10);
	CHECK(second.Attached == 1);
	CHECK(second.Updates == 3); // Frames 3, 4 and 5
	CHECK(second.Detached == 1);
}

TEST_CASE("Application: a layer can remove itself while it is being added")
{
	class ShyLayer : public Layer
	{
		public:
			void OnAttach() override
			{
				Application::Get().PopLayer(*this);
				m_Name = "still alive"; // The sanitizer reports this line if the layer is gone.
			}

		private:
			std::string m_Name;
	};

	Counts counts;
	Application application(MakeSpecification({ "--frames", "3" }));
	application.PushLayer<ShyLayer>();
	application.PushLayer<CountingLayer>(counts);
	CHECK(application.Run() == 0);
	CHECK(counts.Updates == 3);
}

TEST_CASE("Application: a layer added in the last frame is destroyed before the window")
{
	class LateLayer : public Layer
	{
		public:
			explicit LateLayer(uint32_t& width) : m_Width(width) {}
			~LateLayer() override { m_Width = Application::Get().GetWindow().GetWidth(); }

		private:
			uint32_t& m_Width;
	};

	uint32_t width = 0;
	Counts counts;
	counts.OnFrame = [&](int frame)
	{
		if (frame == 2)
			Application::Get().PushLayer<LateLayer>(width);
	};
	{
		Application application(MakeSpecification({ "--frames", "2" }));
		application.PushLayer<CountingLayer>(counts);
		application.Run();
	}
	CHECK(width == 320);
}

TEST_CASE("Application: debug windows and the game share the input")
{
	class DebugWindowLayer : public Layer
	{
		public:
			int EventCount = 0;

			void OnImGuiRender() override
			{
				ImGui::SetNextWindowPos({ 0.0f, 0.0f });
				ImGui::SetNextWindowSize({ 200.0f, 150.0f });
				ImGui::SetNextWindowFocus();
				ImGui::Begin("Debug");
				ImGui::Button("A button that can be selected with the keyboard");
				ImGui::End();
			}
			void OnEvent(Event&) override { EventCount++; }
	};

	Counts counts;
	Application application(MakeSpecification({ "--frames", "12" }));
	glfwSetCursorPos(static_cast<GLFWwindow*>(application.GetWindow().GetNativeWindow()), 50.0, 50.0);
	auto& layer = application.PushLayer<DebugWindowLayer>();
	const InputState& input = application.GetInputState();

	MouseButtonPressedEvent press(MouseButton::Left);
	MouseButtonReleasedEvent release(MouseButton::Left);
	KeyPressedEvent key(Key::W);
	counts.OnFrame = [&](int frame)
	{
		// The mouse is over the window, so the click is not for the game.
		if (frame == 5)
		{
			REQUIRE(ImGui::GetIO().WantCaptureMouse);
			application.OnEvent(press);
			CHECK(press.IsHandled());
			CHECK_FALSE(input.IsMouseButtonDown(MouseButton::Left));
			CHECK(layer.EventCount == 0);

			application.OnEvent(release);
			CHECK(layer.EventCount == 1);

			// The window is selected, but no text field is active, so the game gets the keys.
			application.OnEvent(key);
			CHECK(input.IsKeyDown(Key::W));
			CHECK(layer.EventCount == 2);
			Input::SetCursorMode(CursorMode::Locked);
		}
		// A locked cursor belongs to the game, wherever it is.
		if (frame == 10)
		{
			MouseButtonPressedEvent lockedPress(MouseButton::Left);
			application.OnEvent(lockedPress);
			CHECK(input.IsMouseButtonDown(MouseButton::Left));
		}
	};
	application.PushOverlay<CountingLayer>(counts);
	application.Run();
	CHECK(counts.Updates == 12);
}

TEST_CASE("Application: input reaches both kinds of update")
{
	class InputLayer : public Layer
	{
		public:
			int FramePresses = 0;
			int FixedPresses = 0;

			void OnUpdate(Timestep) override { FramePresses += Input::IsKeyPressed(Key::Space); }
			void OnFixedUpdate(Timestep) override { FixedPresses += Input::IsKeyPressed(Key::Space); }
	};

	Counts counts;
	counts.OnFrame = [](int frame)
	{
		KeyPressedEvent pressed(Key::Space);
		KeyReleasedEvent released(Key::Space);
		if (frame == 2)
			Application::Get().OnEvent(pressed);
		if (frame == 4)
			Application::Get().OnEvent(released);
	};

	Application application(MakeSpecification({ "--frames", "8" }));
	auto& layer = application.PushLayer<InputLayer>();
	application.PushLayer<CountingLayer>(counts);

	int framePresses = 0;
	int fixedPresses = 0;
	Counts reader;
	reader.OnFrame = [&](int)
	{
		framePresses = layer.FramePresses;
		fixedPresses = layer.FixedPresses;
	};
	application.PushOverlay<CountingLayer>(reader);
	application.Run();

	CHECK(fixedPresses == 1);
	CHECK(framePresses <= 1);
}

TEST_CASE("Application: closing the window ends the loop")
{
	Counts counts;
	counts.OnFrame = [](int)
	{
		WindowCloseEvent event;
		Application::Get().OnEvent(event);
	};
	Application application(MakeSpecification({}));
	application.PushLayer<CountingLayer>(counts);
	CHECK(application.Run() == 0);
	CHECK(counts.Updates == 1);
}

TEST_CASE("Application: a layer can keep the window open")
{
	class CarefulLayer : public Layer
	{
		public:
			bool HasChanges = true;

			void OnEvent(Event& event) override
			{
				if (event.GetEventType() == EventType::WindowClose && HasChanges)
					event.SetHandled();
			}
	};

	Counts counts;
	Application application(MakeSpecification({}));
	auto& careful = application.PushLayer<CarefulLayer>();
	application.PushLayer<CountingLayer>(counts);
	counts.OnFrame = [&](int frame)
	{
		WindowCloseEvent event;
		application.OnEvent(event);
		careful.HasChanges = frame < 3;
	};
	CHECK(application.Run() == 0);
	CHECK(counts.Updates == 4);
}

TEST_CASE("Application: tests can run single frames")
{
	Counts counts;
	Application application(MakeSpecification({}));
	application.PushLayer<CountingLayer>(counts);
	application.SetIdleTime(10.0f); // Only for people. A test must not wait.
	application.RunFrames(3);
	CHECK(counts.Updates == 3);
	CHECK(counts.Time == doctest::Approx(0.05f));
	application.Close();
	application.RunFrames(3);
	CHECK(counts.Updates == 3);
}

TEST_CASE("Application: sleeps while nothing happens")
{
	Counts counts;
	Application application(MakeSpecification({}));
	application.SetIdleTime(0.05f);
	application.PushLayer<CountingLayer>(counts);
	const Timer timer;
	int framesWhileIdle = 0;
	int framesAfterKey = 0;
	bool wasKeyPressed = false;
	counts.OnFrame = [&](int)
	{
		// It takes half a second until it becomes idle, and an event wakes it up.
		framesWhileIdle += !wasKeyPressed && timer.GetSeconds() > 0.6f;
		framesAfterKey += wasKeyPressed;
		if (!wasKeyPressed && timer.GetSeconds() > 0.8f)
		{
			KeyPressedEvent key(Key::A);
			application.OnEvent(key);
			wasKeyPressed = true;
		}
		if (timer.GetSeconds() > 1.0f)
			application.Close();
	};
	application.Run();
	CHECK(framesWhileIdle >= 2);
	CHECK(framesWhileIdle <= 6);
	CHECK(framesAfterKey > 20);
}

TEST_CASE("Application: an editor can give all input to the game")
{
	class ViewportLayer : public Layer
	{
		public:
			void OnImGuiRender() override
			{
				ImGui::SetNextWindowPos({ 0.0f, 0.0f });
				ImGui::SetNextWindowSize({ 200.0f, 150.0f });
				ImGui::Begin("Viewport");
				ImGui::End();
			}
	};

	Application application(MakeSpecification({}));
	glfwSetCursorPos(static_cast<GLFWwindow*>(application.GetWindow().GetNativeWindow()), 50.0, 50.0);
	application.PushLayer<ViewportLayer>();
	application.RunFrames(4);
	REQUIRE(ImGui::GetIO().WantCaptureMouse);

	const InputState& input = application.GetInputState();
	application.GetImGuiLayer()->SetGameInput(true, true);
	MouseButtonPressedEvent press(MouseButton::Left);
	application.OnEvent(press);
	CHECK(input.IsMouseButtonDown(MouseButton::Left));
	application.RunFrames(1);
	CHECK((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NoKeyboard) != 0);

	application.GetImGuiLayer()->SetGameInput(false, false);
	application.RunFrames(1);
	CHECK((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NoKeyboard) == 0);
	MouseButtonPressedEvent secondPress(MouseButton::Right);
	application.OnEvent(secondPress);
	CHECK_FALSE(input.IsMouseButtonDown(MouseButton::Right));
}

TEST_CASE("ImGuiItems: finds a button by its name")
{
	class ButtonLayer : public Layer
	{
		public:
			int Clicks = 0;

			void OnImGuiRender() override
			{
				ImGui::SetNextWindowPos({ 0.0f, 0.0f });
				ImGui::SetNextWindowSize({ 200.0f, 150.0f });
				ImGui::Begin("Tools");
				Clicks += ImGui::Button("Build###Make");
				ImGui::SetCursorPosY(1000.0f);
				ImGui::Button("Far below");
				ImGui::End();
			}
	};

	Application application(MakeSpecification({}));
	auto& layer = application.PushLayer<ButtonLayer>();
	ImGuiItems::SetRecording(true);
	application.RunFrames(2);
	ImGuiItems::Clear();
	application.RunFrames(1);

	const auto find = [](std::string_view label)
	{ return std::ranges::find(ImGuiItems::Get(), label, &ImGuiItem::Label); };
	const auto button = find("Build###Make");
	REQUIRE(button != ImGuiItems::Get().end());
	CHECK(button->Window == "Tools");
	CHECK(button->IsVisible());
	const auto hidden = find("Far below");
	CHECK((hidden == ImGuiItems::Get().end() || !hidden->IsVisible()));

	const glm::vec2 center = button->GetCenter();
	glfwSetCursorPos(static_cast<GLFWwindow*>(application.GetWindow().GetNativeWindow()), center.x, center.y);
	application.RunFrames(2);
	ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
	application.RunFrames(1);
	ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
	application.RunFrames(2);
	CHECK(layer.Clicks == 1);
	ImGuiItems::SetRecording(false);
}

TEST_CASE("Application: saves a screenshot of the last frame")
{
	const TemporaryFolder folder("screenshot");
	const std::string path = (folder / "shot.png").string();
	{
		Application application(
			MakeSpecification({ "--frames", "2", "--size", "64x48", "--screenshot", path.c_str() }));
		REQUIRE(application.Run() == 0);
	}

	const std::optional<Image> image = Image::Load(path);
	REQUIRE(image.has_value());
	CHECK(image->GetWidth() == 64);
	CHECK(image->GetHeight() == 48);
}

TEST_CASE("Application: a screenshot that cannot be saved is an error")
{
	Application application(MakeSpecification({ "--frames", "1", "--screenshot", "/proc/engine/shot.png" }));
	CHECK(application.Run() == 1);
}

TEST_CASE("Window: two windows share the library")
{
	WindowSpecification specification;
	specification.Headless = true;

	Scope<Window> first = Window::Create(specification);
	REQUIRE(first);
	Scope<Window> second = Window::Create(specification);
	REQUIRE(second);

	// Closing one window must not break the other one.
	first.reset();
	second->PollEvents();
	CHECK(second->GetWidth() == 1280);
}
