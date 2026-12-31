// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/Image.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>

using namespace Engine;

TEST_CASE("Image: shrinks to the average of its pixels")
{
	Image image(4, 2, 1);
	const std::array<uint8_t, 8> values = { 0, 100, 10, 20, 100, 200, 30, 40 };
	for (uint32_t i = 0; i < values.size(); i++)
		image.GetPixel(i % 4, i / 4)[0] = values[i];
	const Image small = image.Shrink(2);
	REQUIRE(small.GetWidth() == 2);
	REQUIRE(small.GetHeight() == 1);
	CHECK(small.GetPixel(0, 0)[0] == 100);
	CHECK(small.GetPixel(1, 0)[0] == 25);
}

TEST_CASE("Image: the color of invisible pixels does not matter")
{
	Image image(2, 2, 4);
	for (uint32_t i = 0; i < 4; i++)
	{
		const std::array<uint8_t, 4> red = { 255, 0, 0, 255 };
		const std::array<uint8_t, 4> invisibleBlue = { 0, 0, 255, 0 };
		std::ranges::copy(i == 0 ? red : invisibleBlue, image.GetPixel(i % 2, i / 2).begin());
	}
	const Image small = image.Shrink(1);
	CHECK(small.GetPixel(0, 0)[0] == 255);
	CHECK(small.GetPixel(0, 0)[2] == 0);
	CHECK(small.GetPixel(0, 0)[3] == 64);
}

TEST_CASE("Image: shrinking keeps the shape and never enlarges")
{
	CHECK(Image(100, 50, 4).Shrink(32).GetWidth() == 32);
	CHECK(Image(100, 50, 4).Shrink(32).GetHeight() == 16);
	CHECK(Image(1000, 1, 4).Shrink(10).GetHeight() == 1);
	CHECK(Image(8, 8, 4).Shrink(32).GetWidth() == 8);
}
