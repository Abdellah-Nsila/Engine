// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/MeshShapes.h"
#include "Engine/Core/Assert.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

namespace Engine
{

	// Adds a surface that is made of columns and rows. The function returns the vertex for a
	// place in the image, where (0, 0) is the top left and (1, 1) the bottom right corner.
	template <typename Function>
	static void AddGrid(MeshData& mesh, uint32_t columns, uint32_t rows, Function&& getVertex)
	{
		const auto first = static_cast<uint32_t>(mesh.Vertices.size());
		for (uint32_t row = 0; row <= rows; row++)
		{
			for (uint32_t column = 0; column <= columns; column++)
			{
				const glm::vec2 uv = glm::vec2(column, row) / glm::vec2(columns, rows);
				MeshVertex vertex = getVertex(uv);
				vertex.UV = uv;
				mesh.Vertices.push_back(vertex);
			}
		}

		const auto addTriangle = [&](uint32_t a, uint32_t b, uint32_t c)
		{
			// At the top of a sphere, all vertices of a row are at the same place.
			const auto isSame = [&](uint32_t i, uint32_t j)
			{ return glm::distance(mesh.Vertices[i].Position, mesh.Vertices[j].Position) < 1.0e-6f; };
			if (!isSame(a, b) && !isSame(b, c) && !isSame(c, a))
				mesh.Indices.insert(mesh.Indices.end(), { a, b, c });
		};
		for (uint32_t row = 0; row < rows; row++)
		{
			for (uint32_t column = 0; column < columns; column++)
			{
				const uint32_t topLeft = first + row * (columns + 1) + column;
				const uint32_t bottomLeft = topLeft + columns + 1;
				addTriangle(topLeft, bottomLeft, topLeft + 1);
				addTriangle(topLeft + 1, bottomLeft, bottomLeft + 1);
			}
		}
	}

	// Adds a flat round surface that looks up or down.
	static void AddDisc(MeshData& mesh, float height, float radius, uint32_t segments, bool looksUp)
	{
		const float side = looksUp ? 1.0f : -1.0f;
		const auto center = static_cast<uint32_t>(mesh.Vertices.size());
		MeshVertex vertex;
		vertex.Position = { 0.0f, height, 0.0f };
		vertex.Normal = { 0.0f, side, 0.0f };
		vertex.UV = { 0.5f, 0.5f };
		mesh.Vertices.push_back(vertex);
		for (uint32_t i = 0; i <= segments; i++)
		{
			const float angle = static_cast<float>(i) / static_cast<float>(segments) * glm::two_pi<float>();
			const glm::vec2 direction = { std::cos(angle), std::sin(angle) };
			vertex.Position = { direction.x * radius, height, -direction.y * radius * side };
			vertex.UV = direction * glm::vec2(0.5f, -0.5f) + 0.5f;
			mesh.Vertices.push_back(vertex);
			if (i > 0)
				mesh.Indices.insert(mesh.Indices.end(), { center, center + i, center + i + 1 });
		}
	}

	// Adds a surface around the Y axis. The profile gives the radius (x) and height (y) at a
	// place between top (0) and bottom (1), and the direction of the normal in the same way.
	template <typename Function>
	static void AddRoundSurface(MeshData& mesh, uint32_t segments, uint32_t rows, Function&& getProfile)
	{
		AddGrid(
			mesh, segments, rows,
			[&](const glm::vec2& uv)
			{
				const auto [position, normal] = getProfile(uv.y);
				const float angle = uv.x * glm::two_pi<float>();
				const float sine = std::sin(angle);
				const float cosine = std::cos(angle);
				MeshVertex vertex;
				vertex.Position = { sine * position.x, position.y, cosine * position.x };
				vertex.Normal = glm::normalize(glm::vec3(sine * normal.x, normal.y, cosine * normal.x));
				vertex.Tangent = { cosine, 0.0f, -sine, 1.0f };
				return vertex;
			});
	}

	struct ProfilePoint
	{
			glm::vec2 Position;
			glm::vec2 Normal;
	};

	MeshData CreateBox(const glm::vec3& size)
	{
		struct Side
		{
				glm::vec3 Normal;
				glm::vec3 Right;
		};
		static constexpr std::array<Side, 6> Sides = { {
			{ { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f } },
			{ { 0.0f, 0.0f, -1.0f }, { -1.0f, 0.0f, 0.0f } },
			{ { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f } },
			{ { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } },
			{ { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } },
			{ { 0.0f, -1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } },
		} };
		MeshData mesh;
		for (const Side& side : Sides)
		{
			const glm::vec3 up = glm::cross(side.Normal, side.Right);
			AddGrid(
				mesh, 1, 1,
				[&](const glm::vec2& uv)
				{
					MeshVertex vertex;
					vertex.Position =
						(side.Normal + side.Right * (uv.x * 2.0f - 1.0f) + up * (1.0f - uv.y * 2.0f)) * size * 0.5f;
					vertex.Normal = side.Normal;
					vertex.Tangent = glm::vec4(side.Right, 1.0f);
					return vertex;
				});
		}
		return mesh;
	}

	MeshData CreatePlane(const glm::vec2& size, uint32_t divisions)
	{
		MeshData mesh;
		AddGrid(
			mesh, std::max(divisions, 1u), std::max(divisions, 1u),
			[&](const glm::vec2& uv)
			{
				MeshVertex vertex;
				vertex.Position = { (uv.x - 0.5f) * size.x, 0.0f, (uv.y - 0.5f) * size.y };
				return vertex;
			});
		return mesh;
	}

	MeshData CreateSphere(float radius, uint32_t segments)
	{
		segments = std::max(segments, 3u);
		MeshData mesh;
		AddRoundSurface(
			mesh, segments, std::max(segments / 2, 2u),
			[&](float v)
			{
				const float angle = v * glm::pi<float>();
				const glm::vec2 direction = { std::sin(angle), std::cos(angle) };
				return ProfilePoint{ direction * radius, direction };
			});
		return mesh;
	}

	MeshData CreateCylinder(float radius, float height, uint32_t segments)
	{
		segments = std::max(segments, 3u);
		MeshData mesh;
		AddRoundSurface(
			mesh, segments, 1,
			[&](float v) { return ProfilePoint{ { radius, (0.5f - v) * height }, { 1.0f, 0.0f } }; });
		AddDisc(mesh, height * 0.5f, radius, segments, true);
		AddDisc(mesh, height * -0.5f, radius, segments, false);
		return mesh;
	}

	MeshData CreateCone(float radius, float height, uint32_t segments)
	{
		segments = std::max(segments, 3u);
		MeshData mesh;
		AddRoundSurface(
			mesh, segments, 1,
			[&](float v) { return ProfilePoint{ { radius * v, (0.5f - v) * height }, { height, radius } }; });
		AddDisc(mesh, height * -0.5f, radius, segments, false);
		return mesh;
	}

	MeshData CreateCapsule(float radius, float height, uint32_t segments)
	{
		segments = std::max(segments, 4u);
		const float straight = std::max(height * 0.5f - radius, 0.0f); // Half of the part without curves
		const uint32_t ringsPerEnd = std::max(segments / 4, 1u);
		const uint32_t rows = ringsPerEnd * 2 + 1;
		MeshData mesh;
		AddRoundSurface(
			mesh, segments, rows,
			[&](float v)
			{
				// The middle row is the straight part between the two round ends.
				const auto row = static_cast<uint32_t>(std::lround(v * static_cast<float>(rows)));
				const bool isTop = row <= ringsPerEnd;
				const float angle =
					static_cast<float>(isTop ? row : row - 1) / static_cast<float>(rows - 1) * glm::pi<float>();
				const glm::vec2 direction = { std::sin(angle), std::cos(angle) };
				return ProfilePoint{ direction * radius + glm::vec2(0.0f, isTop ? straight : -straight), direction };
			});
		// Spread the image evenly over the length of the surface, not over the rows.
		const float endLength = radius * glm::half_pi<float>();
		const float length = endLength * 2.0f + straight * 2.0f;
		for (MeshVertex& vertex : mesh.Vertices)
		{
			const float angle = std::acos(glm::clamp(vertex.Normal.y, -1.0f, 1.0f));
			const float isLowerEnd = vertex.Position.y < 0.0f ? 1.0f : 0.0f;
			vertex.UV.y = (angle * radius + isLowerEnd * straight * 2.0f) / length;
		}
		return mesh;
	}

}
