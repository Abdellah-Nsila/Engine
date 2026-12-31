// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "World.h"

namespace Wickling
{

	// Everything that people hear. It stays when the room changes, so music goes on.
	class WorldSounds
	{
		public:
			WorldSounds() = default;
			~WorldSounds();
			WorldSounds(const WorldSounds&) = delete;
			WorldSounds& operator=(const WorldSounds&) = delete;

			void Handle(const WorldEvent& event, const World& world);
			void Update(const World& world, float time);

			// Starts to load all of them, so none is late.
			static void Preload();
			// For the menu
			static void PlayMenu(std::string_view name);

		private:
			void PlayMusic(std::string_view name);
			void PlayOneOf(std::string_view name, int count, const glm::vec2& position, float volume);

			Engine::PlayingSound m_Music;
			Engine::PlayingSound m_Ambience;
			Engine::PlayingSound m_Charge; // While the hero heals
			Engine::PlayingSound m_Slide;
			std::string m_MusicName;
			float m_StepWay = 0.0f; // Meters since the last footstep
			Engine::Random m_Random;
	};

}
