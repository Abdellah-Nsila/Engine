// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <array>
#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace CarBall
{

	enum class Team : uint8_t
	{
		Blue, // Its goal is at +Z, and it plays towards -Z.
		Orange
	};

	[[nodiscard]] constexpr Team GetOther(Team team)
	{
		return team == Team::Blue ? Team::Orange : Team::Blue;
	}
	// 1 for blue and -1 for orange. The goal of a team is at this side of the Z axis.
	[[nodiscard]] constexpr float GetSide(Team team)
	{
		return team == Team::Blue ? 1.0f : -1.0f;
	}

	// The shape of the stadium. The numbers are explained in docs/CARBALL.md, and the script
	// art/carball/create_stadium.py builds the model from the same ones.
	namespace Field
	{
		inline constexpr float HalfWidth = 40.96f;
		inline constexpr float HalfLength = 51.20f;
		inline constexpr float Height = 20.44f;
		inline constexpr float CornerSum = 80.64f; // The corners are cut where abs(x) + abs(z) is this.
		inline constexpr float CornerRounding = 6.0f; // Between two walls
		inline constexpr float Rounding = 2.56f; // Between a wall and the floor or the ceiling
		inline constexpr float GoalHalfWidth = 8.93f;
		inline constexpr float GoalHeight = 6.43f;
		inline constexpr float GoalDepth = 8.80f;
		inline constexpr float GoalLine = 51.24f;
		inline constexpr float Gravity = 6.5f;

		struct Surface
		{
				float Distance = 0.0f; // Below 0 outside of the field
				glm::vec3 Normal = { 0.0f, 1.0f, 0.0f }; // Points into the field
		};

		// The closest point of the floor, the walls and the ceiling
		[[nodiscard]] Surface GetSurface(const glm::vec3& position);
		// Moves a point so far inside that it has this distance to everything.
		[[nodiscard]] glm::vec3 KeepInside(const glm::vec3& position, float distance);

		struct Pad
		{
				glm::vec2 Position; // X and Z
				bool IsLarge;
		};
		inline constexpr size_t PadCount = 34;
		[[nodiscard]] const std::array<Pad, PadCount>& GetPads();

		// For the blue team. Turn them around the middle for the other one.
		struct Place
		{
				glm::vec2 Position;
				bool LooksAtBall; // Or straight ahead
		};
		[[nodiscard]] const std::array<Place, 5>& GetKickoffPlaces();
		[[nodiscard]] const std::array<glm::vec2, 4>& GetRespawnPlaces();
	}

}
