// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "GameSettings.h"

#include <Engine/Core/Platform.h>

#include <algorithm>

using namespace Engine;

namespace CarBall
{

	void GameSettings::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Quality", Quality);
		fields.Visit("IsFullscreen", IsFullscreen);
		fields.Visit("Volume", Volume);
		fields.Visit("EffectsVolume", EffectsVolume);
		fields.Visit("MusicVolume", MusicVolume);
		fields.Visit("FieldOfView", FieldOfView);
		fields.Visit("CameraDistance", CameraDistance);
		fields.Visit("CameraHeight", CameraHeight);
		fields.Visit("CameraAngle", CameraAngle);
		fields.Visit("HasCameraShake", HasCameraShake);
		fields.Visit("TeamSize", TeamSize);
		fields.Visit("Skill", Skill);
		fields.Visit("Minutes", Minutes);
	}

	void GameSettings::Apply() const
	{
		Audio::SetVolume(Volume);
		Audio::SetVolume(SoundGroup::Effects, EffectsVolume);
		Audio::SetVolume(SoundGroup::Menu, EffectsVolume);
		Audio::SetVolume(SoundGroup::Music, MusicVolume);
		Window& window = Application::Get().GetWindow();
		if (window.IsFullscreen() != IsFullscreen)
			window.SetFullscreen(IsFullscreen);
	}

	RenderSettings GameSettings::GetRenderSettings() const
	{
		RenderSettings settings = Quality == 0	 ? RenderSettings::Low()
								  : Quality == 1 ? RenderSettings::Medium()
												 : RenderSettings::High();
		// Cars and the ball are the only things with a shadow, and all of them are close.
		settings.ShadowDistance = 70.0f;
		return settings;
	}

	std::filesystem::path GameSettings::GetPath()
	{
		const std::filesystem::path directory = Platform::GetSettingsDirectory("CarBall");
		return directory.empty() ? directory : directory / "settings.yaml";
	}

	GameSettings GameSettings::Load(const std::filesystem::path& path)
	{
		GameSettings settings;
		if (!path.empty() && std::filesystem::exists(path))
			LoadFields(path, settings);
		// People can edit the file.
		settings.Quality = std::clamp(settings.Quality, 0, 2);
		settings.Volume = std::clamp(settings.Volume, 0.0f, 1.0f);
		settings.EffectsVolume = std::clamp(settings.EffectsVolume, 0.0f, 1.0f);
		settings.MusicVolume = std::clamp(settings.MusicVolume, 0.0f, 1.0f);
		settings.FieldOfView = std::clamp(settings.FieldOfView, 70.0f, 120.0f);
		settings.CameraDistance = std::clamp(settings.CameraDistance, 1.8f, 4.5f);
		settings.CameraHeight = std::clamp(settings.CameraHeight, 0.4f, 2.0f);
		settings.CameraAngle = std::clamp(settings.CameraAngle, 0.0f, 15.0f);
		settings.TeamSize = std::clamp(settings.TeamSize, 1, 3);
		settings.Skill = std::clamp(settings.Skill, 0, 2);
		settings.Minutes = std::clamp(settings.Minutes, 1, 10);
		return settings;
	}

	void GameSettings::Save(const std::filesystem::path& path)
	{
		if (!path.empty())
			SaveFields(path, *this);
	}

}
