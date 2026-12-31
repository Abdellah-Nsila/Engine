// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Platform/GLFW/GlfwWindow.h"

#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/Events/MouseEvent.h"
#include "Engine/Core/Log.h"
#include "Engine/Renderer/Image.h"

#include <GLFW/glfw3.h>

#include <cctype>
#include <chrono>
#include <thread>

namespace Engine
{

	static_assert(static_cast<int>(Key::Menu) == GLFW_KEY_LAST);
	static_assert(static_cast<int>(MouseButton::Button8) == GLFW_MOUSE_BUTTON_LAST);

	// GLFW is started by the first window and stopped by the last one.
	static int s_WindowCount = 0;
	static bool s_IsHeadless = false;

	static bool AcquireGlfw(bool headless)
	{
		if (s_WindowCount > 0)
		{
			if (headless != s_IsHeadless)
			{
				ENGINE_CORE_ERROR("Visible and headless windows cannot be used at the same time.");
				return false;
			}
			s_WindowCount++;
			return true;
		}

		glfwSetErrorCallback([](int code, const char* description)
							 { ENGINE_CORE_ERROR("GLFW error 0x{:x}: {}", code, description); });
		glfwInitHint(GLFW_PLATFORM, headless ? GLFW_PLATFORM_NULL : GLFW_ANY_PLATFORM);
		if (!glfwInit())
		{
			ENGINE_CORE_ERROR("Could not start GLFW.");
			return false;
		}
		s_IsHeadless = headless;
		s_WindowCount = 1;
		return true;
	}

	static void ReleaseGlfw()
	{
		if (--s_WindowCount == 0)
			glfwTerminate();
	}

	Scope<GlfwWindow> GlfwWindow::Create(const WindowSpecification& specification)
	{
		if (!AcquireGlfw(specification.Headless))
			return nullptr;

		glfwDefaultWindowHints();
		glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
		glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, specification.GraphicsDebug);
		// The scene is drawn into our own framebuffers. The window only receives the
		// finished image, so its own depth and stencil buffers would waste memory.
		glfwWindowHint(GLFW_DEPTH_BITS, 0);
		glfwWindowHint(GLFW_STENCIL_BITS, 0);
		// The desktop looks for a launcher with this name, such as "engine-editor.desktop", and takes
		// the icon from there. Wayland has no other way.
		std::string desktopName = specification.Title;
		for (char& letter : desktopName)
			letter = letter == ' ' ? '-' : static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
		glfwWindowHintString(GLFW_WAYLAND_APP_ID, desktopName.c_str());
		glfwWindowHintString(GLFW_X11_CLASS_NAME, desktopName.c_str());
		glfwWindowHint(GLFW_MAXIMIZED, specification.Maximized);
		if (specification.Headless)
			glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);

		GLFWwindow* window = glfwCreateWindow(
			static_cast<int>(specification.Width), static_cast<int>(specification.Height), specification.Title.c_str(),
			nullptr, nullptr);
		if (!window)
		{
			ENGINE_CORE_ERROR("Could not open a window with OpenGL 4.6. The graphics driver may be too old.");
			ReleaseGlfw();
			return nullptr;
		}

		return Scope<GlfwWindow>(new GlfwWindow(window, specification));
	}

	GlfwWindow::GlfwWindow(GLFWwindow* window, const WindowSpecification& specification)
		: m_Window(window), m_IsHeadless(specification.Headless)
	{
		ENGINE_CORE_INFO(
			"Window '{}': {}x{}, {}x{} pixels{}", specification.Title, GetWidth(), GetHeight(), GetFramebufferWidth(),
			GetFramebufferHeight(), m_IsHeadless ? ", headless" : "");

		glfwMakeContextCurrent(m_Window);
		SetVSync(specification.VSync);
		InstallCallbacks();
	}

	GlfwWindow::~GlfwWindow()
	{
		glfwDestroyWindow(m_Window);
		ReleaseGlfw();
	}

	void GlfwWindow::Send(Event& event) const
	{
		if (m_EventCallback)
			m_EventCallback(event);
	}

	void GlfwWindow::InstallCallbacks()
	{
		glfwSetWindowUserPointer(m_Window, this);
		static constexpr auto Self = [](GLFWwindow* window) -> GlfwWindow&
		{ return *static_cast<GlfwWindow*>(glfwGetWindowUserPointer(window)); };

		glfwSetWindowCloseCallback(
			m_Window,
			[](GLFWwindow* window)
			{
				WindowCloseEvent event;
				Self(window).Send(event);
			});
		glfwSetFramebufferSizeCallback(
			m_Window,
			[](GLFWwindow* window, int width, int height)
			{
				WindowResizeEvent event(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
				Self(window).Send(event);
			});
		glfwSetWindowFocusCallback(
			m_Window,
			[](GLFWwindow* window, int focused)
			{
				WindowFocusEvent focus;
				WindowLostFocusEvent lostFocus;
				Self(window).Send(focused ? static_cast<Event&>(focus) : lostFocus);
			});
		glfwSetKeyCallback(
			m_Window,
			[](GLFWwindow* window, int key, int /*scancode*/, int action, int /*modifiers*/)
			{
				if (key == GLFW_KEY_UNKNOWN)
					return;

				if (action == GLFW_RELEASE)
				{
					KeyReleasedEvent event(static_cast<Key>(key));
					Self(window).Send(event);
				}
				else
				{
					KeyPressedEvent event(static_cast<Key>(key), action == GLFW_REPEAT);
					Self(window).Send(event);
				}
			});
		glfwSetCharCallback(
			m_Window,
			[](GLFWwindow* window, unsigned int codepoint)
			{
				KeyTypedEvent event(codepoint);
				Self(window).Send(event);
			});
		glfwSetMouseButtonCallback(
			m_Window,
			[](GLFWwindow* window, int button, int action, int /*modifiers*/)
			{
				if (action == GLFW_PRESS)
				{
					MouseButtonPressedEvent event(static_cast<MouseButton>(button));
					Self(window).Send(event);
				}
				else
				{
					MouseButtonReleasedEvent event(static_cast<MouseButton>(button));
					Self(window).Send(event);
				}
			});
		glfwSetScrollCallback(
			m_Window,
			[](GLFWwindow* window, double xOffset, double yOffset)
			{
				MouseScrolledEvent event(static_cast<float>(xOffset), static_cast<float>(yOffset));
				Self(window).Send(event);
			});
		glfwSetCursorPosCallback(
			m_Window,
			[](GLFWwindow* window, double x, double y)
			{
				MouseMovedEvent event(static_cast<float>(x), static_cast<float>(y));
				Self(window).Send(event);
			});
		glfwSetDropCallback(
			m_Window,
			[](GLFWwindow* window, int count, const char** paths)
			{
				FilesDroppedEvent event({ paths, paths + count });
				Self(window).Send(event);
			});
	}

	Window::FunctionLoader GlfwWindow::GetGraphicsFunctionLoader() const
	{
		return [](const char* name) { return reinterpret_cast<void*>(glfwGetProcAddress(name)); };
	}

	void GlfwWindow::PollEvents()
	{
		glfwPollEvents();
	}

	void GlfwWindow::WaitEvents(float timeoutSeconds)
	{
		// Without a desktop there are no events, and GLFW would not wait at all.
		if (m_IsHeadless)
			std::this_thread::sleep_for(std::chrono::duration<float>(timeoutSeconds));
		glfwWaitEventsTimeout(static_cast<double>(timeoutSeconds));
	}

	void GlfwWindow::ReadGamepads(InputState& input)
	{
		m_Gamepads.Read(input, [this](Event& event) { Send(event); });
	}

	void GlfwWindow::SwapBuffers()
	{
		glfwSwapBuffers(m_Window);
	}

	uint32_t GlfwWindow::GetWidth() const
	{
		int width = 0;
		glfwGetWindowSize(m_Window, &width, nullptr);
		return static_cast<uint32_t>(width);
	}

	uint32_t GlfwWindow::GetHeight() const
	{
		int height = 0;
		glfwGetWindowSize(m_Window, nullptr, &height);
		return static_cast<uint32_t>(height);
	}

	uint32_t GlfwWindow::GetFramebufferWidth() const
	{
		int width = 0;
		glfwGetFramebufferSize(m_Window, &width, nullptr);
		return static_cast<uint32_t>(width);
	}

	uint32_t GlfwWindow::GetFramebufferHeight() const
	{
		int height = 0;
		glfwGetFramebufferSize(m_Window, nullptr, &height);
		return static_cast<uint32_t>(height);
	}

	float GlfwWindow::GetContentScale() const
	{
		if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
			return 1.0f; // The framebuffer is larger than the window instead.
		float scale = 1.0f;
		glfwGetWindowContentScale(m_Window, &scale, nullptr);
		return scale > 0.0f ? scale : 1.0f;
	}

	bool GlfwWindow::IsMinimized() const
	{
		return glfwGetWindowAttrib(m_Window, GLFW_ICONIFIED) || GetFramebufferWidth() == 0 ||
			   GetFramebufferHeight() == 0;
	}

	void GlfwWindow::SetTitle(const std::string& title)
	{
		glfwSetWindowTitle(m_Window, title.c_str());
	}

	void GlfwWindow::SetIcon(const Image& icon)
	{
		if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND || icon.GetChannels() != 4)
			return;
		Image copy = icon;
		const GLFWimage image = { static_cast<int>(copy.GetWidth()), static_cast<int>(copy.GetHeight()),
								  copy.GetPixels().data() };
		glfwSetWindowIcon(m_Window, 1, &image);
	}

	void GlfwWindow::SetVSync(bool enabled)
	{
		glfwSwapInterval(enabled ? 1 : 0);
		m_IsVSync = enabled;
	}

	void GlfwWindow::SetFullscreen(bool enabled)
	{
		if (enabled == IsFullscreen())
			return;

		if (enabled)
		{
			GLFWmonitor* monitor = glfwGetPrimaryMonitor();
			const GLFWvidmode* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
			if (!mode)
			{
				ENGINE_CORE_WARN("No monitor found for fullscreen mode.");
				return;
			}
			// Wayland does not tell programs where their window is.
			if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
				glfwGetWindowPos(m_Window, &m_Windowed.X, &m_Windowed.Y);
			glfwGetWindowSize(m_Window, &m_Windowed.Width, &m_Windowed.Height);
			glfwSetWindowMonitor(m_Window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
		}
		else
		{
			glfwSetWindowMonitor(
				m_Window, nullptr, m_Windowed.X, m_Windowed.Y, m_Windowed.Width, m_Windowed.Height, GLFW_DONT_CARE);
		}
		// Changing the monitor can reset the swap interval.
		SetVSync(m_IsVSync);
	}

	bool GlfwWindow::IsFullscreen() const
	{
		return glfwGetWindowMonitor(m_Window) != nullptr;
	}

	void GlfwWindow::SetCursorMode(CursorMode mode)
	{
		m_CursorMode = mode;
		int value = GLFW_CURSOR_NORMAL;
		if (mode == CursorMode::Hidden)
			value = GLFW_CURSOR_HIDDEN;
		else if (mode == CursorMode::Locked)
			value = GLFW_CURSOR_DISABLED;
		glfwSetInputMode(m_Window, GLFW_CURSOR, value);

		// Raw motion skips the desktop's mouse acceleration, which feels better for cameras.
		if (glfwRawMouseMotionSupported())
			glfwSetInputMode(m_Window, GLFW_RAW_MOUSE_MOTION, mode == CursorMode::Locked);
	}

}
