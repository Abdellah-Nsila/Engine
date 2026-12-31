// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Windows.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

#include <imgui.h>

#include <algorithm>
#include <array>

using namespace Engine;

namespace Editor
{

	namespace
	{

		// In the middle, and never larger than the main window
		bool BeginWindow(const char* name, bool& isOpen, const ImVec2& size, ImGuiWindowFlags flags = 0)
		{
			const ImGuiViewport& viewport = *ImGui::GetMainViewport();
			const ImVec2 most = { viewport.WorkSize.x * 0.95f, viewport.WorkSize.y * 0.95f };
			ImGui::SetNextWindowSizeConstraints({ 0.0f, 0.0f }, most);
			ImGui::SetNextWindowSize({ Theme::Scaled(size.x), Theme::Scaled(size.y) }, ImGuiCond_Appearing);
			ImGui::SetNextWindowPos(viewport.GetCenter(), ImGuiCond_Appearing, { 0.5f, 0.5f });
			const bool isVisible = ImGui::Begin(
				name, &isOpen,
				flags | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
			if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive() &&
				ImGui::IsKeyPressed(ImGuiKey_Escape, false))
				isOpen = false;
			return isVisible;
		}

		void DrawTheme(EditorSettings& settings)
		{
			const float width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemInnerSpacing.x) * 0.5f;
			const auto add = [&](const char* label, ThemeType type)
			{
				const bool isActive = settings.Theme == type;
				ImGui::PushStyleColor(
					ImGuiCol_Button,
					isActive ? Theme::GetColors().Selection : ImGui::GetStyleColorVec4(ImGuiCol_Button));
				if (ImGui::Button(label, { width, 0.0f }))
					settings.Theme = type;
				ImGui::PopStyleColor();
			};
			add(std::format("{}  Dark###Dark", Icon::Moon).c_str(), ThemeType::Dark);
			ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
			add(std::format("{}  Light###Light", Icon::Sun).c_str(), ThemeType::Light);
		}

		void DrawAccentColor(EditorSettings& settings)
		{
			struct Preset
			{
					const char* Name;
					uint32_t Value;
			};
			constexpr std::array presets = { Preset{ "Orange", 0xF58A1F }, Preset{ "Blue", 0x4C8DF6 },
											 Preset{ "Green", 0x3FA66B }, Preset{ "Purple", 0x9A6BE8 },
											 Preset{ "Red", 0xE2574C } };
			const float size = ImGui::GetFrameHeight();
			for (const Preset& preset : presets)
			{
				const glm::vec3 color = Color::Hex(preset.Value);
				const glm::vec3 shown = Color::LinearToSrgb(color);
				const ImVec2 start = ImGui::GetCursorScreenPos();
				if (ImGui::ColorButton(
						preset.Name, { shown.x, shown.y, shown.z, 1.0f }, ImGuiColorEditFlags_NoTooltip,
						{ size, size }))
					settings.AccentColor = color;
				ImGui::SetItemTooltip("%s", preset.Name);
				if (glm::distance(settings.AccentColor, color) < 0.001f)
				{
					const ImVec2 mark = ImGui::CalcTextSize(Icon::Check);
					ImGui::GetWindowDrawList()->AddText(
						{ start.x + (size - mark.x) * 0.5f, start.y + (size - mark.y) * 0.5f }, IM_COL32_WHITE,
						Icon::Check);
				}
				ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
			}
			glm::vec3 custom = Color::LinearToSrgb(settings.AccentColor);
			if (ImGui::ColorEdit3("##Accent color", &custom.x, ImGuiColorEditFlags_NoInputs))
				settings.AccentColor = Color::SrgbToLinear(custom);
			ImGui::SetItemTooltip("Any other color");
		}

		void DrawScale(EditorSettings& settings)
		{
			// Fixed steps, because a slider would change its size while somebody drags it.
			constexpr std::array percents = { 75, 90, 100, 110, 125, 150, 175, 200 };
			const std::string current = std::format("{:.0f}%", settings.Scale * 100.0f);
			if (!ImGui::BeginCombo("##Size of texts", current.c_str()))
				return;
			for (const int percent : percents)
			{
				const float scale = static_cast<float>(percent) / 100.0f;
				if (ImGui::Selectable(std::format("{}%", percent).c_str(), std::abs(settings.Scale - scale) < 0.001f))
					settings.Scale = scale;
			}
			ImGui::EndCombo();
		}

	}

	void Windows::DrawSettings(EditorSettings& settings, bool& isOpen)
	{
		if (!isOpen)
			return;
		if (!BeginWindow("Settings", isOpen, { 460.0f, 560.0f }))
		{
			ImGui::End();
			return;
		}
		constexpr ImGuiSliderFlags clamp = ImGuiSliderFlags_AlwaysClamp;

		ImGui::SeparatorText("Look");
		if (Widgets::BeginFields("Look"))
		{
			Widgets::FieldName("Theme");
			DrawTheme(settings);
			Widgets::FieldName("Accent color");
			DrawAccentColor(settings);
			Widgets::FieldName("Size of texts");
			DrawScale(settings);
			Widgets::EndFields();
		}

		ImGui::SeparatorText("Viewport");
		if (Widgets::BeginFields("Viewport"))
		{
			Widgets::FieldName("Quality", "Low is the fastest.");
			int quality = static_cast<int>(settings.Quality);
			if (ImGui::Combo("##Quality", &quality, "Low\0Medium\0High\0"))
				settings.Quality = static_cast<ViewQuality>(quality);
			Widgets::FieldName("Grid");
			ImGui::Checkbox("##Grid", &settings.ShowsGrid);
			Widgets::FieldName("Icons", "Of lights and cameras");
			ImGui::Checkbox("##Icons", &settings.ShowsIcons);
			Widgets::FieldName("Flight speed", "The wheel changes it too, while the camera flies.");
			ImGui::DragFloat("##Flight speed", &settings.CameraSpeed, 0.1f, 0.1f, 500.0f, "%.1f m/s", clamp);
			Widgets::FieldName("Mouse speed");
			ImGui::DragFloat("##Mouse speed", &settings.MouseSpeed, 0.01f, 0.1f, 5.0f, "%.2f", clamp);
			Widgets::FieldName("Mouse up looks down");
			ImGui::Checkbox("##Mouse up looks down", &settings.IsMouseInverted);
			Widgets::EndFields();
		}

		ImGui::SeparatorText("Steps");
		if (Widgets::BeginFields("Steps"))
		{
			Widgets::FieldName("Use steps", "Hold Ctrl to do the opposite.");
			ImGui::Checkbox("##Use steps", &settings.Snaps);
			Widgets::FieldName("Move");
			ImGui::DragFloat("##Move", &settings.MoveStep, 0.05f, 0.01f, 100.0f, "%.2f m", clamp);
			Widgets::FieldName("Rotate");
			ImGui::DragFloat("##Rotate", &settings.RotateStep, 0.5f, 1.0f, 90.0f, "%.0f°", clamp);
			Widgets::FieldName("Scale");
			ImGui::DragFloat("##Scale", &settings.ScaleStep, 0.01f, 0.01f, 10.0f, "%.2f", clamp);
			Widgets::EndFields();
		}

		ImGui::SeparatorText("Program");
		if (Widgets::BeginFields("Program"))
		{
			Widgets::FieldName("Open the last scene", "When the editor starts");
			ImGui::Checkbox("##Open the last scene", &settings.OpensLastScene);
			Widgets::FieldName("Save power", "The editor draws less often while nothing happens.");
			ImGui::Checkbox("##Save power", &settings.SavesPowerWhenIdle);
			Widgets::EndFields();
		}
		ImGui::Spacing();
		if (ImGui::Button("Use the default settings"))
		{
			// The list of scenes and the open panels are no settings in the eyes of the user.
			EditorSettings defaults;
			defaults.RecentScenes = settings.RecentScenes;
			defaults.ShowsSceneTree = settings.ShowsSceneTree;
			defaults.ShowsInspector = settings.ShowsInspector;
			defaults.ShowsAssets = settings.ShowsAssets;
			defaults.ShowsLog = settings.ShowsLog;
			settings = defaults;
		}
		ImGui::End();
	}

	void Windows::DrawShortcuts(bool& isOpen)
	{
		if (!isOpen)
			return;
		struct Shortcut
		{
				const char* Keys;
				const char* Meaning; // Null starts a new part with the name in Keys.
		};
		constexpr std::array shortcuts = {
			Shortcut{ "Camera", nullptr },
			Shortcut{ "Right mouse button", "Look around" },
			Shortcut{ "... with W A S D", "Fly. Q and E go down and up, Shift is faster." },
			Shortcut{ "Middle mouse button", "Move sideways" },
			Shortcut{ "Alt + left button", "Turn around the center" },
			Shortcut{ "Wheel", "Closer or farther" },
			Shortcut{ "F", "Look at the selection" },
			Shortcut{ "Tools", nullptr },
			Shortcut{ "Q  W  E  R", "Select, move, rotate, scale" },
			Shortcut{ "Ctrl while moving", "Move in steps" },
			Shortcut{ "Scene", nullptr },
			Shortcut{ "Ctrl+S  Ctrl+Shift+S", "Save, save as" },
			Shortcut{ "Ctrl+N  Ctrl+O", "New scene, open a scene" },
			Shortcut{ "Ctrl+Z  Ctrl+Y", "Undo, redo" },
			Shortcut{ "Ctrl+D", "Duplicate" },
			Shortcut{ "Ctrl+C  Ctrl+X  Ctrl+V", "Copy, cut, paste" },
			Shortcut{ "F2  Del", "Rename, delete" },
			Shortcut{ "Game", nullptr },
			Shortcut{ "F5", "Play or stop" },
			Shortcut{ "F6", "Pause. This also gives the mouse back." },
			Shortcut{ "F7", "One step, while the game is paused" },
		};
		if (BeginWindow("Shortcuts", isOpen, { 440.0f, 540.0f }))
		{
			bool isInTable = false;
			for (const Shortcut& shortcut : shortcuts)
			{
				if (!shortcut.Meaning)
				{
					if (isInTable)
						ImGui::EndTable();
					ImGui::SeparatorText(shortcut.Keys);
					isInTable = ImGui::BeginTable(shortcut.Keys, 2);
					if (isInTable)
						ImGui::TableSetupColumn("Keys", ImGuiTableColumnFlags_WidthFixed, Theme::Scaled(170.0f));
					continue;
				}
				if (!isInTable)
					continue;
				ImGui::TableNextColumn();
				Widgets::TextDim(shortcut.Keys);
				ImGui::TableNextColumn();
				ImGui::TextWrapped("%s", shortcut.Meaning);
			}
			if (isInTable)
				ImGui::EndTable();
		}
		ImGui::End();
	}

	void Windows::DrawAbout(const Ref<Texture>& logo, bool& isOpen)
	{
		if (!isOpen)
			return;
		if (BeginWindow("About", isOpen, { 340.0f, 300.0f }, ImGuiWindowFlags_NoResize))
		{
			const auto center = [](float width) { ImGui::SetCursorPosX((ImGui::GetWindowWidth() - width) * 0.5f); };
			const auto addLine = [&](const std::string& text)
			{
				center(ImGui::CalcTextSize(text.c_str()).x);
				Widgets::TextDim(text.c_str());
			};
			const float size = Theme::Scaled(96.0f);
			ImGui::Spacing();
			center(size);
			if (logo)
				ImGui::Image(static_cast<ImTextureID>(logo->GetNativeHandle()), { size, size });
			ImGui::PushFont(nullptr, FontSize::Large);
			center(ImGui::CalcTextSize("Engine Editor").x);
			ImGui::TextUnformatted("Engine Editor");
			ImGui::PopFont();
			addLine("For 3D and 2D games in C++");
			ImGui::Spacing();
			addLine("Dear ImGui " IMGUI_VERSION ", ImGuizmo, Lucide icons");
			addLine("Licenses: docs/DEPENDENCIES.md");
			addLine("and assets/CREDITS.md");
		}
		ImGui::End();
	}

}
