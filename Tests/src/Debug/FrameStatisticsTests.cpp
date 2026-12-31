// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Debug/FrameStatistics.h"

#include <doctest/doctest.h>

using namespace Engine;

TEST_CASE("Frame statistics: medians ignore single slow frames")
{
	FrameStatistics statistics;
	CHECK(statistics.GetMedians().Frame == 0.0f);

	for (int i = 0; i < 10; i++)
		statistics.Add({ 16.0f, 4.0f, 8.0f });
	statistics.Add({ 200.0f, 100.0f, 90.0f });
	CHECK(statistics.GetMedians().Frame == 16.0f);
	CHECK(statistics.GetMedians().Cpu == 4.0f);
	CHECK(statistics.GetMedians().Gpu == 8.0f);
	CHECK(statistics.GetLongestFrame() == 200.0f);

	// Old frames are forgotten.
	for (int i = 0; i < 1000; i++)
		statistics.Add({ 20.0f, 5.0f, 9.0f });
	CHECK(statistics.GetLongestFrame() == 20.0f);
	CHECK(statistics.GetMedians().Cpu == 5.0f);
}
