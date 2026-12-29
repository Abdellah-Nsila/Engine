#pragma once

#include "Engine/Core/Base.h"
#include "Engine/Core/CommandLine.h"
#include "Engine/Core/FixedTimestep.h"
#include "Engine/Core/InputState.h"
#include "Engine/Core/LayerStack.h"
#include "Engine/Core/Timer.h"
#include "Engine/Core/Window.h"
#include "Engine/Debug/DebugOverlay.h"
#include "Engine/Debug/FrameStatistics.h"

#include <concepts>
#include <string>
#include <vector>

namespace Engine
{

	class Device;
	class Event;
	class ImGuiLayer;

	struct ApplicationSpecification
	{
			std::string Name = "Engine App";
			uint32_t Width = 1280;
			uint32_t Height = 720;
			bool VSync = true;
			// Dear ImGui, for debug windows and the editor.
			bool EnableImGui = true;
			float FixedUpdatesPerSecond = 120.0f;

			// Every application understands these arguments, so it can be tested without a user:
			//   --frames N         close after N frames; each frame counts as 1/60 of a second
			//   --screenshot FILE  save the last frame as a PNG; without --frames this is frame 60
			//   --headless         do not show a window
			//   --size WxH         size of the window
			//   --no-vsync         do not wait for the monitor
			//   --overlay          show the debug overlay, the same as pressing F3
			//   --stats            print the speed at the end
			//   --graphics-debug   report wrong use of the graphics driver; always on in debug builds
			CommandLine Arguments;
	};

	// Owns the window and the main loop. Your game goes into layers:
	//
	//   auto application = CreateScope<Application>(specification);
	//   application->PushLayer<GameLayer>();
	class Application
	{
		public:
			// Opens the window. Ends the program with a message if the computer cannot run it.
			explicit Application(ApplicationSpecification specification);
			virtual ~Application();

			Application(const Application&) = delete;
			Application& operator=(const Application&) = delete;

			[[nodiscard]] static Application& Get();

			// Runs until Close is called. Returns the exit code of the program.
			int Run();
			void Close(int exitCode = 0);

			// Creates a layer and adds it above the other layers. A layer can also call the
			// three functions below: the change then happens at the start of the next frame.
			template <std::derived_from<Layer> T, typename... Args>
			T& PushLayer(Args&&... args)
			{
				return AddLayer(CreateScope<T>(std::forward<Args>(args)...), false);
			}

			// Overlays stay above every normal layer.
			template <std::derived_from<Layer> T, typename... Args>
			T& PushOverlay(Args&&... args)
			{
				return AddLayer(CreateScope<T>(std::forward<Args>(args)...), true);
			}

			void PopLayer(const Layer& layer);

			[[nodiscard]] Window& GetWindow() const { return *m_Window; }
			[[nodiscard]] const ApplicationSpecification& GetSpecification() const { return m_Specification; }
			[[nodiscard]] const InputState& GetInputState() const { return m_Input; }
			[[nodiscard]] uint64_t GetFrameCount() const { return m_FrameCount; }
			[[nodiscard]] const FrameStatistics& GetFrameStatistics() const { return m_FrameStatistics; }

			// How far we are from the last fixed update (0) to the next one (1).
			// Blend the last two physics positions with it to draw smooth motion.
			[[nodiscard]] float GetInterpolation() const { return m_FixedTimestep.GetInterpolation(); }

			void OnEvent(Event& event);

		private:
			struct NewLayer
			{
					Scope<Layer> Item;
					bool IsOverlay;
			};

			template <typename T>
			T& AddLayer(Scope<T> layer, bool isOverlay)
			{
				T& result = *layer;
				m_NewLayers.push_back({ std::move(layer), isOverlay });
				if (!m_AreLayersLocked)
					ApplyLayerChanges();
				return result;
			}

			void ReadArguments();
			void RunFrame(Timestep timestep);
			void PrintStatistics() const;
			void RunLayers(Timestep timestep);
			void ApplyLayerChanges();
			void RemoveAllLayers();
			void SaveScreenshot();

			static Application* s_Instance;

			ApplicationSpecification m_Specification;
			bool m_IsHeadless = false;
			bool m_PrintStatistics = false;
			uint64_t m_FrameLimit = 0; // 0 means no limit
			std::string m_ScreenshotPath;

			Scope<Window> m_Window;
			Scope<Device> m_Device;
			Scope<ImGuiLayer> m_ImGuiLayer;
			FrameStatistics m_FrameStatistics;
			DebugOverlay m_DebugOverlay;
			bool m_ShowDebugOverlay = false;
			InputState m_Input;
			FixedTimestep m_FixedTimestep;
			LayerStack m_LayerStack;
			std::vector<NewLayer> m_NewLayers;
			std::vector<const Layer*> m_LayersToPop;
			// True while a function of a layer runs. The stack must not change then, so new
			// requests wait until the start of the next frame.
			bool m_AreLayersLocked = false;
			CursorMode m_LastCursorMode = CursorMode::Normal;

			uint64_t m_FrameCount = 0;
			float m_FrameTime = 0.0f; // Seconds from the last frame to this one
			Timer m_LastShaderCheck;
			int m_ExitCode = 0;
			bool m_IsRunning = true;
	};

	// Every application defines this function. EntryPoint.h calls it.
	Scope<Application> CreateApplication(const CommandLine& arguments);

}
