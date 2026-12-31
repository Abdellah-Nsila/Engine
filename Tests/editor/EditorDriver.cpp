// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "EditorDriver.h"

#include <GLFW/glfw3.h>
#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <utility>
#include <vector>

using namespace Engine;

namespace Tests
{

	namespace
	{

		ApplicationSpecification MakeSpecification(uint32_t width, uint32_t height)
		{
			ApplicationSpecification specification;
			specification.Name = "Editor test";
			specification.Width = width;
			specification.Height = height;
			static constexpr std::array arguments = { "test", "--headless" };
			specification.Arguments = CommandLine(static_cast<int>(arguments.size()), arguments.data());
			return specification;
		}

		struct KeyPair
		{
				ImGuiKey UI;
				Key Game;
		};
		constexpr std::array keys = {
			KeyPair{ ImGuiKey_W, Key::W },		   KeyPair{ ImGuiKey_A, Key::A },	KeyPair{ ImGuiKey_S, Key::S },
			KeyPair{ ImGuiKey_D, Key::D },		   KeyPair{ ImGuiKey_E, Key::E },	KeyPair{ ImGuiKey_Q, Key::Q },
			KeyPair{ ImGuiKey_F5, Key::F5 },	   KeyPair{ ImGuiKey_F6, Key::F6 }, KeyPair{ ImGuiKey_F7, Key::F7 },
			KeyPair{ ImGuiKey_Space, Key::Space },
		};

		// "icon  Name###Id" matches both "Name" and "Id".
		bool Matches(std::string_view label, std::string_view name)
		{
			if (label == name)
				return true;
			const size_t mark = label.find("##");
			const std::string_view visible = label.substr(0, mark);
			if (visible == name || (visible.ends_with(name) && visible.size() > name.size() &&
									visible.substr(0, visible.size() - name.size()).ends_with("  ")))
				return true;
			if (mark == std::string_view::npos)
				return false;
			const std::string_view id = label.substr(mark);
			return id.substr(id.starts_with("###") ? 3 : 2) == name;
		}

	}

	TemporaryAssets::TemporaryAssets() : m_Folder("editor")
	{
		FileSystem::SetAssetDirectory({});
		const std::filesystem::path original = FileSystem::GetAssetDirectory();
		std::filesystem::create_directories(m_Folder / "assets");
		for (const char* folder : { "engine", "editor" })
			std::filesystem::create_directory_symlink(original / folder, m_Folder / "assets" / folder);
		FileSystem::SetAssetDirectory(m_Folder / "assets");
	}

	TemporaryAssets::~TemporaryAssets()
	{
		FileSystem::SetAssetDirectory({});
	}

	EditorDriver::EditorDriver(uint32_t width, uint32_t height, Editor::EditorOptions options)
		: m_Application(MakeSpecification(width, height)),
		  m_Editor(m_Application.PushLayer<Editor::EditorLayer>(std::move(options)))
	{
		ImGuiItems::SetRecording(true);
		MoveMouse({ 1.0f, 1.0f });
		RunFrames(4); // Windows need some frames until they have their place.
	}

	void EditorDriver::RunFrames(int count)
	{
		for (int i = 0; i < count; i++)
		{
			ImGuiItems::Clear();
			m_Application.RunFrames(1);
		}
	}

	void EditorDriver::RunSeconds(float seconds)
	{
		const Timer timer;
		while (timer.GetSeconds() < seconds)
			RunFrames(1);
	}

	std::optional<ImGuiItem> EditorDriver::Find(std::string_view name, std::string_view window)
	{
		// The last one is on top, such as a menu that covers a panel.
		std::optional<ImGuiItem> result;
		for (const ImGuiItem& item : ImGuiItems::Get())
		{
			const bool isInWindow = item.Window.starts_with(window);
			if (item.IsVisible() && isInWindow && Matches(item.Label, name))
				result = item;
		}
		return result;
	}

	// ---- Mouse --------------------------------------------------------------------------------

	void EditorDriver::MoveMouse(const glm::vec2& position)
	{
		glfwSetCursorPos(static_cast<GLFWwindow*>(m_Application.GetWindow().GetNativeWindow()), position.x, position.y);
		ImGui::GetIO().AddMousePosEvent(position.x, position.y);
		MouseMovedEvent event(position.x, position.y);
		m_Application.OnEvent(event);
		RunFrames(1);
	}

	void EditorDriver::SetMouseButton(MouseButton button, bool isDown)
	{
		ImGui::GetIO().AddMouseButtonEvent(static_cast<int>(button), isDown);
		if (isDown)
		{
			MouseButtonPressedEvent event(button);
			m_Application.OnEvent(event);
		}
		else
		{
			MouseButtonReleasedEvent event(button);
			m_Application.OnEvent(event);
		}
		RunFrames(1);
	}

	void EditorDriver::ClickAt(const glm::vec2& position, MouseButton button)
	{
		MoveMouse(position);
		RunFrames(1); // Some widgets need to know in the last frame that the mouse is over them.
		// Tests are so fast that two clicks would count as a double click.
		ImGui::GetIO().MouseClickedTime[static_cast<int>(button)] = -1.0e6;
		SetMouseButton(button, true);
		SetMouseButton(button, false);
		RunFrames(2);
	}

	void EditorDriver::Click(std::string_view name, std::string_view window)
	{
		const std::optional<ImGuiItem> item = Find(name, window);
		REQUIRE_MESSAGE(item, "There is no '", std::string(name), "'.");
		ClickAt(item->GetCenter());
	}

	void EditorDriver::DoubleClick(std::string_view name, std::string_view window)
	{
		const std::optional<ImGuiItem> item = Find(name, window);
		REQUIRE_MESSAGE(item, "There is no '", std::string(name), "'.");
		MoveMouse(item->GetCenter());
		RunFrames(1);
		for (int i = 0; i < 2; i++)
		{
			SetMouseButton(MouseButton::Left, true);
			SetMouseButton(MouseButton::Left, false);
		}
		RunFrames(2);
	}

	void EditorDriver::RightClick(std::string_view name, std::string_view window)
	{
		const std::optional<ImGuiItem> item = Find(name, window);
		REQUIRE_MESSAGE(item, "There is no '", std::string(name), "'.");
		ClickAt(item->GetCenter(), MouseButton::Right);
	}

	void EditorDriver::Drag(const glm::vec2& from, const glm::vec2& to, MouseButton button)
	{
		MoveMouse(from);
		RunFrames(1);
		ImGui::GetIO().MouseClickedTime[static_cast<int>(button)] = -1.0e6;
		SetMouseButton(button, true);
		constexpr int steps = 8;
		for (int i = 1; i <= steps; i++)
			MoveMouse(glm::mix(from, to, static_cast<float>(i) / static_cast<float>(steps)));
		RunFrames(1);
		SetMouseButton(button, false);
		RunFrames(2);
	}

	void EditorDriver::Drag(std::string_view from, std::string_view to)
	{
		const std::optional<ImGuiItem> start = Find(from);
		const std::optional<ImGuiItem> end = Find(to);
		REQUIRE_MESSAGE(start, "There is no '", std::string(from), "'.");
		REQUIRE_MESSAGE(end, "There is no '", std::string(to), "'.");
		Drag(start->GetCenter(), end->GetCenter());
	}

	void EditorDriver::Scroll(float steps)
	{
		ImGui::GetIO().AddMouseWheelEvent(0.0f, steps);
		MouseScrolledEvent event(0.0f, steps);
		m_Application.OnEvent(event);
		RunFrames(2);
	}

	// ---- Keyboard -----------------------------------------------------------------------------

	void EditorDriver::SetKey(ImGuiKey key, bool isDown)
	{
		ImGui::GetIO().AddKeyEvent(key, isDown);
		for (const KeyPair& pair : keys)
		{
			if (pair.UI != key)
				continue;
			if (isDown)
			{
				KeyPressedEvent event(pair.Game);
				m_Application.OnEvent(event);
			}
			else
			{
				KeyReleasedEvent event(pair.Game);
				m_Application.OnEvent(event);
			}
		}
		RunFrames(1);
	}

	void EditorDriver::Press(ImGuiKeyChord chord)
	{
		std::vector<ImGuiKey> mods;
		for (const ImGuiKey mod : { ImGuiMod_Ctrl, ImGuiMod_Shift, ImGuiMod_Alt })
		{
			if ((chord & mod) != 0)
				mods.push_back(mod);
		}
		for (const ImGuiKey mod : mods)
			SetKey(mod, true);
		const auto key = static_cast<ImGuiKey>(chord & ~ImGuiMod_Mask_);
		SetKey(key, true);
		SetKey(key, false);
		for (const ImGuiKey mod : mods)
			SetKey(mod, false);
		RunFrames(2);
	}

	void EditorDriver::Type(std::string_view text)
	{
		ImGui::GetIO().AddInputCharactersUTF8(std::string(text).c_str());
		RunFrames(3);
	}

	void EditorDriver::SetNumber(std::string_view name, std::string_view value, std::string_view window)
	{
		DoubleClick(name, window);
		Press(ImGuiMod_Ctrl | ImGuiKey_A);
		Type(value);
		Press(ImGuiKey_Enter);
	}

	// ---- Pictures -----------------------------------------------------------------------------

	glm::vec2 EditorDriver::GetViewportPoint(float x, float y)
	{
		const Editor::ViewportPanel& viewport = m_Editor.GetViewport();
		return viewport.GetOrigin() + viewport.GetSize() * glm::vec2(x, y);
	}

	glm::vec2 EditorDriver::GetScreenPoint(const glm::vec3& position)
	{
		Editor::ViewportPanel& viewport = m_Editor.GetViewport();
		const Editor::EditorCamera& camera = viewport.GetCamera();
		std::optional<glm::vec2> point;
		if (camera.IsFlat)
			point = camera.GetFlatView().WorldToScreen(position, viewport.GetSize());
		else
			point = camera.GetView().WorldToScreen(position, viewport.GetSize());
		REQUIRE_MESSAGE(point, "The point is behind the camera.");
		return viewport.GetOrigin() + *point;
	}

	void EditorDriver::Resize(int width, int height)
	{
		glfwSetWindowSize(static_cast<GLFWwindow*>(m_Application.GetWindow().GetNativeWindow()), width, height);
		RunFrames(3);
	}

	void EditorDriver::CloseWindow()
	{
		WindowCloseEvent event;
		m_Application.OnEvent(event);
		if (m_Application.IsRunning())
			RunFrames(3);
	}

	Entity EditorDriver::Add(std::string_view name)
	{
		Click("Add an entity");
		Click(name);
		const Entity entity = GetDocument().GetSelected();
		REQUIRE(entity);
		REQUIRE(entity.GetName() == name);
		return entity;
	}

	Image EditorDriver::TakePicture()
	{
		RunFrames(1);
		return Device::Get().ReadWindow();
	}

	void EditorDriver::SavePicture(const std::string& name)
	{
		CHECK(TakePicture().SavePng(std::filesystem::path(ENGINE_TEST_DIRECTORY) / "output" / (name + ".png")));
	}

}
