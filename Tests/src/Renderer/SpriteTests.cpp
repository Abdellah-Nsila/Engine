// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestGraphics.h"

#include "Engine/Renderer/Sprite.h"

#include <doctest/doctest.h>

using namespace Engine;
using Tests::GraphicsFixture;

TEST_CASE_FIXTURE(GraphicsFixture, "Sprite sheet: finds the pictures")
{
	const Ref<Texture> image = m_Device->CreateTexture({ .Width = 64, .Height = 32, .Name = "Sheet" });
	const SpriteSheet sheet(image, { 16, 16 }, Filter::Nearest);
	CHECK(sheet.GetColumns() == 4);
	CHECK(sheet.GetRows() == 2);
	const Sprite sprite = sheet.Get(5);
	CHECK(sprite.TopLeft == glm::vec2(0.25f, 0.5f));
	CHECK(sprite.BottomRight == glm::vec2(0.5f, 1.0f));
	CHECK(sprite.Filtering == Filter::Nearest);
	CHECK(sprite.GetSizeInPixels() == glm::vec2(16.0f, 16.0f));
	CHECK(sheet.Get(3).TopLeft == sheet.Get(3, 0).TopLeft);

	// A border of 2 pixels and 1 pixel between the pictures: 2 + 14 + 1 + 14 + 1 + ... + 2
	const SpriteSheet withGaps(image, { 14, 14 }, Filter::Linear, 2, 1);
	CHECK(withGaps.GetColumns() == 4);
	CHECK(withGaps.GetRows() == 1);
	CHECK(withGaps.Get(1).TopLeft == glm::vec2(17.0f / 64.0f, 2.0f / 32.0f));
	CHECK(withGaps.Get(1).BottomRight == glm::vec2(31.0f / 64.0f, 16.0f / 32.0f));

	// Too large pictures are reported, and the whole image is used.
	const SpriteSheet tooLarge(image, { 100, 100 });
	CHECK(tooLarge.GetCount() == 0);
	CHECK(tooLarge.Get(0).BottomRight == glm::vec2(1.0f, 1.0f));
	const SpriteSheet tooHigh(image, { 32, 64 }); // Two columns, but not even one row
	CHECK(tooHigh.GetCount() == 0);
	CHECK(tooHigh.Get(0).BottomRight == glm::vec2(1.0f, 1.0f));
	CHECK(SpriteSheet().GetCount() == 0);
	CHECK(SpriteSheet().Get(0).GetAspectRatio() == 1.0f);
}

TEST_CASE("Sprite animation: chooses the picture for a time")
{
	SpriteAnimation animation = { .FirstPicture = 8, .PictureCount = 4, .PicturesPerSecond = 10.0f };
	CHECK(animation.GetDuration() == doctest::Approx(0.4));
	CHECK(animation.GetPicture(0.0f) == 8);
	CHECK(animation.GetPicture(0.15f) == 9);
	CHECK(animation.GetPicture(0.35f) == 11);
	CHECK(animation.GetPicture(0.45f) == 8);
	CHECK(animation.GetPicture(-1.0f) == 8);

	animation.IsLooping = false;
	CHECK(animation.GetPicture(0.35f) == 11);
	CHECK(animation.GetPicture(100.0f) == 11);

	// A sheet that could not be loaded has no pictures.
	animation.PictureCount = 0;
	CHECK(animation.GetPicture(1.0f) == 8);
	animation.IsLooping = true;
	CHECK(animation.GetPicture(1.0f) == 8);
}
