// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Match.h"

namespace CarBall
{

	// Everything that people hear of a match.
	class MatchSounds
	{
		public:
			MatchSounds(Engine::Scene& scene, const Match& match);
			~MatchSounds();
			MatchSounds(const MatchSounds&) = delete;
			MatchSounds& operator=(const MatchSounds&) = delete;

			void Handle(const MatchEvent& event);
			// Before every update of the scene
			void Update(float time);

			// Starts to load all of them, so none is late.
			static void Preload();

		private:
			struct CarSounds
			{
					Engine::Entity Motor;
					Engine::Entity Boost;
					Engine::Entity Drift;
					int JumpCount = 0;
					int DodgeCount = 0;
					bool WasSupersonic = false;
			};

			Engine::Scene& m_Scene;
			const Match& m_Match;
			std::vector<CarSounds> m_Cars;
			Engine::PlayingSound m_Crowd;
			float m_Excitement = 0.0f; // Of the crowd, from 0 to 1
	};

}
