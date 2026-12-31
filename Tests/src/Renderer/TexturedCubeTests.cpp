// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/TexturedCube.h"
#include "TestGraphics.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>

using namespace Engine;
using Tests::GraphicsFixture;
using Tests::MatchesReference;

TEST_CASE_FIXTURE(GraphicsFixture, "Image: textured cube")
{
	TexturedCube cube;
	cube.OnAttach();
	m_Device->BeginFrame();
	const Ref<Texture> color = cube.Render(Width, Height, 0.6f);
	m_Device->EndFrame();
	CHECK(m_Device->GetStatistics().DrawCalls == 1);
	CHECK(m_Device->GetStatistics().Triangles == 12);

	Image image = ReadImage(*color);
	CHECK(MatchesReference(image, "TexturedCube"));
}

TEST_CASE("Image tests notice a difference")
{
	const std::optional<Image> image =
		Image::Load(std::filesystem::path(ENGINE_TEST_DIRECTORY) / "references/TexturedCube.png");
	REQUIRE(image);
	CHECK(Tests::CompareImages(*image, *image).WrongPart == 0.0);

	// A few wrong pixels or a slightly different color are fine on another graphics card.
	Image similar = *image;
	similar.GetPixel(5, 5)[0] = 255;
	similar.GetPixel(80, 80)[1] ^= 3;
	CHECK(Tests::CompareImages(*image, similar).IsSame());

	// A small object that should not be there is a mistake.
	Image withObject = *image;
	for (uint32_t i = 0; i < 400; i++)
		withObject.GetPixel(i % 20, i / 20)[1] = 100;
	CHECK_FALSE(Tests::CompareImages(*image, withObject).IsSame());

	// So is an image that moved by three pixels, or one with another size.
	Image moved = *image;
	for (uint32_t y = 0; y < moved.GetHeight(); y++)
	{
		for (uint32_t x = 3; x < moved.GetWidth(); x++)
			std::ranges::copy(image->GetPixel(x - 3, y), moved.GetPixel(x, y).begin());
	}
	CHECK_FALSE(Tests::CompareImages(*image, moved).IsSame());
	CHECK_FALSE(Tests::CompareImages(*image, Image(8, 8, 4)).IsSame());
}
