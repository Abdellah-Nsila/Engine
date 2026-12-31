// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "EditorLayer.h"
#include "TestFiles.h"

#include <Engine.h>
#include <Engine/ImGui/ImGuiItems.h>

#include <imgui.h>

#include <optional>
#include <string>
#include <string_view>

namespace Tests
{

	// Its own asset folder, so a test can create and delete files.
	class TemporaryAssets
	{
		public:
			TemporaryAssets();
			~TemporaryAssets();

			[[nodiscard]] std::filesystem::path GetPath(std::string_view name) const { return m_Folder / name; }

		private:
			TemporaryFolder m_Folder;
	};

	// Uses the editor like a person, but without a window: it finds things by their names, moves
	// the mouse and presses keys.
	class EditorDriver
	{
		public:
			explicit EditorDriver(
				uint32_t width = 1280, uint32_t height = 720, Editor::EditorOptions options = { .KeepsFiles = false });

			// For the program, 1/60 second passes in every frame.
			void RunFrames(int count = 3);
			// Real seconds, for things that work in the background. There are many frames in one.
			void RunSeconds(float seconds);

			// The name is the text of a button or a menu, the tooltip of an icon, or the name of a field.
			// Panels can have fields with the same name, so the second argument can name the window or
			// the beginning of its name.
			[[nodiscard]] std::optional<Engine::ImGuiItem> Find(std::string_view name, std::string_view window = {});
			[[nodiscard]] bool Has(std::string_view name, std::string_view window = {})
			{
				return Find(name, window).has_value();
			}

			void MoveMouse(const glm::vec2& position);
			void SetMouseButton(Engine::MouseButton button, bool isDown);
			void Click(std::string_view name, std::string_view window = {});
			void DoubleClick(std::string_view name, std::string_view window = {});
			void RightClick(std::string_view name, std::string_view window = {});
			void ClickAt(const glm::vec2& position, Engine::MouseButton button = Engine::MouseButton::Left);
			void Drag(
				const glm::vec2& from, const glm::vec2& to, Engine::MouseButton button = Engine::MouseButton::Left);
			void Drag(std::string_view from, std::string_view to);
			void Scroll(float steps);

			void Press(ImGuiKeyChord keys);
			void SetKey(ImGuiKey key, bool isDown);
			void Type(std::string_view text);
			// Double-clicks on a number and types another one.
			void SetNumber(std::string_view name, std::string_view value, std::string_view window = {});

			// A position in the picture of the viewport, from 0 to 1.
			[[nodiscard]] glm::vec2 GetViewportPoint(float x, float y);
			// Where a point of the scene is in the window
			[[nodiscard]] glm::vec2 GetScreenPoint(const glm::vec3& position);

			void Resize(int width, int height);
			// Like the button at the corner of the window
			void CloseWindow();
			// Adds one of the templates with the menu of the scene tree.
			Engine::Entity Add(std::string_view name);

			[[nodiscard]] Editor::Document& GetDocument() { return m_Editor.GetDocument(); }
			[[nodiscard]] Editor::EditorLayer& GetEditor() { return m_Editor; }
			[[nodiscard]] Engine::Application& GetApplication() { return m_Application; }

			[[nodiscard]] Engine::Image TakePicture();
			// Saves a picture to Tests/output for people. Nothing compares it.
			void SavePicture(const std::string& name);

		private:
			Engine::Application m_Application;
			Editor::EditorLayer& m_Editor;
	};

}
