// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Random.h"
#include "Engine/Core/Assert.h"

#include <random>

#include <glm/gtc/constants.hpp>

namespace Engine
{

	// The PCG32 generator from https://www.pcg-random.org. It is small, fast, and much better
	// than std::rand.
	static constexpr uint64_t Multiplier = 6364136223846793005ull;
	static constexpr uint64_t Increment = 1442695040888963407ull;

	Random::Random(uint64_t seed)
	{
		m_State = seed + Increment;
		(void)Next();
	}

	Random Random::WithRandomSeed()
	{
		std::random_device device;
		return Random(static_cast<uint64_t>(device()) << 32 | device());
	}

	uint32_t Random::Next()
	{
		const uint64_t old = m_State;
		m_State = old * Multiplier + Increment;
		const auto mixed = static_cast<uint32_t>(((old >> 18) ^ old) >> 27);
		return std::rotr(mixed, static_cast<int>(old >> 59));
	}

	float Random::Float()
	{
		// A float has 24 bits of precision. More bits would round some numbers up to 1.
		return static_cast<float>(Next() >> 8) * 0x1.0p-24f;
	}

	float Random::Range(float minimum, float maximum)
	{
		ENGINE_CORE_ASSERT(minimum <= maximum);
		const float number = minimum + (maximum - minimum) * Float();
		// Rounding can reach the maximum, which is not part of the range.
		return number < maximum || minimum == maximum ? number : std::nextafter(maximum, minimum);
	}

	int Random::Range(int minimum, int maximum)
	{
		ENGINE_CORE_ASSERT(minimum <= maximum);
		const uint64_t count = static_cast<uint64_t>(static_cast<int64_t>(maximum) - minimum) + 1;
		return static_cast<int>(minimum + static_cast<int64_t>(count * Next() >> 32));
	}

	glm::vec2 Random::Direction2D()
	{
		const float angle = Float() * glm::two_pi<float>();
		return { std::cos(angle), std::sin(angle) };
	}

	glm::vec3 Random::Direction3D()
	{
		// Slices of a sphere with the same height have the same surface.
		const float z = Range(-1.0f, 1.0f);
		return { Direction2D() * std::sqrt(1.0f - z * z), z };
	}

}
