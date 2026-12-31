// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Core/Math.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

using namespace Engine;

static bool IsNear(const glm::vec3& a, const glm::vec3& b, float tolerance = 1.0e-4f)
{
	return glm::distance(a, b) < tolerance;
}

TEST_CASE("Math: LookRotation turns -Z to the direction")
{
	for (const glm::vec3& direction :
		 { glm::vec3(0.0f, 0.0f, -2.0f), { 3.0f, 0.0f, 0.0f }, { 1.0f, 2.0f, 3.0f }, { 0.0f, 5.0f, 0.0f } })
	{
		const glm::quat rotation = LookRotation(direction);
		CHECK(glm::length(rotation) == doctest::Approx(1.0));
		CHECK(IsNear(rotation * glm::vec3(0.0f, 0.0f, -1.0f), glm::normalize(direction)));
		CHECK((rotation * glm::vec3(0.0f, 1.0f, 0.0f)).y >= -1.0e-4f);
	}
	// "Up" with another length changes nothing.
	const glm::quat a = LookRotation({ 1.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f });
	const glm::quat b = LookRotation({ 1.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 50.0f });
	CHECK(std::abs(glm::dot(a, b)) == doctest::Approx(1.0));
	CHECK(LookRotation(glm::vec3(0.0f)) == glm::identity<glm::quat>());
}

TEST_CASE("Math: DecomposeTransform finds the parts of a matrix")
{
	const auto check = [](const glm::vec3& position, const glm::quat& rotation, const glm::vec3& scale)
	{
		const auto compose = [](const glm::vec3& p, const glm::quat& r, const glm::vec3& s)
		{ return glm::scale(glm::translate(glm::mat4(1.0f), p) * glm::mat4_cast(r), s); };
		const glm::mat4 matrix = compose(position, rotation, scale);
		glm::vec3 newPosition;
		glm::quat newRotation;
		glm::vec3 newScale;
		DecomposeTransform(matrix, newPosition, newRotation, newScale);
		CHECK(glm::length(newRotation) == doctest::Approx(1.0));
		// Different parts can give the same matrix, for example two mirrored axes.
		const glm::mat4 result = compose(newPosition, newRotation, newScale);
		for (int i = 0; i < 4; i++)
			CHECK(IsNear(result[i], matrix[i]));
	};
	const glm::quat turned = glm::angleAxis(1.2f, glm::normalize(glm::vec3(1.0f, -2.0f, 0.5f)));
	check({ 1.0f, 2.0f, 3.0f }, glm::identity<glm::quat>(), { 1.0f, 1.0f, 1.0f });
	check({ 1.0f, 2.0f, 3.0f }, turned, { 2.0f, 0.5f, 3.0f });
	check({}, turned, { -2.0f, 0.5f, 3.0f });
	check({}, turned, { 2.0f, -0.5f, 3.0f });
	check({}, turned, { -2.0f, -0.5f, -3.0f });
	// Flat and thin objects, and one without a size
	for (const glm::vec3& scale : { glm::vec3(0.0f, 1.0f, 1.0f),
									{ 1.0f, 0.0f, 1.0f },
									{ 1.0f, 1.0f, 0.0f },
									{ 2.0f, 0.0f, 0.0f },
									{ 0.0f, 2.0f, 0.0f },
									{ 0.0f, 0.0f, 2.0f },
									glm::vec3(0.0f) })
		check({ 1.0f, 0.0f, 0.0f }, turned, scale);
}
