#include <doctest/doctest.h>

#include "Engine/Core/Application.h"
#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/Input.h"
#include "Engine/Core/Window.h"
#include "Engine/Renderer/Image.h"
#include "TestFiles.h"

#include <functional>
#include <initializer_list>
#include <string>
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
