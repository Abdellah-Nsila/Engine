// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/Bounds.h"
#include "Engine/Renderer/Camera.h"
#include "Engine/Renderer/Projection.h"

#include <doctest/doctest.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

using namespace Engine;

static bool IsNear(const glm::vec3& a, const glm::vec3& b, float tolerance = 1.0e-4f)
{
	return glm::distance(a, b) < tolerance;
}

TEST_CASE("Camera: directions and view")
{
	Camera camera;
	CHECK(IsNear(camera.GetForward(), { 0.0f, 0.0f, -1.0f }));
	camera.Position = { 1.0f, 2.0f, 3.0f };
	camera.LookAt({ 5.0f, 2.0f, 3.0f });
	CHECK(IsNear(camera.GetForward(), { 1.0f, 0.0f, 0.0f }));
	CHECK(IsNear(camera.GetRight(), { 0.0f, 0.0f, 1.0f }));
	CHECK(IsNear(camera.GetUp(), { 0.0f, 1.0f, 0.0f }));

	// In view space, the target is 4 meters in front of the camera.
	const glm::vec3 target = camera.GetView() * glm::vec4(5.0f, 2.0f, 3.0f, 1.0f);
	CHECK(IsNear(target, { 0.0f, 0.0f, -4.0f }));

	// These have no defined "up" direction and must still give a rotation.
	camera.LookAt(camera.Position + glm::vec3(0.0f, -3.0f, 0.0f));
	CHECK(IsNear(camera.GetForward(), { 0.0f, -1.0f, 0.0f }));
	camera.LookAt(camera.Position);
	CHECK(IsNear(camera.GetForward(), { 0.0f, -1.0f, 0.0f }));
	for (const glm::vec3& axis : { glm::vec3(1.0f, 0.0f, 0.0f), { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } })
	{
		for (const glm::vec3& up : { axis, -axis, glm::vec3(0.0f) })
		{
			camera.LookAt(camera.Position + axis * 5.0f, up);
			CHECK(IsNear(camera.GetForward(), axis));
			CHECK(glm::length(camera.Rotation) == doctest::Approx(1.0));
		}
	}
}

TEST_CASE("Camera: between the world and the screen")
{
	Camera camera;
	camera.Position = { 0.0f, 1.0f, 5.0f };
	camera.FieldOfView = glm::half_pi<float>();
	const glm::vec2 screen = { 800.0f, 400.0f };
	const std::optional<glm::vec2> center = camera.WorldToScreen({ 0.0f, 1.0f, 0.0f }, screen);
	REQUIRE(center);
	CHECK(glm::distance(*center, { 400.0f, 200.0f }) < 0.01f);
	// 5 meters away, a view of 90 degrees shows 5 meters up from the center.
	const std::optional<glm::vec2> top = camera.WorldToScreen({ 0.0f, 6.0f, 0.0f }, screen);
	REQUIRE(top);
	CHECK(glm::distance(*top, { 400.0f, 0.0f }) < 0.01f);
	CHECK_FALSE(camera.WorldToScreen({ 0.0f, 1.0f, 6.0f }, screen));

	camera.LookAt({ 3.0f, -2.0f, -4.0f });
	const glm::vec2 position = { 123.0f, 321.0f };
	const Ray ray = camera.ScreenToRay(position, screen);
	CHECK(glm::length(ray.Direction) == doctest::Approx(1.0));
	const std::optional<glm::vec2> back = camera.WorldToScreen(ray.Origin + ray.Direction * 10.0f, screen);
	REQUIRE(back);
	CHECK(glm::distance(*back, position) < 0.01f);
}

TEST_CASE("Bounds: growing and moving")
{
	Bounds bounds;
	CHECK(bounds.IsEmpty());
	bounds.Add({ 1.0f, 2.0f, 3.0f });
	bounds.Add({ -1.0f, 0.0f, 5.0f });
	CHECK_FALSE(bounds.IsEmpty());
	CHECK(bounds.GetCenter() == glm::vec3(0.0f, 1.0f, 4.0f));
	CHECK(bounds.GetSize() == glm::vec3(2.0f, 2.0f, 2.0f));
	bounds.Add(Bounds());
	CHECK(bounds.GetSize() == glm::vec3(2.0f, 2.0f, 2.0f));

	// A cube of size 2 that is turned by 45 degrees is wider.
	glm::mat4 transform = glm::translate(glm::mat4(1.0f), { 10.0f, 0.0f, 0.0f });
	transform = glm::rotate(transform, glm::quarter_pi<float>(), { 0.0f, 1.0f, 0.0f });
	const Bounds cube = { glm::vec3(-1.0f), glm::vec3(1.0f) };
	const Bounds turned = cube.Transform(transform);
	CHECK(IsNear(turned.GetCenter(), { 10.0f, 0.0f, 0.0f }));
	CHECK(IsNear(turned.GetSize(), { 2.0f * glm::root_two<float>(), 2.0f, 2.0f * glm::root_two<float>() }));
	CHECK(Bounds().Transform(transform).IsEmpty());
}

TEST_CASE("Frustum: finds what a camera sees")
{
	Camera camera;
	camera.FieldOfView = glm::half_pi<float>();
	camera.NearPlane = 1.0f;
	const Frustum frustum(camera.GetViewProjection(1.0f));
	const auto isVisible = [&](const glm::vec3& center)
	{
		const bool box = frustum.IsVisible(center, glm::vec3(0.5f));
		CHECK(box == frustum.IsVisible(Bounds{ center - 0.5f, center + 0.5f }));
		CHECK(box == frustum.IsSphereVisible(center, 0.5f));
		return box;
	};
	CHECK(isVisible({ 0.0f, 0.0f, -5.0f }));
	CHECK(isVisible({ 0.0f, 0.0f, -100'000.0f })); // There is no far plane.
	CHECK(isVisible({ 5.2f, 0.0f, -5.0f })); // Partly inside
	CHECK_FALSE(isVisible({ 7.0f, 0.0f, -5.0f }));
	CHECK_FALSE(isVisible({ 0.0f, -7.0f, -5.0f }));
	CHECK_FALSE(isVisible({ 0.0f, 0.0f, 5.0f }));
	CHECK_FALSE(isVisible({ 0.0f, 0.0f, -0.4f })); // In front of the near plane
	CHECK_FALSE(frustum.IsVisible(Bounds()));

	// The view of a light: 10 meters wide, from 0 to 20 meters
	const glm::mat4 light = OrthographicProjection(-5.0f, 5.0f, -5.0f, 5.0f, 0.0f, 20.0f);
	const Frustum withNear(light);
	const Frustum withoutNear(light, false);
	const glm::vec3 behind = { 0.0f, 0.0f, 3.0f };
	CHECK_FALSE(withNear.IsVisible(behind, glm::vec3(1.0f)));
	CHECK(withoutNear.IsVisible(behind, glm::vec3(1.0f)));
	CHECK(withoutNear.IsVisible(glm::vec3(0.0f, 0.0f, -10.0f), glm::vec3(1.0f)));
	CHECK_FALSE(withoutNear.IsVisible(glm::vec3(0.0f, 0.0f, -22.0f), glm::vec3(1.0f)));
	CHECK_FALSE(withoutNear.IsVisible(glm::vec3(8.0f, 0.0f, 3.0f), glm::vec3(1.0f)));
}
