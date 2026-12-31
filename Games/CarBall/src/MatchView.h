// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Match.h"

namespace CarBall
{

	// The colors of the players. Everybody in a team has another shade.
	[[nodiscard]] glm::vec4 GetTeamColor(Team team);
	[[nodiscard]] glm::vec4 GetCarColor(Team team, int number);

	// Everything that people see of a match: the models of the cars and the ball, the pads, flames,
	// smoke, explosions and the crowd. It changes nothing in the game.
	class MatchView
	{
		public:
			// The stadium must already be in the scene.
			MatchView(Engine::Scene& scene, const Match& match);

			void Handle(const MatchEvent& event);
			// Before every update of the scene
			void Update(float time);

		private:
			struct CarParts
			{
					Engine::Entity Model;
					std::array<Engine::Entity, 4> Wheels;
					Engine::Entity Flame;
					Engine::Entity Light;
					std::array<Engine::Entity, 2> Trails; // At the back wheels: smoke, and light at full speed
					std::array<Engine::Entity, 2> Smoke;
					int JumpCount = 0;
					bool WasOnGround = true;
			};
			struct PadParts
			{
					Engine::Entity Glow;
					float Size = 1.0f;
			};

			void CreateMaterials();
			void CreateLight();
			CarParts CreateCarParts(const Player& player, int number);
			void CreateBallParts();
			void CreatePads();
			void UpdateCar(const Player& player, CarParts& parts, float time);
			void UpdateBall(float time);
			void UpdatePads(float time);
			void UpdateCrowd();

			void AddSparks(const glm::vec3& position, int count, float speed, const glm::vec4& color);
			void AddDust(const glm::vec3& position, int count);
			void AddExplosion(const glm::vec3& position, const glm::vec4& color, float size);

			Engine::Scene& m_Scene;
			const Match& m_Match;
			std::vector<CarParts> m_Cars;
			std::array<PadParts, Field::PadCount> m_Pads;
			std::array<Engine::Entity, 4> m_Crowd;
			Engine::Entity m_BallTrail;
			Engine::Entity m_BallMarker; // On the ground below the ball
			glm::vec4 m_BallColor = { 1.0f, 1.0f, 1.0f, 1.0f }; // Of the last team that touched it
			float m_Time = 0.0f;
			float m_Joy = 0.0f; // Of the crowd, from 0 to 1
	};

}
