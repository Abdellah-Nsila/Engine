// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/DebugLines.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

using namespace Engine;

static Bounds GetBounds(const DebugLines& lines)
{
	Bounds bounds;
	for (const DebugLines::Vertex& vertex : lines.GetVertices())
		bounds.Add(vertex.Position);
	return bounds;
}

TEST_CASE("Debug lines: boxes have twelve edges")
{
	DebugLines lines;
	lines.AddBox(Bounds{ { -1.0f, 0.0f, 2.0f }, { 1.0f, 3.0f, 6.0f } }, { 1.0f, 0.0f, 0.0f });
	REQUIRE(lines.GetVertices().size() == 24);
	CHECK(GetBounds(lines).Min == glm::vec3(-1.0f, 0.0f, 2.0f));
	CHECK(GetBounds(lines).Max == glm::vec3(1.0f, 3.0f, 6.0f));
	// Each edge runs along one axis, and the lengths of all edges are four times the size.
	float length = 0.0f;
	for (size_t i = 0; i < 24; i += 2)
	{
		const glm::vec3 edge = glm::abs(lines.GetVertices()[i].Position - lines.GetVertices()[i + 1].Position);
		CHECK(glm::max(edge.x, glm::max(edge.y, edge.z)) == edge.x + edge.y + edge.z);
		length += edge.x + edge.y + edge.z;
	}
	CHECK(length == doctest::Approx(4.0f * (2.0f + 3.0f + 4.0f)));

	lines.Clear();
	lines.AddBox(Bounds(), { 1.0f, 0.0f, 0.0f });
	CHECK(lines.GetVertices().empty());
}

TEST_CASE("Debug lines: circles, spheres and arrows")
{
	const glm::vec3 center = { 1.0f, 2.0f, 3.0f };
	DebugLines lines;
	lines.AddSphere(center, 2.0f, { 0.0f, 1.0f, 0.0f });
	for (const DebugLines::Vertex& vertex : lines.GetVertices())
		CHECK(glm::distance(vertex.Position, center) == doctest::Approx(2.0f));

	const glm::vec3 axis = { 1.0f, 2.0f, 0.5f };
	lines.Clear();
	lines.AddCircle(center, axis, 2.0f, { 0.0f, 1.0f, 0.0f });
	for (const DebugLines::Vertex& vertex : lines.GetVertices())
		CHECK(glm::dot(vertex.Position - center, axis) == doctest::Approx(0.0f).epsilon(0.001));

	// An arrow without a length has no tip.
	lines.Clear();
	lines.AddArrow(center, center, { 0.0f, 1.0f, 0.0f });
	CHECK(lines.GetVertices().size() == 2);
	lines.Clear();
	lines.AddArrow(center, center + axis, { 0.0f, 1.0f, 0.0f });
	CHECK(lines.GetVertices().size() == 10);
}

TEST_CASE("Debug lines: capsules")
{
	DebugLines lines;
	const glm::vec3 from = { 1.0f, 0.0f, 0.0f };
	const glm::vec3 to = { 1.0f, 3.0f, 0.0f };
	lines.AddCapsule(from, to, 0.5f, glm::vec3(1.0f));
	const Bounds bounds = GetBounds(lines);
	CHECK(glm::distance(bounds.Min, { 0.5f, -0.5f, -0.5f }) < 0.001f);
	CHECK(glm::distance(bounds.Max, { 1.5f, 3.5f, 0.5f }) < 0.001f);
	for (const DebugLines::Vertex& vertex : lines.GetVertices())
	{
		const float height = glm::clamp(vertex.Position.y, from.y, to.y);
		CHECK(glm::distance(vertex.Position, { 1.0f, height, 0.0f }) == doctest::Approx(0.5f));
	}

	// Without a length, it is a ball.
	lines.Clear();
	lines.AddCapsule(from, from, 0.5f, glm::vec3(1.0f));
	CHECK(glm::distance(GetBounds(lines).Max, { 1.5f, 0.5f, 0.5f }) < 0.001f);
}
