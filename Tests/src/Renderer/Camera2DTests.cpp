// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/Camera2D.h"
#include "Engine/Renderer/Color.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

using namespace Engine;

static bool IsNear(const glm::vec2& a, const glm::vec2& b)
{
	return glm::distance(a, b) < 1.0e-4f;
}

TEST_CASE("2D camera: the view has the right size and center")
{
	Camera2D camera;
	camera.Position = { 5.0f, -2.0f };
	camera.Height = 4.0f;
	const glm::mat4 matrix = camera.GetViewProjection(2.0f); // 8 wide, 4 high
	const auto project = [&](float x, float y) { return glm::vec2(matrix * glm::vec4(x, y, 0.0f, 1.0f)); };
	CHECK(IsNear(project(5.0f, -2.0f), { 0.0f, 0.0f }));
	CHECK(IsNear(project(9.0f, 0.0f), { 1.0f, 1.0f }));
	CHECK(IsNear(project(1.0f, -4.0f), { -1.0f, -1.0f }));

	// A camera that turns to the left sees the world turn to the right.
	camera.Rotation = glm::half_pi<float>();
	const glm::mat4 turned = camera.GetViewProjection(1.0f);
	CHECK(IsNear(glm::vec2(turned * glm::vec4(5.0f, 0.0f, 0.0f, 1.0f)), { 1.0f, 0.0f }));
}

TEST_CASE("2D camera: positions on the screen")
{
	Camera2D camera;
	camera.Position = { 1.0f, 2.0f };
	camera.Height = 10.0f;
	const glm::vec2 screen = { 800.0f, 400.0f };
	CHECK(IsNear(camera.ScreenToWorld({ 400.0f, 200.0f }, screen), camera.Position));
	CHECK(IsNear(camera.ScreenToWorld({ 0.0f, 0.0f }, screen), { -9.0f, 7.0f })); // Top left
	CHECK(IsNear(camera.WorldToScreen({ 11.0f, -3.0f }, screen), { 800.0f, 400.0f }));

	camera.Rotation = 0.7f;
	const glm::vec2 position = { 123.0f, 321.0f };
	const glm::vec2 world = camera.ScreenToWorld(position, screen);
	CHECK(glm::distance(camera.WorldToScreen(world, screen), position) < 0.01f);

	// The matrix agrees with these functions.
	const glm::vec2 clip = glm::vec2(camera.GetViewProjection(2.0f) * glm::vec4(world, 0.0f, 1.0f));
	const glm::vec2 fromMatrix = (clip * glm::vec2(0.5f, -0.5f) + 0.5f) * screen;
	CHECK(glm::distance(fromMatrix, position) < 0.01f);
}

TEST_CASE("Color: sRGB and linear light")
{
	CHECK(Color::Hex(0xFFFFFF) == Color::White);
	CHECK(Color::Hex(0x000000, 0.0f) == Color::Transparent);
	const glm::vec4 orange = Color::Hex(0xFF8000, 0.5f);
	CHECK(orange.r == doctest::Approx(1.0));
	CHECK(orange.g == doctest::Approx(0.2159).epsilon(0.001));
	CHECK(orange.b == 0.0f);
	CHECK(orange.a == 0.5f);
	for (const float value : { 0.0f, 0.01f, 0.04f, 0.2f, 0.7f, 1.0f })
		CHECK(Color::LinearToSrgb(Color::SrgbToLinear(glm::vec3(value))).r == doctest::Approx(value));
}
