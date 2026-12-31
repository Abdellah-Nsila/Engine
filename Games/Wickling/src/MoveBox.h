// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Room.h"

namespace Wickling
{

	// What a box ran into
	struct Touch
	{
			bool Ground = false;
			bool Ledge = false; // It is standing on a ledge, and could drop through it.
			bool Ceiling = false;
			int Wall = 0; // -1 on the left, 1 on the right
	};

	// Moves the center of a box by its velocity, and stops it at rock. What was stopped has no velocity
	// afterwards.
	Touch MoveBox(
		const Engine::PhysicsWorld2D& physics, glm::vec2& center, const glm::vec2& size, glm::vec2& velocity,
		float time, bool usesLedges = true);

	// Whether rock is within a distance. The direction has the length 1.
	[[nodiscard]] bool IsRockNear(
		const Engine::PhysicsWorld2D& physics, const glm::vec2& center, const glm::vec2& size,
		const glm::vec2& direction, float distance);

}
