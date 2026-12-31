// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Application.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Audio/Audio.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Platform.h"
#include "Engine/Core/Timer.h"
#include "Engine/Core/Window.h"
#include "Engine/Debug/Profile.h"
#include "Engine/ImGui/ImGuiLayer.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Renderer.h"

#include <charconv>
#include <cstdio>
#include <cstdlib>

namespace Engine
{

	// A longer frame is treated as a pause, such as a breakpoint or a sleeping computer.
	static constexpr float MaxFrameTime = 0.25f;
	static constexpr float AutomatedFrameTime = 1.0f / 60.0f;
	static constexpr float SecondsUntilIdle = 0.5f;

	static constexpr const char* ArgumentHelp = R"(Arguments of every program:
  --help             show this text
  --frames N         close after N frames; each frame counts as 1/60 of a second
  --screenshot FILE  save the last frame as a PNG image; without --frames this is frame 60
  --headless         do not show a window
  --size WxH         size of the window, for example 1920x1080
  --no-vsync         do not wait for the monitor
  --overlay          show the speed, the same as pressing F3
  --stats            print the speed at the end
  --graphics-debug   report wrong use of the graphics driver; always on in debug builds
)";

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

		const std::filesystem::path& assets = FileSystem::GetAssetDirectory();
		std::error_code error;
		if (!std::filesystem::is_directory(assets, error))
			Log::Exit(std::format("The folder '{}' is missing. The program cannot work without it.", assets.string()));

		WindowSpecification window;
		window.Title = m_Specification.Name;
		window.Width = m_Specification.Width;
		window.Height = m_Specification.Height;
		window.VSync = m_Specification.VSync;
		window.Maximized = m_Specification.Maximized;
		window.Headless = m_IsHeadless;
		window.GraphicsDebug |= m_Specification.Arguments.Has("--graphics-debug");

		m_Window = Window::Create(window);
		if (m_Window)
			m_Device = Device::Create(*m_Window);
		if (!m_Device)
			Log::Exit("Could not open a window. This program needs a desktop and a graphics driver with OpenGL 4.6.");
		m_Window->SetEventCallback([this](Event& event) { OnEvent(event); });
		const std::string iconName = m_Specification.Icon.empty() ? "engine/Logo.png" : m_Specification.Icon;
		if (const std::optional<Image> icon = Image::Load(FileSystem::GetAssetPath(iconName), 4))
			m_Window->SetIcon(*icon);
		Renderer::Init();
		AssetManager::Init();
		// Automated runs do not need to be heard.
		Audio::Init(m_IsHeadless || m_IsAutomated ? Audio::Output::Memory : Audio::Output::SoundCard);

		if (m_Specification.EnableImGui)
			m_ImGuiLayer = CreateScope<ImGuiLayer>(*m_Window);
	}

	Application::~Application()
	{
		// Layers may use the UI and the graphics device while they shut down.
		RemoveAllLayers();
		m_ImGuiLayer.reset();
		Audio::Shutdown();
		AssetManager::Shutdown();
		Renderer::Shutdown();
		m_Device.reset();
		m_Window.reset();
		s_Instance = nullptr;
	}

	void Application::ReadArguments()
	{
		const CommandLine& arguments = m_Specification.Arguments;

		if (arguments.Has("--help"))
		{
			if (!m_Specification.ArgumentHelp.empty())
				std::printf(
					"Arguments of %s:\n%s\n", m_Specification.Name.c_str(), m_Specification.ArgumentHelp.c_str());
			std::fputs(ArgumentHelp, stdout);
			std::exit(EXIT_SUCCESS);
		}

		m_IsHeadless = arguments.Has("--headless");
		m_PrintStatistics = arguments.Has("--stats");
		m_ShowDebugOverlay = arguments.Has("--overlay");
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
		m_IsAutomated = m_FrameLimit > 0;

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
			m_FrameTime = measured;

			RunFrame(m_IsAutomated ? AutomatedFrameTime : measured);
		}

		if (m_PrintStatistics)
			PrintStatistics();

		// Do this here and not only in the destructor, because at this point the members of a
		// class derived from Application still exist.
		RemoveAllLayers();
		return m_ExitCode;
	}

	void Application::RunFrames(int count)
	{
		m_IsAutomated = true;
		for (int i = 0; i < count && m_IsRunning; i++)
			RunFrame(AutomatedFrameTime);
	}

	void Application::Close(int exitCode)
	{
		m_ExitCode = exitCode;
		m_IsRunning = false;
	}

	void Application::RunFrame(Timestep timestep)
	{
		ENGINE_PROFILE_FUNCTION();
		Timer timer;

		if (m_Window->GetCursorMode() != m_LastCursorMode)
		{
			m_LastCursorMode = m_Window->GetCursorMode();
			m_Input.ForgetMousePosition();
		}
		if (m_IdleTime > 0.0f && !m_IsAutomated && m_LastEvent.GetSeconds() > SecondsUntilIdle)
			m_Window->WaitEvents(m_IdleTime);
		else
			m_Window->PollEvents();
		m_Window->ReadGamepads(m_Input);
		ApplyLayerChanges();
		if (!m_IsRunning)
			return;

		if (m_Window->IsMinimized())
		{
			// Nothing is visible, so do not use the processor. The game stops, and so do its sounds.
			Audio::Suspend();
			m_Window->WaitEvents(0.1f);
			return;
		}

#ifndef ENGINE_DIST
		// Save a shader in a text editor, and the change appears here.
		if (m_LastShaderCheck.GetSeconds() > 0.5f)
		{
			Renderer::GetShaders().ReloadChanged();
			m_LastShaderCheck.Reset();
		}
#endif

		if (m_IsAutomated)
			AssetManager::WaitForAll();
		AssetManager::Update();

		// BeginFrame can wait for the GPU, which is not work of the processor.
		float cpuTime = timer.GetMilliseconds();
		m_Device->BeginFrame();
		timer.Reset();
		RunLayers(timestep);
		Audio::Update(timestep);
		m_Device->EndFrame();
		cpuTime += timer.GetMilliseconds();

		// The first frame has no time yet.
		if (m_FrameCount > 0)
			m_FrameStatistics.Add({ m_FrameTime * 1000.0f, cpuTime, m_Device->GetGpuMilliseconds() });
		m_FrameCount++;

		if (m_FrameLimit > 0 && m_FrameCount >= m_FrameLimit)
		{
			if (!m_ScreenshotPath.empty())
				SaveScreenshot();
			m_IsRunning = false;
		}
		m_Device->Present();
	}

	void Application::PrintStatistics() const
	{
		// Printed directly, so it also works in builds without a log.
		const FrameStatistics::Times times = m_FrameStatistics.GetMedians();
		const RenderStatistics& rendering = m_Device->GetStatistics();
		constexpr uint64_t megabyte = 1024 * 1024;
		const std::string text = std::format(
			"frames {}  frame {:.2f} ms  longest {:.2f} ms  cpu {:.2f} ms  gpu {:.2f} ms  draw calls {}  triangles {}  "
			"memory {} MB  gpu memory {} MB\n",
			m_FrameCount, times.Frame, m_FrameStatistics.GetLongestFrame(), times.Cpu, times.Gpu, rendering.DrawCalls,
			rendering.Triangles, Platform::GetMemoryUsage() / megabyte, m_Device->GetMemoryUsage() / megabyte);
		std::fputs(text.c_str(), stdout);
		for (const PassTiming& pass : m_Device->GetPassTimings())
			std::fputs(std::format("  {:6.2f} ms  {}\n", pass.Milliseconds, pass.Name).c_str(), stdout);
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

		// Layers that draw to the window keep this color or draw over it.
		CommandList& commands = m_Device->GetCommandList();
		commands.BeginRenderPass({ .Name = "Clear window", .ClearColor = { 0.1f, 0.1f, 0.1f, 1.0f } });
		commands.EndRenderPass();
		{
			ENGINE_PROFILE_SCOPE("Update");
			for (const Scope<Layer>& layer : m_LayerStack)
				layer->OnUpdate(timestep);
		}

		if (m_ImGuiLayer)
		{
			m_ImGuiLayer->Begin(timestep);
			for (const Scope<Layer>& layer : m_LayerStack)
				layer->OnImGuiRender();
			if (m_ShowDebugOverlay)
				m_DebugOverlay.Draw(m_FrameStatistics);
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
		m_LastEvent.Reset();
		// The game must not react to a click on a debug window. A release always gets
		// through, or a key could stay down forever.
		const bool isForUI = m_ImGuiLayer && m_ImGuiLayer->WantsEvent(event);
		m_Input.OnEvent(event, isForUI);
		const bool isRelease =
			event.GetEventType() == EventType::KeyReleased || event.GetEventType() == EventType::MouseButtonReleased;
		if (isForUI && !isRelease)
			event.SetHandled();

		if (event.GetEventType() == EventType::KeyPressed && !event.IsHandled())
		{
			const auto& pressed = static_cast<const KeyPressedEvent&>(event);
			if (pressed.GetKey() == Key::F3 && !pressed.IsRepeat())
				m_ShowDebugOverlay = !m_ShowDebugOverlay;
		}

		const bool wereLayersLocked = std::exchange(m_AreLayersLocked, true);
		for (auto layer = m_LayerStack.rbegin(); layer != m_LayerStack.rend() && !event.IsHandled(); ++layer)
			(*layer)->OnEvent(event);
		m_AreLayersLocked = wereLayersLocked;

		if (event.GetEventType() == EventType::WindowClose && !event.IsHandled())
			Close();
	}

	void Application::SaveScreenshot()
	{
		const Image image = m_Device->ReadWindow();
		if (image.SavePng(m_ScreenshotPath))
			ENGINE_CORE_INFO("Saved {}", m_ScreenshotPath);
		else
			m_ExitCode = 1;
	}

}
