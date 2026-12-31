// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{

	enum class ThemeType : uint8_t
	{
		Dark,
		Light
	};

	enum class ViewQuality : uint8_t
	{
		Low,
		Medium,
		High
	};

	// What the user can choose. It is saved next to the assets, in the folder ".editor".
	struct EditorSettings
	{
			ThemeType Theme = ThemeType::Dark;
			glm::vec3 AccentColor = Engine::Color::Hex(0xF58A1F);
			float Scale = 1.0f; // Of texts and buttons

			ViewQuality Quality = ViewQuality::Medium;
			bool ShowsGrid = true;
			bool ShowsIcons = true; // Of lights and cameras in the viewport
			bool ShowsColliders = false; // All of them, and not only those of the selection
			float CameraSpeed = 8.0f; // Meters per second
			float MouseSpeed = 1.0f;
			bool IsMouseInverted = false;

			bool Snaps = false;
			float MoveStep = 0.5f;
			float RotateStep = 15.0f; // Degrees
			float ScaleStep = 0.1f;

			bool OpensLastScene = true;
			bool SavesPowerWhenIdle = true;
			std::vector<std::string> RecentScenes; // The newest first

			bool ShowsSceneTree = true;
			bool ShowsInspector = true;
			bool ShowsAssets = true;
			bool ShowsLog = true;

			void VisitFields(Engine::FieldVisitor& fields);
			bool operator==(const EditorSettings&) const = default;

			void AddRecentScene(const std::string& name);
			[[nodiscard]] Engine::RenderSettings GetRenderSettings() const;

			// The folder for settings, the window layout and unsaved scenes
			[[nodiscard]] static std::filesystem::path GetFolder();
	};

}
