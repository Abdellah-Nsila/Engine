// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "GameSettings.h"

#include <Engine/Core/Platform.h>

#include <algorithm>

using namespace Engine;

namespace Wickling
{

	void GameSettings::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("IsFullscreen", IsFullscreen);
		fields.Visit("HasVSync", HasVSync);
		fields.Visit("Brightness", Brightness);
		fields.Visit("Volume", Volume);
		fields.Visit("EffectsVolume", EffectsVolume);
		fields.Visit("MusicVolume", MusicVolume);
		fields.Visit("HasCameraShake", HasCameraShake);
		fields.Visit("HasHints", HasHints);
		fields.Visit("ShowsTime", ShowsTime);
		for (size_t i = 0; i < ActionCount; i++)
			fields.Visit(std::format("Key {}", GetInfo(static_cast<Action>(i)).Name), Bindings.Keys[i]);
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
		if (window.IsVSync() != HasVSync)
			window.SetVSync(HasVSync);
	}

	GameSettings GameSettings::Load(const std::filesystem::path& folder)
	{
		GameSettings settings;
		const std::filesystem::path path = folder / "settings.yaml";
		if (!folder.empty() && std::filesystem::exists(path))
			LoadFields(path, settings);
		// People can edit the file.
		settings.Brightness = std::clamp(settings.Brightness, 0.6f, 1.6f);
		for (float* volume : { &settings.Volume, &settings.EffectsVolume, &settings.MusicVolume })
			*volume = std::clamp(*volume, 0.0f, 1.0f);
		for (const int key : settings.Bindings.Keys)
			if (key < static_cast<int>(Key::Space) || key > static_cast<int>(Key::Menu) ||
				std::ranges::count(settings.Bindings.Keys, key) != 1)
			{
				settings.Bindings = {};
				break;
			}
		return settings;
	}

	void GameSettings::Save(const std::filesystem::path& folder)
	{
		if (!folder.empty())
			SaveFields(folder / "settings.yaml", *this);
	}

	SaveGames::SaveGames(std::filesystem::path folder) : m_Folder(std::move(folder))
	{
		for (int i = 0; i < Count; i++)
		{
			Progress progress;
			if (!m_Folder.empty() && std::filesystem::exists(GetPath(i)) && LoadFields(GetPath(i), progress))
				m_Games[static_cast<size_t>(i)] = progress;
		}
	}

	std::filesystem::path SaveGames::GetPath(int slot) const
	{
		return m_Folder / std::format("game{}.yaml", slot + 1);
	}

	std::filesystem::path SaveGames::GetFolder()
	{
		return Platform::GetSettingsDirectory("Wickling");
	}

	void SaveGames::Set(int slot, const Progress& progress)
	{
		Progress copy = progress;
		if (!m_Folder.empty())
			SaveFields(GetPath(slot), copy);
		m_Games[static_cast<size_t>(slot)] = std::move(copy);
	}

	void SaveGames::Clear(int slot)
	{
		m_Games[static_cast<size_t>(slot)].reset();
		std::error_code error;
		if (!m_Folder.empty())
			std::filesystem::remove(GetPath(slot), error);
	}

}
