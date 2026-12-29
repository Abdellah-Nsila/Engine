#pragma once

#include "Engine/Core/Base.h"

#include <cstdint>
#include <functional>
#include <string>

namespace Engine
{

	class Event;
	class InputState;

	enum class CursorMode : uint8_t
	{
		Normal,
		Hidden,
		Locked // Hidden and kept in the window. Use it for a mouse-controlled camera.
	};

	struct WindowSpecification
	{
			std::string Title = "Engine";
			uint32_t Width = 1280;
			uint32_t Height = 720;
			bool VSync = true;
			// Nothing appears on the screen, but rendering works. Used by automatic tests.
			bool Headless = false;
			// The graphics driver reports mistakes in the use of its functions, but gets slower.
#ifdef ENGINE_DEBUG
			bool GraphicsDebug = true;
#else
			bool GraphicsDebug = false;
#endif
	};

	class Window
	{
		public:
			using EventCallback = std::function<void(Event&)>;
			using FunctionLoader = void* (*)(const char* name);

			virtual ~Window() = default;

			// Reads the input devices and sends the events.
			virtual void PollEvents() = 0;
			// The same, but sleeps until something happens or the time is over.
			virtual void WaitEvents(float timeoutSeconds) = 0;
			virtual void ReadGamepads(InputState& input) = 0;
			virtual void SwapBuffers() = 0;

			// The size in desktop units, which is what mouse positions use.
			[[nodiscard]] virtual uint32_t GetWidth() const = 0;
			[[nodiscard]] virtual uint32_t GetHeight() const = 0;
			// The size in pixels, which is what rendering uses.
			[[nodiscard]] virtual uint32_t GetFramebufferWidth() const = 0;
			[[nodiscard]] virtual uint32_t GetFramebufferHeight() const = 0;
			[[nodiscard]] virtual bool IsMinimized() const = 0;
			[[nodiscard]] virtual bool IsHeadless() const = 0;

			virtual void SetEventCallback(EventCallback callback) = 0;
			virtual void SetTitle(const std::string& title) = 0;
			virtual void SetVSync(bool enabled) = 0;
			[[nodiscard]] virtual bool IsVSync() const = 0;
			virtual void SetFullscreen(bool enabled) = 0;
			[[nodiscard]] virtual bool IsFullscreen() const = 0;
			virtual void SetCursorMode(CursorMode mode) = 0;
			[[nodiscard]] virtual CursorMode GetCursorMode() const = 0;

			// The window object of the library below, for example GLFWwindow.
			[[nodiscard]] virtual void* GetNativeWindow() const = 0;
			// Finds the functions of the graphics driver. The graphics device needs it.
			[[nodiscard]] virtual FunctionLoader GetGraphicsFunctionLoader() const = 0;

			// Returns null if the system cannot open a window. The log says why.
			[[nodiscard]] static Scope<Window> Create(const WindowSpecification& specification);
	};

}
