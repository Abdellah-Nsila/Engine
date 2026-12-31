// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/ImGui/ImGuiLayer.h"
#include "Engine/Core/Events/Event.h"
#include "Engine/Core/Window.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

namespace Engine
{

	ImGuiLayer::ImGuiLayer(const Window& window) : m_Window(window)
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGui::StyleColorsDark();

		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		// Otherwise the game gets no keys while any debug window is selected.
		io.ConfigNavCaptureKeyboard = false;
		if (window.IsHeadless())
			io.IniFilename = nullptr; // Tests must not depend on a saved window layout.

		// The backend adds its callbacks in front of ours, so both receive the input.
		auto* nativeWindow = static_cast<GLFWwindow*>(window.GetNativeWindow());
		ImGui_ImplGlfw_InitForOpenGL(nativeWindow, true);
		ImGui_ImplOpenGL3_Init("#version 460 core");

		const float scale = window.GetContentScale();
		ImGuiStyle& style = ImGui::GetStyle();
		style.ScaleAllSizes(scale);
		style.FontScaleDpi = scale;
	}

	ImGuiLayer::~ImGuiLayer()
	{
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();
	}

	void ImGuiLayer::Begin(Timestep timestep)
	{
		ENGINE_PROFILE_FUNCTION();
		// The invisible cursor must not press buttons of the windows that it passes over.
		ImGuiIO& io = ImGui::GetIO();
		if (IsMouseLocked())
			io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
		else
			io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
		if (m_GameHasKeyboard)
			io.ConfigFlags |= ImGuiConfigFlags_NoKeyboard;
		else
			io.ConfigFlags &= ~ImGuiConfigFlags_NoKeyboard;

		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		// The clock of the application. In automatic runs, a frame always takes the same time, so
		// tests do not depend on how fast the computer is.
		if (timestep > 0.0f)
			io.DeltaTime = timestep;
		ImGui::NewFrame();
	}

	void ImGuiLayer::End()
	{
		ENGINE_PROFILE_FUNCTION();
		ImGui::Render();

		CommandList& commands = Device::Get().GetCommandList();
		commands.BeginRenderPass({ .Name = "ImGui", .Color = LoadOperation::Keep });
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
		commands.InvalidateState();
		commands.EndRenderPass();
	}

	bool ImGuiLayer::WantsEvent(const Event& event) const
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (event.IsInCategory(EventCategoryMouse))
			return io.WantCaptureMouse && !IsMouseLocked() && !m_GameHasMouse;
		return event.IsInCategory(EventCategoryKeyboard) && io.WantCaptureKeyboard && !m_GameHasKeyboard;
	}

	bool ImGuiLayer::IsMouseLocked() const
	{
		return m_Window.GetCursorMode() == CursorMode::Locked;
	}

}
