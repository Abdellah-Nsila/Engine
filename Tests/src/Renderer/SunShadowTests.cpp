// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/SunShadow.h"

#include "Engine/Core/Random.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

using namespace Engine;

static constexpr float AspectRatio = 16.0f / 9.0f;
static constexpr uint32_t ImageSize = 2048;

// The place of a point in the image of a cascade, from 0 to 1.
static glm::vec3 GetPlace(const ShadowCascades& shadows, uint32_t cascade, const glm::vec3& relativePosition)
{
	const glm::vec3 rotated = { glm::dot(shadows.Right, relativePosition), glm::dot(shadows.Down, relativePosition),
								glm::dot(shadows.ToSun, relativePosition) };
	return rotated * shadows.Items[cascade].Scale + shadows.Items[cascade].Offset;
}

// The shader does not use the last pixels before the border, because soft shadows also read
// pixels around the place.
static bool IsInside(const glm::vec3& place)
{
	constexpr float border = 4.0f / float(ImageSize);
	return glm::all(glm::greaterThan(place, glm::vec3(border))) &&
		   glm::all(glm::lessThan(place, glm::vec3(1.0f - border)));
}

TEST_CASE("Sun shadow: the cascades cover everything that the camera sees")
{
	Random random(3);
	for (int run = 0; run < 50; run++)
	{
		Camera camera;
		camera.Position = random.Direction3D() * 500.0f;
		camera.Rotation = glm::quatLookAt(random.Direction3D(), glm::vec3(0.0f, 1.0f, 0.0f));
		camera.FieldOfView = glm::radians(random.Range(30.0f, 100.0f));
		const uint32_t count = static_cast<uint32_t>(random.Range(1, 4));
		constexpr float distance = 100.0f;
		const ShadowCascades shadows =
			CalculateShadowCascades(camera, AspectRatio, random.Direction3D(), count, distance, ImageSize);
		REQUIRE(shadows.Count == count);

		for (int i = 0; i < 100; i++)
		{
			const glm::vec2 pixel = { random.Range(0.0f, 1920.0f), random.Range(0.0f, 1080.0f) };
			const glm::vec3 direction = camera.ScreenToRay(pixel, { 1920.0f, 1080.0f }).Direction;
			// The distance counts along the direction of the camera.
			const float depth = random.Range(camera.NearPlane, distance);
			const glm::vec3 position = direction * (depth / glm::dot(direction, camera.GetForward()));
			bool isCovered = false;
			for (uint32_t cascade = 0; cascade < count; cascade++)
				isCovered |= IsInside(GetPlace(shadows, cascade, position));
			CHECK(isCovered);
		}
		// Close things get the smallest pixels.
		CHECK(IsInside(GetPlace(shadows, 0, camera.GetForward() * 2.0f)));
		for (uint32_t i = 1; i < count; i++)
			CHECK(shadows.Items[i].PixelSize > shadows.Items[i - 1].PixelSize);
	}
}

TEST_CASE("Sun shadow: the matrix and the shader find the same place")
{
	Camera camera;
	camera.Position = { 3.0f, 4.0f, 5.0f };
	const ShadowCascades shadows =
		CalculateShadowCascades(camera, AspectRatio, { 0.3f, -1.0f, 0.2f }, 3, 100.0f, ImageSize);
	for (uint32_t i = 0; i < shadows.Count; i++)
	{
		const glm::vec3 position = { 1.0f, -2.0f, -6.0f };
		const glm::vec3 place = GetPlace(shadows, i, position);
		const glm::vec4 clip = shadows.Items[i].ViewProjection * glm::vec4(position, 1.0f);
		CHECK(clip.x * 0.5f + 0.5f == doctest::Approx(place.x));
		CHECK(0.5f - clip.y * 0.5f == doctest::Approx(place.y));
		CHECK(clip.z == doctest::Approx(place.z));
		CHECK(clip.w == 1.0f);

		// Depth is reversed: what is closer to the sun has a greater value.
		CHECK(GetPlace(shadows, i, position + shadows.ToSun).z > place.z);
		// The image is not mirrored, so front faces stay front faces.
		CHECK(glm::determinant(glm::mat3(shadows.Items[i].ViewProjection)) > 0.0f);
	}
}

TEST_CASE("Sun shadow: pixels stay at the same place in the world when the camera moves")
{
	const glm::vec3 sunDirection = { 0.5f, -1.0f, 0.3f };
	for (const float worldOffset : { 0.0f, 5000.0f })
	{
		Camera camera;
		camera.Position = { worldOffset, 10.0f, worldOffset };
		const glm::vec3 point = camera.Position + glm::vec3(1.0f, -1.0f, -3.0f);
		const ShadowCascades first = CalculateShadowCascades(camera, AspectRatio, sunDirection, 3, 100.0f, ImageSize);

		Random random(7);
		for (int run = 0; run < 100; run++)
		{
			Camera moved = camera;
			moved.Position += random.Direction3D() * 2.0f;
			moved.Rotation = glm::quatLookAt(random.Direction3D(), glm::vec3(0.0f, 1.0f, 0.0f));
			const ShadowCascades next = CalculateShadowCascades(moved, AspectRatio, sunDirection, 3, 100.0f, ImageSize);
			for (uint32_t i = 0; i < 3; i++)
			{
				CHECK(next.Items[i].PixelSize == first.Items[i].PixelSize);
				const glm::vec2 before = GetPlace(first, i, point - camera.Position) * float(ImageSize);
				const glm::vec2 after = GetPlace(next, i, point - moved.Position) * float(ImageSize);
				const glm::vec2 difference = after - before;
				CHECK(glm::length(difference - glm::round(difference)) < 0.1f);
			}
		}
	}
}

TEST_CASE("Sun shadow: unusual settings give valid numbers")
{
	const auto isValid = [](const ShadowCascades& shadows)
	{
		for (uint32_t i = 0; i < shadows.Count; i++)
		{
			const ShadowCascade& cascade = shadows.Items[i];
			if (!(cascade.Scale > 0.0f) || !std::isfinite(cascade.Scale) || glm::any(glm::isnan(cascade.Offset)) ||
				glm::any(glm::isinf(cascade.Offset)))
				return false;
		}
		return true;
	};
	Camera camera;
	CHECK(isValid(CalculateShadowCascades(camera, 1.0f, { 0.0f, -1.0f, 0.0f }, 4, 0.0f, 16)));
	CHECK(isValid(CalculateShadowCascades(camera, 1.0f, { 0.0f, 1.0f, 0.0f }, 4, 1.0e6f, 16)));
	camera.NearPlane = 10.0f;
	CHECK(isValid(CalculateShadowCascades(camera, 1.0f, { 0.0f, -5.0f, 0.0f }, 2, 1.0f, 2048)));
	CHECK(CalculateShadowCascades(camera, 1.0f, { 0.0f, -1.0f, 0.0f }, 0, 100.0f, 2048).Count == 0);
}
