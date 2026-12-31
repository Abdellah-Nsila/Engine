// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestGraphics.h"

#include "Engine/Renderer/Mesh.h"
#include "Engine/Renderer/MeshShapes.h"

#include <doctest/doctest.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

using namespace Engine;
using Tests::GraphicsFixture;

static Bounds GetBounds(const MeshData& mesh)
{
	Bounds bounds;
	for (const MeshVertex& vertex : mesh.Vertices)
		bounds.Add(vertex.Position);
	return bounds;
}

// Checks everything that a renderer expects from a mesh.
static void CheckMesh(const MeshData& mesh, const glm::vec3& expectedSize)
{
	REQUIRE(mesh.Indices.size() % 3 == 0);
	REQUIRE_FALSE(mesh.Indices.empty());
	CHECK(glm::distance(GetBounds(mesh).GetSize(), expectedSize) < 0.02f);

	for (const MeshVertex& vertex : mesh.Vertices)
	{
		REQUIRE(glm::length(vertex.Normal) == doctest::Approx(1.0));
		REQUIRE(glm::length(glm::vec3(vertex.Tangent)) == doctest::Approx(1.0));
		REQUIRE(std::abs(glm::dot(vertex.Normal, glm::vec3(vertex.Tangent))) < 1.0e-4f);
		REQUIRE(vertex.UV.x >= 0.0f);
		REQUIRE(vertex.UV.x <= 1.0f);
		REQUIRE(vertex.UV.y >= 0.0f);
		REQUIRE(vertex.UV.y <= 1.0f);
	}

	MeshData calculated = mesh;
	calculated.CalculateTangents();
	for (size_t i = 0; i < mesh.Indices.size(); i += 3)
	{
		const MeshVertex& a = mesh.Vertices[mesh.Indices[i]];
		const MeshVertex& b = mesh.Vertices[mesh.Indices[i + 1]];
		const MeshVertex& c = mesh.Vertices[mesh.Indices[i + 2]];
		const glm::vec3 normal = glm::cross(b.Position - a.Position, c.Position - a.Position);
		REQUIRE(glm::length(normal) > 1.0e-8f);
		// The visible side is outside, and the normals agree.
		const glm::vec3 average = a.Normal + b.Normal + c.Normal;
		REQUIRE(glm::dot(glm::normalize(normal), glm::normalize(average)) > 0.8f);
		// Images are not mirrored. The signs of the corners must be equal for this.
		const glm::vec2 edge1 = b.UV - a.UV;
		const glm::vec2 edge2 = c.UV - a.UV;
		REQUIRE(edge1.x * edge2.y - edge1.y * edge2.x < 0.0f); // V grows downwards.
	}
	for (const uint32_t i : mesh.Indices)
	{
		REQUIRE(calculated.Vertices[i].Tangent.w == mesh.Vertices[i].Tangent.w);
		REQUIRE(glm::dot(glm::vec3(calculated.Vertices[i].Tangent), glm::vec3(mesh.Vertices[i].Tangent)) > 0.7f);
	}
}

TEST_CASE("Mesh shapes: size, direction of triangles, normals, tangents and UVs")
{
	SUBCASE("Box")
	{
		CheckMesh(CreateBox({ 1.0f, 2.0f, 3.0f }), { 1.0f, 2.0f, 3.0f });
	}
	SUBCASE("Plane")
	{
		CheckMesh(CreatePlane({ 4.0f, 2.0f }, 3), { 4.0f, 0.0f, 2.0f });
	}
	SUBCASE("Sphere")
	{
		CheckMesh(CreateSphere(2.0f), { 4.0f, 4.0f, 4.0f });
	}
	SUBCASE("Cylinder")
	{
		CheckMesh(CreateCylinder(1.0f, 3.0f), { 2.0f, 3.0f, 2.0f });
	}
	SUBCASE("Cone")
	{
		CheckMesh(CreateCone(1.0f, 3.0f), { 2.0f, 3.0f, 2.0f });
	}
	SUBCASE("Capsule")
	{
		CheckMesh(CreateCapsule(0.5f, 3.0f), { 1.0f, 3.0f, 1.0f });
	}
	SUBCASE("Capsule without a straight part")
	{
		CheckMesh(CreateCapsule(0.5f, 1.0f), { 1.0f, 1.0f, 1.0f });
	}
	SUBCASE("Smallest number of segments")
	{
		CHECK_FALSE(CreateSphere(1.0f, 0).Indices.empty());
		CHECK_FALSE(CreateCylinder(1.0f, 1.0f, 0).Indices.empty());
		CHECK_FALSE(CreateCone(1.0f, 1.0f, 0).Indices.empty());
		CHECK_FALSE(CreateCapsule(1.0f, 3.0f, 0).Indices.empty());
		CHECK_FALSE(CreatePlane({ 1.0f, 1.0f }, 0).Indices.empty());
	}
}

TEST_CASE("Mesh data: normals from triangles")
{
	MeshData mesh = CreateSphere(1.0f, 32);
	for (MeshVertex& vertex : mesh.Vertices)
		vertex.Normal = { 0.0f, 0.0f, 0.0f };
	mesh.CalculateNormals();
	for (const uint32_t i : mesh.Indices)
		REQUIRE(glm::dot(mesh.Vertices[i].Normal, glm::normalize(mesh.Vertices[i].Position)) > 0.98f);

	// A mirrored image gives a negative W.
	MeshData mirrored = CreateBox();
	for (MeshVertex& vertex : mirrored.Vertices)
		vertex.UV.x = 1.0f - vertex.UV.x;
	mirrored.CalculateTangents();
	for (const MeshVertex& vertex : mirrored.Vertices)
		REQUIRE(vertex.Tangent.w == -1.0f);

	// Without UVs there is no direction, but the tangent must still be usable.
	MeshData withoutUVs = CreateBox();
	for (MeshVertex& vertex : withoutUVs.Vertices)
		vertex.UV = { 0.0f, 0.0f };
	withoutUVs.CalculateTangents();
	for (const MeshVertex& vertex : withoutUVs.Vertices)
		REQUIRE(glm::length(glm::vec3(vertex.Tangent)) == doctest::Approx(1.0));
}

TEST_CASE("Mesh data: combining meshes")
{
	MeshData mesh = CreateBox();
	mesh.Append(CreateBox(), glm::translate(glm::mat4(1.0f), { 5.0f, 0.0f, 0.0f }), 0);
	REQUIRE(mesh.Parts.size() == 1); // The same material
	CHECK(mesh.Parts[0].IndexCount == 72);
	CHECK(GetBounds(mesh).GetSize() == glm::vec3(6.0f, 1.0f, 1.0f));

	// Mirrored and stretched, with another material
	glm::mat4 transform = glm::translate(glm::mat4(1.0f), { 0.0f, 5.0f, 0.0f });
	transform = glm::scale(transform, { -1.0f, 2.0f, 1.0f });
	MeshData tower;
	tower.Append(CreateSphere(), transform, 3);
	REQUIRE(tower.Parts.size() == 1);
	CHECK(tower.Parts[0].MaterialIndex == 3);
	for (size_t i = 0; i < tower.Indices.size(); i += 3)
	{
		const MeshVertex& a = tower.Vertices[tower.Indices[i]];
		const MeshVertex& b = tower.Vertices[tower.Indices[i + 1]];
		const MeshVertex& c = tower.Vertices[tower.Indices[i + 2]];
		const glm::vec3 normal = glm::cross(b.Position - a.Position, c.Position - a.Position);
		REQUIRE(glm::dot(normal, a.Position - glm::vec3(0.0f, 5.0f, 0.0f)) > 0.0f);
		REQUIRE(glm::dot(normal, a.Normal) > 0.0f);
	}
	mesh.Append(tower, glm::mat4(1.0f), 3);
	REQUIRE(mesh.Parts.size() == 2);
	CHECK(mesh.Parts[1].FirstIndex == 72);
	CHECK(mesh.Parts[1].IndexCount == tower.Indices.size());
}

TEST_CASE_FIXTURE(GraphicsFixture, "Mesh: bounds and index formats")
{
	MeshData data = CreateBox({ 2.0f, 2.0f, 2.0f });
	data.Append(CreateBox(), glm::translate(glm::mat4(1.0f), { 10.0f, 0.0f, 0.0f }), 1);
	const Mesh mesh(data, "Two boxes");
	REQUIRE(mesh.GetParts().size() == 2);
	CHECK(mesh.GetBounds().Min == glm::vec3(-1.0f, -1.0f, -1.0f));
	CHECK(mesh.GetBounds().Max == glm::vec3(10.5f, 1.0f, 1.0f));
	CHECK(mesh.GetParts()[1].Box.Min == glm::vec3(9.5f, -0.5f, -0.5f));
	CHECK(mesh.GetIndexFormat() == IndexFormat::UInt16);

	const Mesh large(CreatePlane({ 1.0f, 1.0f }, 300), "Large");
	CHECK(large.GetIndexFormat() == IndexFormat::UInt32);
	CHECK(Mesh::GetPositionLayout().Stride == 12);
	CHECK(Mesh::GetAttributeLayout().Stride == 20);
}
