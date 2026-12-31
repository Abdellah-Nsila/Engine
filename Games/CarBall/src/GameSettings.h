// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <filesystem>

namespace CarBall
{

	// What the player chooses in the menus
	struct GameSettings
	{
			int Quality = 1; // Low, medium, high
			bool IsFullscreen = false;

			float Volume = 0.8f;
			float EffectsVolume = 1.0f;
			float MusicVolume = 0.5f;

			// Of the camera behind the car. The angle of view goes from left to right, in degrees.
			float FieldOfView = 110.0f;
			float CameraDistance = 2.7f;
			float CameraHeight = 1.0f;
			float CameraAngle = 4.0f; // Downwards, in degrees
			bool HasCameraShake = true;

			// The last match
			int TeamSize = 1;
			int Skill = 0;
			int Minutes = 5;

			void VisitFields(Engine::FieldVisitor& fields);
			bool operator==(const GameSettings&) const = default;

			// Changes the volumes and the window.
			void Apply() const;
			[[nodiscard]] Engine::RenderSettings GetRenderSettings() const;

			// In the home folder of the user
			[[nodiscard]] static std::filesystem::path GetPath();
			[[nodiscard]] static GameSettings Load(const std::filesystem::path& path);
			void Save(const std::filesystem::path& path);
	};

}
