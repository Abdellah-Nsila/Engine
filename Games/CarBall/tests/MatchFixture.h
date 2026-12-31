// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Match.h"
#include "Stadium.h"

#include "TestGraphics.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace CarBall
{

	constexpr float Step = 1.0f / 120.0f;

	// A match in the real stadium. Nobody watches it.
	class MatchFixture : public Tests::GraphicsFixture
	{
		public:
			void Start(const MatchOptions& options)
			{
				m_Match.reset();
				m_Scene = Engine::CreateScope<Engine::Scene>();
				REQUIRE(CreateStadium(*m_Scene));
				m_Match = Engine::CreateScope<Match>(*m_Scene, options);
			}

			void Run(float seconds, const std::function<void()>& check = {})
			{
				const int count = static_cast<int>(std::lround(seconds / Step));
				for (int i = 0; i < count; i++)
				{
					m_Match->Update(Step);
					m_Scene->FixedUpdate(Step);
					for (const MatchEvent& event : m_Match->TakeEvents())
						m_Events.push_back(event);
					if (check)
						check();
				}
			}

			// Without anybody in the way, and after the countdown
			void StartEmpty(const MatchOptions& options)
			{
				Start(options);
				Run(3.05f);
				for (size_t i = 0; i < m_Match->GetPlayers().size(); i++)
					Move(i, { 30.0f, static_cast<float>(i) * 4.0f - 10.0f }, { 0.0f, 0.0f, -1.0f });
			}

			void Move(size_t player, const glm::vec2& position, const glm::vec3& direction, float boost = 0.0f)
			{
				Engine::Entity car = m_Match->GetPlayers()[player].Car;
				car.Get<CarComponent>().Reset(car, position, direction, boost);
			}

			CarComponent& GetCar(size_t player) { return m_Match->GetPlayers()[player].Car.Get<CarComponent>(); }
			Engine::RigidBodyComponent& GetBody(size_t player)
			{
				return m_Match->GetPlayers()[player].Car.Get<Engine::RigidBodyComponent>();
			}
			glm::vec3 GetPosition(size_t player) { return m_Match->GetPlayers()[player].Car.GetTransform().Position; }
			glm::vec3 GetBall() { return m_Match->GetBall().GetTransform().Position; }

			long Count(MatchEvent::Kind type)
			{
				return std::ranges::count_if(m_Events, [&](const MatchEvent& event) { return event.Type == type; });
			}

			Engine::Scope<Engine::Scene> m_Scene;
			Engine::Scope<Match> m_Match;
			std::vector<MatchEvent> m_Events;
	};

}
