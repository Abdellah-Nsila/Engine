// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/LightGrid.h"

#include "Engine/Core/Random.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <algorithm>

using namespace Engine;

static constexpr glm::vec2 ScreenSize = { 1920.0f, 1080.0f };

// The lights of the cell that the shader looks at. Must work like Lights.glsl.
static std::span<const uint32_t> GetLightsAt(const LightGrid& grid, const glm::vec2& pixel, float distance)
{
	const float slice =
		std::clamp(std::log2(distance) * LightGrid::GetSliceScale() + 1.0f, 0.0f, float(LightGrid::Slices - 1));
	const auto column = static_cast<uint32_t>(pixel.x * float(LightGrid::Columns) / ScreenSize.x);
	const auto row = static_cast<uint32_t>(pixel.y * float(LightGrid::Rows) / ScreenSize.y);
	const size_t index = (static_cast<size_t>(slice) * LightGrid::Rows + row) * LightGrid::Columns + column;
	const glm::uvec2 cell = grid.GetCells()[index];
	return grid.GetNumbers().subspan(cell.x, cell.y);
}

TEST_CASE("Light grid: every point finds all lights that reach it")
{
	Random random(11);
	for (int run = 0; run < 20; run++)
	{
		Camera camera;
		camera.Position = random.Direction3D() * 50.0f;
		camera.Rotation = glm::quatLookAt(random.Direction3D(), glm::vec3(0.0f, 1.0f, 0.0f));
		camera.FieldOfView = glm::radians(random.Range(30.0f, 100.0f));

		LightGrid grid;
		std::vector<PointLight> points;
		std::vector<SpotLight> spots;
		const auto getPosition = [&] { return camera.Position + random.Direction3D() * random.Range(0.0f, 80.0f); };
		for (int i = 0; i < 40; i++)
		{
			points.push_back({ .Position = getPosition(), .Range = random.Range(0.5f, 30.0f) });
			grid.Add(points.back());
		}
		for (int i = 0; i < 40; i++)
		{
			const float outer = random.Range(0.1f, 1.5f);
			spots.push_back(
				{
					.Position = getPosition(),
					.Direction = random.Direction3D() * 3.0f,
					.Range = random.Range(0.5f, 40.0f),
					.InnerAngle = outer * 0.5f,
					.OuterAngle = outer,
				});
			grid.Add(spots.back());
		}
		grid.Build(camera, ScreenSize.x / ScreenSize.y);
		REQUIRE(grid.GetLightCount() == 80);

		int hits = 0;
		int missing = 0;
		for (int i = 0; i < 2000; i++)
		{
			const glm::vec2 pixel = { random.Range(0.0f, ScreenSize.x), random.Range(0.0f, ScreenSize.y) };
			const float distance = random.Chance(0.5f) ? random.Range(0.1f, 5.0f) : random.Range(0.1f, 100.0f);
			const glm::vec3 direction = camera.ScreenToRay(pixel, ScreenSize).Direction;
			const glm::vec3 position =
				camera.Position + direction * (distance / glm::dot(direction, camera.GetForward()));
			const std::span<const uint32_t> found = GetLightsAt(grid, pixel, distance);

			const auto check = [&](uint32_t light, bool isLit)
			{
				if (!isLit)
					return;
				hits++;
				missing += std::ranges::find(found, light) == found.end() ? 1 : 0;
			};
			for (uint32_t light = 0; light < points.size(); light++)
				check(light, glm::distance(points[light].Position, position) < points[light].Range);
			for (uint32_t light = 0; light < spots.size(); light++)
			{
				const SpotLight& spot = spots[light];
				const glm::vec3 offset = position - spot.Position;
				const float angle = std::acos(glm::dot(glm::normalize(offset), glm::normalize(spot.Direction)));
				check(light + 40, glm::length(offset) < spot.Range && angle < spot.OuterAngle);
			}
		}
		CHECK(hits > 100);
		CHECK(missing == 0);
	}
}

TEST_CASE("Light grid: small lights reach only a few cells")
{
	Camera camera;
	LightGrid grid;
	grid.Add(PointLight{ .Position = { 0.5f, 0.5f, -10.0f }, .Range = 0.5f });
	grid.Build(camera, ScreenSize.x / ScreenSize.y);
	CHECK(grid.GetNumbers().size() >= 1);
	CHECK(grid.GetNumbers().size() <= 16);

	// Lights that the camera cannot see
	grid.Clear();
	grid.Add(PointLight{ .Position = { 0.0f, 0.0f, 20.0f }, .Range = 10.0f });
	grid.Add(PointLight{ .Position = { 100.0f, 0.0f, -10.0f }, .Range = 10.0f });
	grid.Add(SpotLight{ .Position = { 0.0f, 0.0f, 1.0f }, .Direction = { 0.0f, 0.0f, 1.0f }, .Range = 100.0f });
	grid.Build(camera, ScreenSize.x / ScreenSize.y);
	CHECK(grid.GetNumbers().empty());

	// Without lights there is no grid.
	grid.Clear();
	grid.Build(camera, ScreenSize.x / ScreenSize.y);
	CHECK(grid.GetCells().empty());
}

TEST_CASE("Light grid: ignores lights that cannot shine")
{
	LightGrid grid;
	grid.Add(PointLight{ .Range = 0.0f });
	grid.Add(SpotLight{ .Direction = { 0.0f, 0.0f, 0.0f } });
	grid.Add(SpotLight{ .OuterAngle = 0.0f });
	CHECK(grid.GetLightCount() == 0);
}
