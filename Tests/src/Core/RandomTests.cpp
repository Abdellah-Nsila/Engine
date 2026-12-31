// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Core/Random.h"

#include <doctest/doctest.h>

#include <array>
#include <limits>

#include <glm/geometric.hpp>

using namespace Engine;

TEST_CASE("Random: the same seed gives the same numbers")
{
	Random first(42);
	Random second(42);
	Random other(43);
	int same = 0;
	for (int i = 0; i < 100; i++)
	{
		const uint32_t number = first.Next();
		CHECK(number == second.Next());
		same += number == other.Next() ? 1 : 0;
	}
	CHECK(same < 3);
}

TEST_CASE("Random: numbers stay inside the range and reach all of it")
{
	Random random(7);
	std::array<int, 6> counts = {};
	float sum = 0.0f;
	for (int i = 0; i < 6000; i++)
	{
		const float number = random.Float();
		REQUIRE(number >= 0.0f);
		REQUIRE(number < 1.0f);
		sum += number;

		const int dice = random.Range(1, 6);
		REQUIRE(dice >= 1);
		REQUIRE(dice <= 6);
		counts[static_cast<size_t>(dice - 1)]++;
	}
	CHECK(sum / 6000.0f == doctest::Approx(0.5).epsilon(0.05));
	for (const int count : counts)
		CHECK(count == doctest::Approx(1000).epsilon(0.15));

	CHECK(random.Range(5, 5) == 5);
	CHECK(random.Range(-3.0f, -3.0f) == -3.0f);
	// Large numbers have little precision, and rounding must not reach the maximum.
	for (int i = 0; i < 200'000; i++)
		REQUIRE(random.Range(1000.0f, 1001.0f) < 1001.0f);
	// The largest range must not overflow.
	bool hasNegative = false;
	bool hasPositive = false;
	for (int i = 0; i < 100; i++)
	{
		const int number = random.Range(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
		hasNegative |= number < 0;
		hasPositive |= number > 0;
	}
	CHECK(hasNegative);
	CHECK(hasPositive);
}

TEST_CASE("Random: directions have length 1 and point everywhere")
{
	Random random(3);
	glm::vec2 sum2D = {};
	glm::vec3 sum3D = {};
	for (int i = 0; i < 4000; i++)
	{
		const glm::vec2 direction2D = random.Direction2D();
		const glm::vec3 direction3D = random.Direction3D();
		REQUIRE(glm::length(direction2D) == doctest::Approx(1.0));
		REQUIRE(glm::length(direction3D) == doctest::Approx(1.0));
		sum2D += direction2D;
		sum3D += direction3D;
	}
	CHECK(glm::length(sum2D) / 4000.0f < 0.05f);
	CHECK(glm::length(sum3D) / 4000.0f < 0.05f);
}
