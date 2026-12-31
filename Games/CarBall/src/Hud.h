// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Match.h"

#include <string>
#include <vector>

namespace CarBall
{

	// What one person sees on top of the scene: the score, the clock, the boost and messages.
	class Hud
	{
		public:
			// -1 for somebody who only watches
			explicit Hud(int human = -1) : m_Human(human) {}

			void Handle(const MatchEvent& event, const Match& match);
			void Update(float time);
			// Fills the current part of the canvas.
			void Draw(
				Engine::UiCanvas& canvas, const Match& match, const Engine::Camera& camera, bool followsBall) const;

			// The players with their points, the best one first
			static void DrawTable(Engine::UiCanvas& canvas, const Match& match, const glm::vec2& center);

		private:
			struct Points
			{
					std::string Text;
					int Count;
					float Age;
			};

			void DrawScore(Engine::UiCanvas& canvas, const Match& match) const;
			void DrawBoost(Engine::UiCanvas& canvas, const CarComponent& car, Team side) const;
			void DrawNames(
				Engine::UiCanvas& canvas, const Match& match, const Engine::Camera& camera, int ownPlayer) const;
			void DrawBallArrow(Engine::UiCanvas& canvas, const Match& match, const Engine::Camera& camera) const;
			void DrawMessages(Engine::UiCanvas& canvas, const Match& match) const;

			int m_Human;
			std::vector<Points> m_Points;
			float m_TimeSinceStart = 10.0f;
			float m_TimeSinceOvertime = 10.0f;
			float m_TimeSincePad = 10.0f;
			bool m_IsFirstCountdown = true;
	};

}
