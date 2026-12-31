// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "PlayerInput.h"
#include "World.h"

#include <filesystem>

namespace Wickling
{

	// What the player chooses in the menus
	struct GameSettings
	{
			bool IsFullscreen = false;
			bool HasVSync = true;
			float Brightness = 1.0f;
			float Volume = 0.8f;
			float EffectsVolume = 1.0f;
			float MusicVolume = 0.6f;
			bool HasCameraShake = true;
			bool HasHints = true;
			bool ShowsTime = false;
			KeyBindings Bindings;

			void VisitFields(Engine::FieldVisitor& fields);
			bool operator==(const GameSettings&) const = default;

			// Changes the volumes and the window.
			void Apply() const;

			[[nodiscard]] static GameSettings Load(const std::filesystem::path& folder);
			void Save(const std::filesystem::path& folder);
	};

	// The four games that somebody can have at the same time. An empty folder saves nothing.
	class SaveGames
	{
		public:
			static constexpr int Count = 4;

			explicit SaveGames(std::filesystem::path folder = {});

			// Nothing if nobody has played there
			[[nodiscard]] const std::optional<Progress>& Get(int slot) const { return m_Games[size_t(slot)]; }
			void Set(int slot, const Progress& progress);
			void Clear(int slot);

			// In the home folder of the user
			[[nodiscard]] static std::filesystem::path GetFolder();

		private:
			[[nodiscard]] std::filesystem::path GetPath(int slot) const;

			std::filesystem::path m_Folder;
			std::array<std::optional<Progress>, Count> m_Games;
	};

}
