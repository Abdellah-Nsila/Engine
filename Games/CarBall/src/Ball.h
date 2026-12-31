// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Car.h"

#include <span>

namespace CarBall
{

	struct BallComponent
	{
			static constexpr float Radius = 0.9275f;
			static constexpr float Mass = CarComponent::Mass / 6.0f;
			static constexpr float MaxSpeed = 60.0f;
			static constexpr float MaxTurnSpeed = 6.0f;
			static constexpr float Drag = 0.03f;

			bool IsFrozen = false; // Before the kickoff and after a goal
			glm::vec3 AddedVelocity = { 0.0f, 0.0f, 0.0f }; // Added after the next step: hits

			void Reset(Engine::Entity entity, const glm::vec3& position, const glm::vec3& velocity = glm::vec3(0.0f));
			void Step(Engine::Entity entity);
	};

	Engine::Entity CreateBall(Engine::Scene& scene);

	// From the surface of the ball to the box of the car. Below 0 if they overlap.
	[[nodiscard]] float GetDistanceToCar(const glm::vec3& ball, const Engine::TransformComponent& car);
	// A car hits the ball harder than physics alone would. This is the speed that the ball gets on top.
	[[nodiscard]] glm::vec3 GetExtraHit(const glm::vec3& way, const glm::vec3& speed, const glm::vec3& forward);

	// Where the ball will be if nobody touches it, for the bots.
	struct BallState
	{
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Velocity = { 0.0f, 0.0f, 0.0f };
			glm::vec3 AngularVelocity = { 0.0f, 0.0f, 0.0f };
	};
	inline constexpr float PredictionStep = 1.0f / 30.0f;
	// Fills the list with one state for each PredictionStep from now.
	void Predict(BallState state, std::span<BallState> result);

}
