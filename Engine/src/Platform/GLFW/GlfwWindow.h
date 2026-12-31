// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Window.h"
#include "Platform/GLFW/GlfwGamepads.h"

struct GLFWwindow;

namespace Engine
{

	class GlfwWindow final : public Window
	{
		public:
			static Scope<GlfwWindow> Create(const WindowSpecification& specification);
			~GlfwWindow() override;

			GlfwWindow(const GlfwWindow&) = delete;
			GlfwWindow& operator=(const GlfwWindow&) = delete;

			void PollEvents() override;
			void WaitEvents(float timeoutSeconds) override;
			void ReadGamepads(InputState& input) override;
			void SwapBuffers() override;

			uint32_t GetWidth() const override;
			uint32_t GetHeight() const override;
			uint32_t GetFramebufferWidth() const override;
			uint32_t GetFramebufferHeight() const override;
			float GetContentScale() const override;
			bool IsMinimized() const override;
			bool IsHeadless() const override { return m_IsHeadless; }

			void SetEventCallback(EventCallback callback) override { m_EventCallback = std::move(callback); }
			void SetTitle(const std::string& title) override;
			void SetIcon(const Image& icon) override;
			void SetVSync(bool enabled) override;
			bool IsVSync() const override { return m_IsVSync; }
			void SetFullscreen(bool enabled) override;
			bool IsFullscreen() const override;
			void SetCursorMode(CursorMode mode) override;
			CursorMode GetCursorMode() const override { return m_CursorMode; }

			void* GetNativeWindow() const override { return m_Window; }
			FunctionLoader GetGraphicsFunctionLoader() const override;

		private:
			GlfwWindow(GLFWwindow* window, const WindowSpecification& specification);

			void InstallCallbacks();
			void Send(Event& event) const;

			GLFWwindow* m_Window;
			EventCallback m_EventCallback;
			GlfwGamepads m_Gamepads;
			CursorMode m_CursorMode = CursorMode::Normal;
			bool m_IsVSync = false;
			bool m_IsHeadless = false;

			struct Rectangle
			{
					int X = 0;
					int Y = 0;
					int Width = 0;
					int Height = 0;
			};
			// Where the window was before it became fullscreen.
			Rectangle m_Windowed;
	};

}
