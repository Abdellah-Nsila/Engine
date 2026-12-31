// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "ChaseCamera.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <cmath>

using namespace Engine;

namespace CarBall
{

	// How much of the way to a goal passes in this time. The same for every frame rate
	static float GetPart(float speed, float time)
	{
		return 1.0f - std::exp(-speed * time);
	}

	static glm::vec3 Normalize(const glm::vec3& vector, const glm::vec3& otherwise)
	{
		const float length = glm::length(vector);
		return length > 0.001f ? vector / length : otherwise;
	}

	// The same direction, but not steeper than this
	static glm::vec3 LimitHeight(const glm::vec3& direction, float lowest, float highest)
	{
		const float height = std::clamp(direction.y, lowest, highest);
		const glm::vec3 flat = Normalize({ direction.x, 0.0f, direction.z }, { 0.0f, 0.0f, -1.0f });
		return flat * std::sqrt(1.0f - height * height) + glm::vec3(0.0f, height, 0.0f);
	}

	void ChaseCamera::Update(const Target& target, const GameSettings& settings, float aspectRatio, float time)
	{
		m_Time += time;
		const glm::vec3 car = target.Car[3];
		const glm::vec3 forward = -glm::normalize(glm::vec3(target.Car[2]));
		const float speed = glm::length(target.Velocity);

		// In the air, a car turns in all directions. The camera looks where it flies.
		glm::vec3 heading = target.IsOnGround ? forward : m_Heading;
		if (!target.IsOnGround && speed > 4.0f)
			heading = Normalize({ target.Velocity.x, target.Velocity.y * 0.4f, target.Velocity.z }, m_Heading);
		// A car that drives straight up a wall has no direction from above, so the last one stays.
		if (target.IsOnGround && std::abs(forward.y) > 0.85f)
			heading = Normalize(m_Heading + glm::vec3(0.0f, std::copysign(1.0f, forward.y), 0.0f), m_Heading);
		m_Heading = Normalize(glm::mix(m_Heading, heading, m_IsNew ? 1.0f : GetPart(9.0f, time)), heading);

		const glm::vec3 focus = car + glm::vec3(0.0f, settings.CameraHeight, 0.0f);
		const glm::vec3 toBall = target.Ball - focus;
		const glm::vec3 ballDirection = LimitHeight(Normalize(toBall, m_Heading), -0.6f, 0.75f);
		const glm::vec3 carDirection = LimitHeight(m_Heading, -0.55f, 0.55f);
		m_BallPart = m_IsNew ? (FollowsBall ? 1.0f : 0.0f)
							 : std::clamp(m_BallPart + (FollowsBall ? time : -time) * 5.0f, 0.0f, 1.0f);
		const float part = glm::smoothstep(0.0f, 1.0f, m_BallPart);
		const glm::vec3 wanted = Normalize(glm::mix(carDirection, ballDirection, part), carDirection);
		// Very close to the ball, its direction changes quickly.
		const float stiffness = glm::mix(20.0f, std::clamp(glm::length(toBall) * 5.0f, 6.0f, 20.0f), part);
		m_Direction = Normalize(glm::mix(m_Direction, wanted, m_IsNew ? 1.0f : GetPart(stiffness, time)), wanted);

		const float distance = settings.CameraDistance + 0.55f * std::min(speed / CarComponent::SupersonicSpeed, 1.0f);
		m_Distance = m_IsNew ? distance : glm::mix(m_Distance, distance, GetPart(3.0f, time));
		m_IsNew = false;

		m_Camera.Position = Field::KeepInside(focus - m_Direction * m_Distance, 0.35f);
		m_Camera.LookAt(m_Camera.Position + m_Direction);
		m_Camera.Rotation = glm::normalize(
			m_Camera.Rotation * glm::angleAxis(-glm::radians(settings.CameraAngle), glm::vec3(1.0f, 0.0f, 0.0f)));

		// The setting is for a normal screen. A wide one shows more at the sides, but not less above.
		const float width = std::tan(glm::radians(settings.FieldOfView) * 0.5f);
		const float vertical = 2.0f * std::atan(width / std::min(aspectRatio, 16.0f / 9.0f));
		m_Camera.FieldOfView = aspectRatio > 2.5f ? vertical * 0.72f : std::min(vertical, glm::radians(95.0f));

		m_Shake = std::max(m_Shake - time * 1.6f, 0.0f);
		if (settings.HasCameraShake && m_Shake > 0.0f)
		{
			const float strength = m_Shake * m_Shake * 0.05f;
			const glm::vec3 turn(
				std::sin(m_Time * 61.0f), std::sin(m_Time * 53.0f + 1.0f), std::sin(m_Time * 47.0f + 2.0f));
			m_Camera.Rotation = glm::normalize(m_Camera.Rotation * glm::quat(turn * strength));
		}
	}

}
