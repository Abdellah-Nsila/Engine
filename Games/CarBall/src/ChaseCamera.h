// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Ball.h"
#include "GameSettings.h"

namespace CarBall
{

	// Follows a car. It looks at the ball, or where the car drives.
	class ChaseCamera
	{
		public:
			struct Target
			{
					glm::mat4 Car; // Where the car is drawn
					glm::vec3 Velocity;
					glm::vec3 Ball;
					bool IsOnGround;
			};

			bool FollowsBall = true;

			// Jumps to its place with the next update.
			void Reset() { m_IsNew = true; }
			// From 0 to 1
			void Shake(float strength) { m_Shake = std::min(m_Shake + strength, 1.0f); }
			void Update(const Target& target, const GameSettings& settings, float aspectRatio, float time);

			[[nodiscard]] const Engine::Camera& GetCamera() const { return m_Camera; }

		private:
			Engine::Camera m_Camera;
			glm::vec3 m_Direction = { 0.0f, 0.0f, -1.0f }; // In which it looks at the car
			glm::vec3 m_Heading = { 0.0f, 0.0f, -1.0f }; // Of the car, without its jumps
			float m_Distance = 0.0f; // It stays behind a little when the car gets faster.
			float m_BallPart = 1.0f; // 0 looks ahead and 1 at the ball.
			float m_Shake = 0.0f;
			float m_Time = 0.0f;
			bool m_IsNew = true;
	};

}
