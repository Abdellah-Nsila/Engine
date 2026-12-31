// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Core/Assert.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/packing.hpp>

namespace Engine
{

	namespace
	{

		// Everything except the position, 20 bytes instead of 52
		struct PackedAttributes
		{
				glm::i16vec2 Normal;
				uint32_t Tangent;
				glm::vec2 UV;
				uint32_t Color;
		};

		// Folds the surface of an octahedron into a square. This keeps a direction in two
		// numbers, more exactly than three smaller ones could. MeshVertex.glsl does the opposite.
		glm::i16vec2 PackDirection(glm::vec3 direction)
		{
			direction /= std::abs(direction.x) + std::abs(direction.y) + std::abs(direction.z);
			glm::vec2 result = direction;
			if (direction.z < 0.0f)
			{
				result.x = (1.0f - std::abs(direction.y)) * (direction.x >= 0.0f ? 1.0f : -1.0f);
				result.y = (1.0f - std::abs(direction.x)) * (direction.y >= 0.0f ? 1.0f : -1.0f);
			}
			return glm::round(glm::clamp(result, -1.0f, 1.0f) * 32767.0f);
		}

		glm::vec3 NormalizeOr(const glm::vec3& vector, const glm::vec3& fallback)
		{
			const float length = glm::length(vector);
			return length > 1.0e-20f ? vector / length : fallback;
		}

		// Any direction at a right angle to the normal
		glm::vec3 GetPerpendicular(const glm::vec3& normal)
		{
			const glm::vec3 axis =
				std::abs(normal.x) < 0.9f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
			return glm::normalize(glm::cross(axis, normal));
		}

	}

	void MeshData::CalculateNormals()
	{
		for (MeshVertex& vertex : Vertices)
			vertex.Normal = glm::vec3(0.0f);
		for (size_t i = 0; i + 2 < Indices.size(); i += 3)
		{
			MeshVertex& a = Vertices[Indices[i]];
			MeshVertex& b = Vertices[Indices[i + 1]];
			MeshVertex& c = Vertices[Indices[i + 2]];
			// The length of the cross product is the area, so large triangles count more.
			const glm::vec3 normal = glm::cross(b.Position - a.Position, c.Position - a.Position);
			a.Normal += normal;
			b.Normal += normal;
			c.Normal += normal;
		}
		for (MeshVertex& vertex : Vertices)
			vertex.Normal = NormalizeOr(vertex.Normal, { 0.0f, 1.0f, 0.0f });
	}

	void MeshData::CalculateTangents()
	{
		std::vector<glm::vec3> tangents(Vertices.size(), glm::vec3(0.0f));
		std::vector<glm::vec3> bitangents(Vertices.size(), glm::vec3(0.0f));
		for (size_t i = 0; i + 2 < Indices.size(); i += 3)
		{
			const MeshVertex& a = Vertices[Indices[i]];
			const MeshVertex& b = Vertices[Indices[i + 1]];
			const MeshVertex& c = Vertices[Indices[i + 2]];
			const glm::vec3 edge1 = b.Position - a.Position;
			const glm::vec3 edge2 = c.Position - a.Position;
			const glm::vec2 uv1 = b.UV - a.UV;
			const glm::vec2 uv2 = c.UV - a.UV;
			const float area = uv1.x * uv2.y - uv2.x * uv1.y;
			if (std::abs(area) < 1.0e-20f)
				continue; // All corners have the same place in the image.
			const glm::vec3 tangent = (edge1 * uv2.y - edge2 * uv1.y) / area;
			const glm::vec3 bitangent = (edge2 * uv1.x - edge1 * uv2.x) / area;
			for (size_t corner = 0; corner < 3; corner++)
			{
				tangents[Indices[i + corner]] += tangent;
				bitangents[Indices[i + corner]] += bitangent;
			}
		}
		for (size_t i = 0; i < Vertices.size(); i++)
		{
			MeshVertex& vertex = Vertices[i];
			const glm::vec3 projected = tangents[i] - vertex.Normal * glm::dot(vertex.Normal, tangents[i]);
			const glm::vec3 tangent = NormalizeOr(projected, GetPerpendicular(vertex.Normal));
			// V grows downwards, so this points down, and the cross product points up. If both
			// point to the same side, the image is mirrored.
			const bool isMirrored = glm::dot(glm::cross(vertex.Normal, tangent), bitangents[i]) > 0.0f;
			vertex.Tangent = glm::vec4(tangent, isMirrored ? -1.0f : 1.0f);
		}
	}

	void MeshData::Append(const MeshData& other, const glm::mat4& transform, uint32_t materialIndex)
	{
		if (Parts.empty() && !Indices.empty())
			Parts.push_back({ .IndexCount = static_cast<uint32_t>(Indices.size()) });

		const auto firstVertex = static_cast<uint32_t>(Vertices.size());
		const auto firstIndex = static_cast<uint32_t>(Indices.size());
		const glm::mat3 normalTransform = glm::inverseTranspose(glm::mat3(transform));
		const bool isMirrored = glm::determinant(glm::mat3(transform)) < 0.0f;
		for (MeshVertex vertex : other.Vertices)
		{
			vertex.Position = transform * glm::vec4(vertex.Position, 1.0f);
			vertex.Normal = NormalizeOr(normalTransform * vertex.Normal, vertex.Normal);
			const glm::vec3 tangent = glm::mat3(transform) * glm::vec3(vertex.Tangent);
			vertex.Tangent = { NormalizeOr(tangent, glm::vec3(vertex.Tangent)),
							   isMirrored ? -vertex.Tangent.w : vertex.Tangent.w };
			Vertices.push_back(vertex);
		}
		for (size_t i = 0; i + 2 < other.Indices.size(); i += 3)
		{
			// A mirrored triangle would show its back.
			const size_t second = isMirrored ? 2 : 1;
			Indices.push_back(firstVertex + other.Indices[i]);
			Indices.push_back(firstVertex + other.Indices[i + second]);
			Indices.push_back(firstVertex + other.Indices[i + 3 - second]);
		}

		// Parts with the same material that follow each other become one.
		const auto count = static_cast<uint32_t>(Indices.size()) - firstIndex;
		if (!Parts.empty() && Parts.back().MaterialIndex == materialIndex &&
			Parts.back().FirstIndex + Parts.back().IndexCount == firstIndex)
			Parts.back().IndexCount += count;
		else
			Parts.push_back({ .FirstIndex = firstIndex, .IndexCount = count, .MaterialIndex = materialIndex });
	}

	Mesh::Mesh(const MeshData& data, std::string name) : m_Name(std::move(name)), m_Parts(data.Parts)
	{
		ENGINE_PROFILE_FUNCTION();
		ENGINE_CORE_ASSERT(!data.Vertices.empty() && data.Indices.size() >= 3, "The mesh '{}' is empty.", m_Name);

		std::vector<glm::vec3>& positions = m_Shape.Vertices;
		m_Shape.Indices = data.Indices;
		std::vector<PackedAttributes> attributes;
		positions.reserve(data.Vertices.size());
		attributes.reserve(data.Vertices.size());
		for (const MeshVertex& vertex : data.Vertices)
		{
			positions.push_back(vertex.Position);
			attributes.push_back(
				{
					.Normal = PackDirection(vertex.Normal),
					.Tangent = glm::packSnorm3x10_1x2(vertex.Tangent),
					.UV = vertex.UV,
					.Color = glm::packUnorm4x8(vertex.Color),
				});
		}

		if (m_Parts.empty())
			m_Parts.push_back({ .IndexCount = static_cast<uint32_t>(data.Indices.size()) });
		for (MeshPart& part : m_Parts)
		{
			part.Box = {};
			for (uint32_t i = 0; i < part.IndexCount; i++)
				part.Box.Add(positions[data.Indices[part.FirstIndex + i]]);
			m_Bounds.Add(part.Box);
		}

		Device& device = Device::Get();
		m_Positions = { device.CreateBuffer(
			BufferUsage::Vertex, std::span<const glm::vec3>(positions), m_Name + " positions") };
		m_Attributes = { device.CreateBuffer(
			BufferUsage::Vertex, std::span<const PackedAttributes>(attributes), m_Name + " attributes") };
		if (data.Vertices.size() <= std::numeric_limits<uint16_t>::max())
		{
			// Half the memory for all but very large meshes
			const std::vector<uint16_t> indices(data.Indices.begin(), data.Indices.end());
			m_IndexFormat = IndexFormat::UInt16;
			m_Indices = { device.CreateBuffer(
				BufferUsage::Index, std::span<const uint16_t>(indices), m_Name + " indices") };
		}
		else
			m_Indices = { device.CreateBuffer(
				BufferUsage::Index, std::span<const uint32_t>(data.Indices), m_Name + " indices") };
	}

	VertexBufferLayout Mesh::GetPositionLayout()
	{
		return { VertexFormat::Float3 };
	}

	VertexBufferLayout Mesh::GetAttributeLayout()
	{
		const VertexBufferLayout layout(
			{ VertexFormat::Short2Normalized, VertexFormat::Int1010102Normalized, VertexFormat::Float2,
			  VertexFormat::UByte4Normalized },
			1);
		ENGINE_CORE_ASSERT(layout.Stride == sizeof(PackedAttributes));
		return layout;
	}

}
