// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include <doctest/doctest.h>

#include "Engine/Core/FixedTimestep.h"

#include <initializer_list>

using namespace Engine;

TEST_CASE("Timestep: converts to milliseconds")
{
	const Timestep timestep = 0.016f;
	CHECK(timestep.GetMilliseconds() == doctest::Approx(16.0f));
	CHECK(timestep * 2.0f == doctest::Approx(0.032f));
}

TEST_CASE("FixedTimestep: the number of updates depends on time, not on the frame rate")
{
	for (const int framesPerSecond : { 30, 60, 75, 144, 240 })
	{
		CAPTURE(framesPerSecond);
		FixedTimestep fixed(120.0f);
		int updates = 0;
		for (int frame = 0; frame < framesPerSecond * 10; frame++)
			updates += fixed.Advance(1.0f / static_cast<float>(framesPerSecond));

		CHECK(updates >= 1199);
		CHECK(updates <= 1201);
	}
}

TEST_CASE("FixedTimestep: 60 frames per second give exactly two updates at 120 Hz")
{
	FixedTimestep fixed(120.0f);
	for (int frame = 0; frame < 10000; frame++)
		REQUIRE(fixed.Advance(1.0f / 60.0f) == 2);
}

TEST_CASE("FixedTimestep: interpolation is the part of the step that is left")
{
	FixedTimestep fixed(100.0f);
	CHECK(fixed.Advance(0.025f) == 2);
	CHECK(fixed.GetInterpolation() == doctest::Approx(0.5f));
	CHECK(fixed.Advance(0.0025f) == 0);
	CHECK(fixed.GetInterpolation() == doctest::Approx(0.75f));
	CHECK(fixed.Advance(0.0025f) == 1);
	CHECK(fixed.GetInterpolation() == doctest::Approx(0.0f).epsilon(0.01));
}

TEST_CASE("FixedTimestep: a long stall does not cause a burst of updates")
{
	FixedTimestep fixed(120.0f, 8);
	CHECK(fixed.Advance(5.0f) == 8);
	CHECK(fixed.GetInterpolation() == 0.0f);
	CHECK(fixed.Advance(1.0f / 120.0f) == 1);
}
