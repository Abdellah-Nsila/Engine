// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Field.h"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace CarBall::Field
{

	static constexpr float Diagonal = 0.70710678f;

	struct Outline
	{
			float Distance;
			glm::vec2 Normal; // Inwards
	};

	static glm::vec2 GetClosest(const glm::vec2& point, const glm::vec2& from, const glm::vec2& to)
	{
		const glm::vec2 way = to - from;
		return from + way * std::clamp(glm::dot(point - from, way) / glm::dot(way, way), 0.0f, 1.0f);
	}

	// The walls seen from above. A line at the distance of the rounding inside of them has sharp
	// corners, and everything outside of that line is measured from it.
	static Outline GetOutline(const glm::vec2& position)
	{
		const glm::vec2 sign(position.x < 0.0f ? -1.0f : 1.0f, position.y < 0.0f ? -1.0f : 1.0f);
		const glm::vec2 point = glm::abs(position);
		constexpr float right = HalfWidth - CornerRounding;
		constexpr float end = HalfLength - CornerRounding;
		constexpr float cut = CornerSum * Diagonal - CornerRounding;

		const std::array<float, 3> inside = { right - point.x, end - point.y, cut - (point.x + point.y) * Diagonal };
		const float smallest = *std::ranges::min_element(inside);
		if (smallest >= 0.0f)
		{
			glm::vec2 normal(-Diagonal);
			if (smallest == inside[0])
				normal = { -1.0f, 0.0f };
			else if (smallest == inside[1])
				normal = { 0.0f, -1.0f };
			return { CornerRounding + smallest, normal * sign };
		}

		const glm::vec2 cornerA(right, cut / Diagonal - right);
		const glm::vec2 cornerB(cut / Diagonal - end, end);
		glm::vec2 closest = GetClosest(point, { right, 0.0f }, cornerA);
		for (const glm::vec2& other :
			 { GetClosest(point, cornerA, cornerB), GetClosest(point, cornerB, { 0.0f, end }) })
		{
			if (glm::distance(point, other) < glm::distance(point, closest))
				closest = other;
		}
		const float distance = glm::distance(point, closest);
		return { CornerRounding - distance, (closest - point) / std::max(distance, 1.0e-6f) * sign };
	}

	static void TakeCloser(Surface& surface, float distance, const glm::vec3& normal)
	{
		if (distance < surface.Distance)
			surface = { distance, normal };
	}

	Surface GetSurface(const glm::vec3& position)
	{
		Surface result = { position.y, { 0.0f, 1.0f, 0.0f } };
		const float side = position.z < 0.0f ? -1.0f : 1.0f;
		const float depth = std::abs(position.z) - HalfLength;
		const bool isInGoalWay = std::abs(position.x) < GoalHalfWidth && position.y < GoalHeight;
		if (isInGoalWay && depth > -Rounding)
		{
			if (depth > 0.0f)
			{
				TakeCloser(result, GoalHeight - position.y, { 0.0f, -1.0f, 0.0f });
				TakeCloser(result, GoalDepth - depth, { 0.0f, 0.0f, -side });
				TakeCloser(
					result, GoalHalfWidth - std::abs(position.x), { position.x < 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f });
			}
			return result;
		}

		const Outline outline = GetOutline({ position.x, position.z });
		const glm::vec3 inwards(outline.Normal.x, 0.0f, outline.Normal.y);
		const float toCeiling = Height - position.y;
		const float toEnd = std::min(position.y, toCeiling);
		if (outline.Distance < Rounding && toEnd < Rounding)
		{
			const glm::vec3 vertical(0.0f, position.y < toCeiling ? 1.0f : -1.0f, 0.0f);
			const glm::vec2 way(Rounding - outline.Distance, Rounding - toEnd);
			const float length = glm::length(way);
			return { Rounding - length, (inwards * way.x + vertical * way.y) / std::max(length, 1.0e-6f) };
		}
		TakeCloser(result, toCeiling, { 0.0f, -1.0f, 0.0f });
		TakeCloser(result, outline.Distance, inwards);
		return result;
	}

	glm::vec3 KeepInside(const glm::vec3& position, float distance)
	{
		glm::vec3 result = position;
		for (int i = 0; i < 4; i++)
		{
			const Surface surface = GetSurface(result);
			if (surface.Distance >= distance)
				break;
			result += surface.Normal * (distance - surface.Distance);
		}
		return result;
	}

	const std::array<Pad, PadCount>& GetPads()
	{
		static constexpr std::array<Pad, PadCount> pads = { {
			{ { 35.84f, 0.0f }, true },		 { { -35.84f, 0.0f }, true },	 { { 30.72f, 40.96f }, true },
			{ { -30.72f, 40.96f }, true },	 { { 30.72f, -40.96f }, true },	 { { -30.72f, -40.96f }, true },
			{ { 0.0f, 42.4f }, false },		 { { 0.0f, -42.4f }, false },	 { { 17.92f, 41.84f }, false },
			{ { -17.92f, 41.84f }, false },	 { { 17.92f, -41.84f }, false }, { { -17.92f, -41.84f }, false },
			{ { 9.4f, 33.08f }, false },	 { { -9.4f, 33.08f }, false },	 { { 9.4f, -33.08f }, false },
			{ { -9.4f, -33.08f }, false },	 { { 0.0f, 28.16f }, false },	 { { 0.0f, -28.16f }, false },
			{ { 35.84f, 24.84f }, false },	 { { -35.84f, 24.84f }, false }, { { 35.84f, -24.84f }, false },
			{ { -35.84f, -24.84f }, false }, { { 17.88f, 23.0f }, false },	 { { -17.88f, 23.0f }, false },
			{ { 17.88f, -23.0f }, false },	 { { -17.88f, -23.0f }, false }, { { 20.48f, 10.36f }, false },
			{ { -20.48f, 10.36f }, false },	 { { 20.48f, -10.36f }, false }, { { -20.48f, -10.36f }, false },
			{ { 0.0f, 10.24f }, false },	 { { 0.0f, -10.24f }, false },	 { { 10.24f, 0.0f }, false },
			{ { -10.24f, 0.0f }, false },
		} };
		return pads;
	}

	const std::array<Place, 5>& GetKickoffPlaces()
	{
		static constexpr std::array<Place, 5> places = { {
			{ { -20.48f, 25.6f }, true },
			{ { 20.48f, 25.6f }, true },
			{ { -2.56f, 38.4f }, false },
			{ { 2.56f, 38.4f }, false },
			{ { 0.0f, 46.08f }, false },
		} };
		return places;
	}

	const std::array<glm::vec2, 4>& GetRespawnPlaces()
	{
		static constexpr std::array<glm::vec2, 4> places = { {
			{ -23.04f, 46.08f },
			{ 23.04f, 46.08f },
			{ -26.88f, 46.08f },
			{ 26.88f, 46.08f },
		} };
		return places;
	}

}
