// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/BindGroup.h"
#include "Engine/RHI/CommandList.h"
#include "Engine/RHI/Pipeline.h"
#include "Engine/Renderer/Bounds.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	struct Material;

	struct MeshVertex
	{
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Normal = { 0.0f, 1.0f, 0.0f };
			// The direction in which U of the image grows. W is 1, or -1 if the image is mirrored.
			glm::vec4 Tangent = { 1.0f, 0.0f, 0.0f, 1.0f };
			glm::vec2 UV = { 0.0f, 0.0f };
			glm::vec4 Color = { 1.0f, 1.0f, 1.0f, 1.0f }; // Multiplied with the material
	};

	// The triangles of a mesh that have the same material.
	struct MeshPart
	{
			uint32_t FirstIndex = 0;
			uint32_t IndexCount = 0;
			uint32_t MaterialIndex = 0;
			Bounds Box = {}; // Mesh calculates it.
			std::string Name = {};
	};

	// A mesh in normal memory. Three indices make a triangle, which is visible from the side
	// where its corners go counter-clockwise.
	struct MeshData
	{
			std::vector<MeshVertex> Vertices;
			std::vector<uint32_t> Indices;
			std::vector<MeshPart> Parts; // Without parts, everything uses the first material.

			// Gives every triangle a smooth transition to its neighbours that use the same vertices.
			void CalculateNormals();
			// Needed for normal maps. Uses the normals and the UVs.
			void CalculateTangents();
			// Adds another mesh, moved by the transform. All triangles use the given material.
			void Append(const MeshData& other, const glm::mat4& transform, uint32_t materialIndex = 0);
	};

	// Only the triangles, for physics and for clicks with the mouse. Three indices make one.
	struct MeshShape
	{
			std::vector<glm::vec3> Vertices;
			std::vector<uint32_t> Indices;
	};

	// A mesh on the GPU.
	class Mesh
	{
		public:
			explicit Mesh(const MeshData& data, std::string name = "Mesh");

			[[nodiscard]] const std::string& GetName() const { return m_Name; }
			[[nodiscard]] const Bounds& GetBounds() const { return m_Bounds; }
			[[nodiscard]] std::span<const MeshPart> GetParts() const { return m_Parts; }

			// Stays in normal memory.
			[[nodiscard]] const MeshShape& GetShape() const { return m_Shape; }

			// Used where a draw call gives no other material. Can be empty.
			std::vector<Ref<const Material>> Materials;

			// For renderers. The positions are separate, because shadows need nothing else.
			[[nodiscard]] const BufferRange& GetPositions() const { return m_Positions; }
			[[nodiscard]] const BufferRange& GetAttributes() const { return m_Attributes; }
			[[nodiscard]] const BufferRange& GetIndices() const { return m_Indices; }
			[[nodiscard]] IndexFormat GetIndexFormat() const { return m_IndexFormat; }

			// Locations 0 (position) and 1 to 4 (normal, tangent, UV, color). See MeshVertex.glsl.
			[[nodiscard]] static VertexBufferLayout GetPositionLayout();
			[[nodiscard]] static VertexBufferLayout GetAttributeLayout();

		private:
			std::string m_Name;
			Bounds m_Bounds;
			std::vector<MeshPart> m_Parts;
			MeshShape m_Shape;
			BufferRange m_Positions;
			BufferRange m_Attributes;
			BufferRange m_Indices;
			IndexFormat m_IndexFormat = IndexFormat::UInt32;
	};

}
