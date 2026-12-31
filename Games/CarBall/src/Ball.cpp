// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Ball.h"
#include "Curve.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>

#include <cmath>

using namespace Engine;

namespace CarBall
{

	void BallComponent::Reset(Entity entity, const glm::vec3& position, const glm::vec3& velocity)
	{
		IsFrozen = false;
		AddedVelocity = glm::vec3(0.0f);
		entity.GetTransform().Position = position;
		RigidBodyComponent& body = entity.Get<RigidBodyComponent>();
		body.Velocity = velocity;
		body.AngularVelocity = glm::vec3(0.0f);
	}

	static void Limit(glm::vec3& vector, float length)
	{
		const float current = glm::length(vector);
		if (current > length)
			vector *= length / current;
	}

	void BallComponent::Step(Entity entity)
	{
		RigidBodyComponent& body = entity.Get<RigidBodyComponent>();
		body.GravityFactor = IsFrozen ? 0.0f : 1.0f;
		if (IsFrozen)
		{
			body.Velocity = glm::vec3(0.0f);
			body.AngularVelocity = glm::vec3(0.0f);
			return;
		}
		body.Velocity += AddedVelocity;
		AddedVelocity = glm::vec3(0.0f);
		Limit(body.Velocity, MaxSpeed);
		Limit(body.AngularVelocity, MaxTurnSpeed);
	}

	Entity CreateBall(Scene& scene)
	{
		Entity entity = scene.CreateEntity("Ball");
		entity.Add<RigidBodyComponent>({ .Mass = BallComponent::Mass,
										 .LinearDamping = BallComponent::Drag,
										 .AngularDamping = 0.0f,
										 .IsFast = true });
		entity.Add<ColliderComponent>(
			{ .Shape = ColliderComponent::ShapeType::Sphere, .Radius = BallComponent::Radius, .Group = BallGroup });
		entity.Add<BallComponent>();
		return entity;
	}

	float GetDistanceToCar(const glm::vec3& ball, const TransformComponent& car)
	{
		const glm::vec3 local = glm::inverse(car.Rotation) * (ball - car.Position) - CarComponent::BoxCenter;
		const glm::vec3 half = CarComponent::BoxSize * 0.5f;
		return glm::distance(local, glm::clamp(local, -half, half)) - BallComponent::Radius;
	}

	glm::vec3 GetExtraHit(const glm::vec3& way, const glm::vec3& speed, const glm::vec3& forward)
	{
		static constexpr Curve<4> factor = {
			{ { { 0.0f, 0.65f }, { 5.0f, 0.65f }, { 23.0f, 0.55f }, { 46.0f, 0.30f } } }
		};
		const float strength = std::min(glm::length(speed), 46.0f);
		if (strength < 0.001f)
			return glm::vec3(0.0f);
		glm::vec3 direction = glm::normalize(way * glm::vec3(1.0f, 0.35f, 1.0f));
		direction = glm::normalize(direction - forward * (glm::dot(direction, forward) * 0.35f));
		return direction * (strength * factor.Get(strength));
	}

	// The same rules as in the physics library: it bounces with 60% of its speed, and rubs until it rolls.
	static void Bounce(BallState& state, const glm::vec3& normal)
	{
		const float into = -glm::dot(state.Velocity, normal);
		if (into <= 0.0f)
			return;
		const float push = into * (into > 1.0f ? 1.6f : 1.0f);
		const glm::vec3 atGround = state.Velocity + glm::cross(normal, state.AngularVelocity) * BallComponent::Radius;
		const glm::vec3 slip = atGround - normal * glm::dot(atGround, normal);
		const float slipSpeed = glm::length(slip);
		state.Velocity += normal * push;
		if (slipSpeed < 0.001f)
			return;
		const glm::vec3 rub = -slip / slipSpeed * std::min(0.35f * push, slipSpeed * 2.0f / 7.0f);
		state.Velocity += rub;
		state.AngularVelocity -= glm::cross(normal, rub) * (2.5f / BallComponent::Radius);
	}

	void Predict(BallState state, std::span<BallState> result)
	{
		constexpr int parts = 2;
		constexpr float step = PredictionStep / float(parts);
		for (BallState& entry : result)
		{
			for (int i = 0; i < parts; i++)
			{
				state.Velocity.y -= Field::Gravity * step;
				state.Velocity *= 1.0f - BallComponent::Drag * step;
				const Field::Surface surface = Field::GetSurface(state.Position);
				// Only what it reaches in this step
				const float into = -glm::dot(state.Velocity, surface.Normal) * step;
				if (surface.Distance - into < BallComponent::Radius)
				{
					state.Position += surface.Normal * std::max(BallComponent::Radius - surface.Distance, 0.0f);
					Bounce(state, surface.Normal);
				}
				state.Position += state.Velocity * step;
			}
			entry = state;
		}
	}

}
