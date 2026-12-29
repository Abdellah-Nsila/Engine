#include "enginepch.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Timer.h"
#include "Engine/Core/Window.h"
#include "Engine/Debug/Profile.h"
#include "Engine/ImGui/ImGuiLayer.h"

#include "Platform/OpenGL/OpenGLContext.h"

#include <charconv>

namespace Engine
{

	// A longer frame is treated as a pause, such as a breakpoint or a sleeping computer.
	static constexpr float MaxFrameTime = 0.25f;
	static constexpr float AutomatedFrameTime = 1.0f / 60.0f;

	Application* Application::s_Instance = nullptr;

	Application& Application::Get()
	{
		ENGINE_CORE_ASSERT(s_Instance, "There is no Application yet.");
		return *s_Instance;
	}

	Application::Application(ApplicationSpecification specification)
		: m_Specification(std::move(specification)), m_FixedTimestep(m_Specification.FixedUpdatesPerSecond)
	{
		ENGINE_CORE_ASSERT(!s_Instance, "Only one Application can exist at a time.");
		s_Instance = this;
		ReadArguments();

		WindowSpecification window;
		window.Title = m_Specification.Name;
		window.Width = m_Specification.Width;
		window.Height = m_Specification.Height;
		window.VSync = m_Specification.VSync;
		window.Headless = m_IsHeadless;

		m_Window = Window::Create(window);
		if (!m_Window || !OpenGLContext::Init())
			Log::Exit("Could not open a window. This program needs a desktop and a graphics driver with OpenGL 4.6.");
		m_Window->SetEventCallback([this](Event& event) { OnEvent(event); });

		if (m_Specification.EnableImGui)
			m_ImGuiLayer = CreateScope<ImGuiLayer>(*m_Window);
	}

	Application::~Application()
	{
		// Layers may use the UI and the graphics device while they shut down.
		RemoveAllLayers();
		m_ImGuiLayer.reset();
		m_Window.reset();
		s_Instance = nullptr;
	}

	void Application::ReadArguments()
	{
		const CommandLine& arguments = m_Specification.Arguments;

		m_IsHeadless = arguments.Has("--headless");
		if (arguments.Has("--no-vsync"))
			m_Specification.VSync = false;

		// These two end the program. Ignoring a mistake here would make a script wait forever.
		if (arguments.Has("--frames"))
		{
			const int frames = arguments.GetInt("--frames", 0);
			if (frames <= 0)
				Log::Exit("--frames needs a number above zero, for example: --frames 60");
			m_FrameLimit = static_cast<uint64_t>(frames);
		}
		if (arguments.Has("--screenshot"))
		{
			const std::optional<std::string_view> path = arguments.GetValue("--screenshot");
			if (!path)
				Log::Exit("--screenshot needs a file name, for example: --screenshot shot.png");
			m_ScreenshotPath = *path;
			if (m_FrameLimit == 0)
				m_FrameLimit = 60;
		}

		if (arguments.Has("--size"))
		{
			const std::string_view size = arguments.GetValue("--size").value_or("");
			uint32_t width = 0;
			uint32_t height = 0;
			const char* end = size.data() + size.size();
			const auto first = std::from_chars(size.data(), end, width);
			const bool hasSeparator = first.ec == std::errc() && first.ptr != end && *first.ptr == 'x';
			if (hasSeparator && std::from_chars(first.ptr + 1, end, height).ptr == end && width > 0 && height > 0)
			{
				m_Specification.Width = width;
				m_Specification.Height = height;
			}
			else
				ENGINE_CORE_WARN("--size needs a value like 1280x720, not '{}'.", size);
		}
	}

	int Application::Run()
	{
		Timer clock;
		while (m_IsRunning)
		{
			ENGINE_PROFILE_FRAME();
			const float measured = std::min(clock.GetSeconds(), MaxFrameTime);
			clock.Reset();

			// Automated runs use a constant frame time, so every run gives the same result.
			RunFrame(m_FrameLimit > 0 ? AutomatedFrameTime : measured);
		}

		// Do this here and not only in the destructor, because at this point the members of a
		// class derived from Application still exist.
		RemoveAllLayers();
		return m_ExitCode;
	}

	void Application::Close(int exitCode)
	{
		m_ExitCode = exitCode;
		m_IsRunning = false;
	}

	void Application::RunFrame(Timestep timestep)
	{
		ENGINE_PROFILE_FUNCTION();

		if (m_Window->GetCursorMode() != m_LastCursorMode)
		{
			m_LastCursorMode = m_Window->GetCursorMode();
			m_Input.ForgetMousePosition();
		}
		m_Window->PollEvents();
		m_Window->ReadGamepads(m_Input);
		ApplyLayerChanges();
		if (!m_IsRunning)
			return;

		if (m_Window->IsMinimized())
		{
			// Nothing is visible, so do not use the processor.
			m_Window->WaitEvents(0.1f);
			return;
		}

		RunLayers(timestep);
		m_FrameCount++;

		if (m_FrameLimit > 0 && m_FrameCount >= m_FrameLimit)
		{
			if (!m_ScreenshotPath.empty())
				SaveScreenshot();
			m_IsRunning = false;
		}
		m_Window->SwapBuffers();
	}

	void Application::RunLayers(Timestep timestep)
	{
		m_AreLayersLocked = true;
		const int fixedUpdates = m_FixedTimestep.Advance(timestep);
		m_Input.BeginPhase(InputPhase::FixedUpdate);
		for (int i = 0; i < fixedUpdates; i++)
		{
			ENGINE_PROFILE_SCOPE("Fixed update");
			for (const Scope<Layer>& layer : m_LayerStack)
				layer->OnFixedUpdate(m_FixedTimestep.GetStep());
			m_Input.EndPhase();
		}
		m_Input.BeginPhase(InputPhase::Frame);

		OpenGLContext::BeginFrame(m_Window->GetFramebufferWidth(), m_Window->GetFramebufferHeight());
		{
			ENGINE_PROFILE_SCOPE("Update");
			for (const Scope<Layer>& layer : m_LayerStack)
				layer->OnUpdate(timestep);
		}

		if (m_ImGuiLayer)
		{
			m_ImGuiLayer->Begin();
			for (const Scope<Layer>& layer : m_LayerStack)
				layer->OnImGuiRender();
			m_ImGuiLayer->End();
		}
		m_Input.EndPhase();
		m_AreLayersLocked = false;
	}

	void Application::PopLayer(const Layer& layer)
	{
		m_LayersToPop.push_back(&layer);
		if (!m_AreLayersLocked)
			ApplyLayerChanges();
	}

	void Application::ApplyLayerChanges()
	{
		// OnAttach and OnDetach may ask for more changes. Those wait for the next frame, or a
		// layer that removes itself in OnAttach would be deleted while it is still running.
		m_AreLayersLocked = true;
		for (NewLayer& layer : std::exchange(m_NewLayers, {}))
		{
			if (layer.IsOverlay)
				m_LayerStack.PushOverlay(std::move(layer.Item));
			else
				m_LayerStack.PushLayer(std::move(layer.Item));
		}
		for (const Layer* layer : std::exchange(m_LayersToPop, {}))
		{
			if (!m_LayerStack.Pop(*layer))
				ENGINE_CORE_WARN("PopLayer: the layer is not in the application.");
		}
		m_AreLayersLocked = false;
	}

	void Application::RemoveAllLayers()
	{
		m_AreLayersLocked = true;
		m_LayerStack.Clear();
		// Layers that were added in the last frame never started, but they may already own
		// graphics resources, so they must be gone before the window closes.
		m_NewLayers.clear();
		m_LayersToPop.clear();
		m_AreLayersLocked = false;
	}

	void Application::OnEvent(Event& event)
	{
		if (event.GetEventType() == EventType::WindowClose)
			Close();

		// The game must not react to a click on a debug window. A release always gets
		// through, or a key could stay down forever.
		const bool isForUI = m_ImGuiLayer && m_ImGuiLayer->WantsEvent(event);
		m_Input.OnEvent(event, isForUI);
		const bool isRelease =
			event.GetEventType() == EventType::KeyReleased || event.GetEventType() == EventType::MouseButtonReleased;
		if (isForUI && !isRelease)
			event.SetHandled();

		const bool wereLayersLocked = std::exchange(m_AreLayersLocked, true);
		for (auto layer = m_LayerStack.rbegin(); layer != m_LayerStack.rend() && !event.IsHandled(); ++layer)
			(*layer)->OnEvent(event);
		m_AreLayersLocked = wereLayersLocked;
	}

	void Application::SaveScreenshot()
	{
		const Image image =
			OpenGLContext::ReadBackBuffer(m_Window->GetFramebufferWidth(), m_Window->GetFramebufferHeight());
		if (image.SavePng(m_ScreenshotPath))
			ENGINE_CORE_INFO("Saved {}", m_ScreenshotPath);
		else
			m_ExitCode = 1;
	}

}
