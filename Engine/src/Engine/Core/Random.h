// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace Engine
{

	// Creates random numbers. The same seed always gives the same numbers, which makes tests
	// and replays possible. Not for passwords or keys.
	class Random
	{
		public:
			explicit Random(uint64_t seed = 1);

			// Different in every run of the program.
			[[nodiscard]] static Random WithRandomSeed();

			[[nodiscard]] uint32_t Next();
			// From 0 up to, but not including, 1
			[[nodiscard]] float Float();
			// From the minimum up to, but not including, the maximum
			[[nodiscard]] float Range(float minimum, float maximum);
			// Both limits are possible.
			[[nodiscard]] int Range(int minimum, int maximum);
			// True with the given probability, from 0 to 1
			[[nodiscard]] bool Chance(float probability) { return Float() < probability; }

			// Directions with length 1, all equally likely
			[[nodiscard]] glm::vec2 Direction2D();
			[[nodiscard]] glm::vec3 Direction3D();

		private:
			uint64_t m_State = 0;
	};

}
