// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Ball.h"

#include <span>

namespace CarBall
{

	struct PadState
	{
			glm::vec2 Position = { 0.0f, 0.0f };
			bool IsLarge = false;
			float TimeToReturn = 0.0f; // 0 while it is there
	};

	// What a bot sees. It gets nothing that a player would not know.
	struct BotView
	{
			const CarComponent& Car;
			const Engine::TransformComponent& Place;
			const Engine::RigidBodyComponent& Body;
			std::span<const BallState> Ball; // The way of the ball, see Predict
			std::span<const PadState> Pads;
			bool IsKickoff = false;
			bool IsFirst = true; // Nobody in its team is faster at the ball.
	};

	// Plays like a person: it only presses buttons. Everything follows from three questions: when can
	// I be at the ball, where do I want to push it, and is my own goal safe?
	class Bot
	{
		public:
			// The skill goes from 0 to 2.
			explicit Bot(int skill = 1, uint64_t seed = 1) : m_Skill(skill), m_Random(seed) {}

			[[nodiscard]] CarControls Think(const BotView& view, float time);
			// Forgets what it was doing, for a kickoff.
			void Reset();

			// The seconds that a car needs for a distance in meters
			[[nodiscard]] static float GetTravelTime(float distance, float speed, float boost);
			// A quick guess for everybody, to find out who should go to the ball
			[[nodiscard]] static float GetTimeToBall(
				const CarComponent& car, const Engine::TransformComponent& place,
				const Engine::RigidBodyComponent& body, std::span<const BallState> ball);

		private:
			struct Goal
			{
					glm::vec3 Target = { 0.0f, 0.0f, 0.0f };
					float Speed = 14.0f;
					bool MayBoost = false;
			};

			[[nodiscard]] static const PadState* FindPadOnTheWay(const BotView& view, const glm::vec3& target);
			[[nodiscard]] Goal Attack(const BotView& view);
			[[nodiscard]] Goal Defend(const BotView& view);
			[[nodiscard]] CarControls Drive(const BotView& view, const Goal& goal, float time);
			[[nodiscard]] CarControls Fly(const BotView& view);
			[[nodiscard]] CarControls Dodge(const BotView& view, float time);
			void StartDodge(const glm::vec3& target, float holdTime);

			int m_Skill;
			Engine::Random m_Random;
			float m_TimeToChange = 0.0f;
			float m_AimError = 0.0f;
			float m_StuckTime = 0.0f;
			float m_ReverseTime = 0.0f;
			float m_TimeSinceDodge = 10.0f;
			float m_JumpTimer = 0.0f; // To get off the roof

			bool m_IsDodging = false;
			float m_DodgeClock = 0.0f;
			float m_DodgeHold = 0.0f;
			glm::vec3 m_DodgeTarget = { 0.0f, 0.0f, 0.0f };
	};

}
