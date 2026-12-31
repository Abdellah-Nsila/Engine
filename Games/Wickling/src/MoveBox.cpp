// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "MoveBox.h"

#include <algorithm>
#include <cmath>

using namespace Engine;

namespace Wickling
{

	// The searches use a box that is this much smaller on every side. So something that the box only
	// touches, such as the floor below it, is never inside of it.
	static constexpr float Skin = 0.02f;

	// The free way, or nothing if all of it is free
	static std::optional<float> FindStop(
		const PhysicsWorld2D& physics, const glm::vec2& center, const glm::vec2& size, const glm::vec2& direction,
		float distance, uint32_t groups)
	{
		const std::optional<CastHit> hit =
			physics.CastBox(center, size - 2.0f * Skin, direction, distance + Skin, { .Groups = groups });
		// No normal: it is inside from the start, for example while jumping up through a ledge.
		if (!hit || hit->Normal == glm::vec3(0.0f))
			return {};
		return std::max(hit->Distance - Skin, 0.0f);
	}

	Touch MoveBox(
		const PhysicsWorld2D& physics, glm::vec2& center, const glm::vec2& size, glm::vec2& velocity, float time,
		bool usesLedges)
	{
		Touch touch;
		if (velocity.x != 0.0f)
		{
			const float side = velocity.x < 0.0f ? -1.0f : 1.0f;
			const float distance = std::abs(velocity.x) * time;
			const std::optional<float> stop =
				FindStop(physics, center, size, { side, 0.0f }, distance, GetMask(Group::Rock));
			center.x += side * std::min(stop.value_or(distance), distance);
			if (stop && *stop < distance)
			{
				touch.Wall = static_cast<int>(side);
				velocity.x = 0.0f;
			}
		}
		if (velocity.y != 0.0f)
		{
			const float side = velocity.y < 0.0f ? -1.0f : 1.0f;
			const float distance = std::abs(velocity.y) * time;
			const glm::vec2 direction(0.0f, side);
			std::optional<float> stop = FindStop(physics, center, size, direction, distance, GetMask(Group::Rock));
			if (side < 0.0f && usesLedges)
			{
				const std::optional<float> ledge =
					FindStop(physics, center, size, direction, distance, GetMask(Group::Ledge));
				if (ledge && (!stop || *ledge < *stop))
				{
					stop = ledge;
					touch.Ledge = true;
				}
			}
			center.y += side * std::min(stop.value_or(distance), distance);
			if (stop && *stop <= distance)
			{
				(side < 0.0f ? touch.Ground : touch.Ceiling) = true;
				velocity.y = 0.0f;
			}
		}
		return touch;
	}

	bool IsRockNear(
		const PhysicsWorld2D& physics, const glm::vec2& center, const glm::vec2& size, const glm::vec2& direction,
		float distance)
	{
		return physics
			.CastBox(center, size - 2.0f * Skin, direction, distance + Skin, { .Groups = GetMask(Group::Rock) })
			.has_value();
	}

}
