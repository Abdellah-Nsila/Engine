// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/Projection.h"

#include <doctest/doctest.h>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

using namespace Engine;

static glm::vec3 Project(const glm::mat4& projection, const glm::vec3& point)
{
	const glm::vec4 clip = projection * glm::vec4(point, 1.0f);
	return glm::vec3(clip) / clip.w;
}

TEST_CASE("Projection: perspective")
{
	const glm::mat4 projection = PerspectiveProjection(glm::half_pi<float>(), 2.0f, 0.1f);
	// Depth goes from 1 at the near plane to 0 far away.
	CHECK(Project(projection, { 0.0f, 0.0f, -0.1f }).z == doctest::Approx(1.0f));
	CHECK(Project(projection, { 0.0f, 0.0f, -10.0f }).z == doctest::Approx(0.01f));
	CHECK(Project(projection, { 0.0f, 0.0f, -100000.0f }).z > 0.0f);

	// With 90 degrees the view is as high as twice the distance, and here twice as wide.
	const glm::vec3 corner = Project(projection, { 10.0f, 5.0f, -5.0f });
	CHECK(corner.x == doctest::Approx(1.0f));
	CHECK(corner.y == doctest::Approx(1.0f));
}

TEST_CASE("Projection: orthographic")
{
	const glm::mat4 projection = OrthographicProjection(-2.0f, 6.0f, 1.0f, 5.0f, 10.0f, 20.0f);
	const glm::vec3 nearCorner = Project(projection, { -2.0f, 1.0f, -10.0f });
	const glm::vec3 farCorner = Project(projection, { 6.0f, 5.0f, -20.0f });
	CHECK(glm::length(nearCorner - glm::vec3(-1.0f, -1.0f, 1.0f)) < 1.0e-5f);
	CHECK(glm::length(farCorner - glm::vec3(1.0f, 1.0f, 0.0f)) < 1.0e-5f);
}
