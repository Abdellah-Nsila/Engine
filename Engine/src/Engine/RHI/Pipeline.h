// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/Shader.h"

#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace Engine
{

	// The type of one vertex attribute. "Normalized" types are whole numbers in memory and
	// go from 0 to 1, or from -1 to 1, in the shader. They make vertices much smaller.
	enum class VertexFormat : uint8_t
	{
		Float,
		Float2,
		Float3,
		Float4,
		Half2,
		Half4,
		UByte4, // uvec4, for bone numbers
		UByte4Normalized, // For colors and bone weights
		Byte4Normalized,
		UShort2Normalized,
		Short2Normalized,
		Short4Normalized,
		Int1010102Normalized, // Three numbers with 10 bits and one with 2, for tangents
		UInt
	};

	[[nodiscard]] uint32_t GetVertexFormatSize(VertexFormat format);

	struct VertexAttribute
	{
			uint32_t Location = 0; // layout(location = N) in the shader
			VertexFormat Format = VertexFormat::Float3;
			uint32_t Offset = 0;

			bool operator==(const VertexAttribute&) const = default;
	};

	// How the data of one vertex buffer is arranged.
	struct VertexBufferLayout
	{
			VertexBufferLayout() = default;
			// Attributes that follow each other without gaps, with locations counting up:
			//   VertexBufferLayout({ VertexFormat::Float3, VertexFormat::Float2 })
			VertexBufferLayout(
				std::initializer_list<VertexFormat> formats, uint32_t firstLocation = 0, bool isPerInstance = false);

			uint32_t Stride = 0;
			bool IsPerInstance = false; // The data advances once per instance, not per vertex.
			std::vector<VertexAttribute> Attributes;

			bool operator==(const VertexBufferLayout&) const = default;
	};

	enum class Topology : uint8_t
	{
		Triangles,
		TriangleStrip,
		Lines,
		LineStrip,
		Points
	};

	enum class Cull : uint8_t
	{
		None,
		Back, // Triangles are visible from the side where their corners go counter-clockwise.
		Front
	};

	enum class Compare : uint8_t
	{
		Never,
		Less,
		Equal,
		LessOrEqual,
		Greater,
		NotEqual,
		GreaterOrEqual,
		Always
	};

	enum class Blend : uint8_t
	{
		None,
		Alpha, // Normal transparency
		PremultipliedAlpha, // The same, for colors that are already multiplied by alpha
		Additive // Adds light: fire, sparks
	};

	// Everything the GPU must know before it draws, except the data.
	struct PipelineDescription
	{
			Ref<Engine::Shader> Shader = {};
			std::vector<VertexBufferLayout> VertexBuffers = {};
			Engine::Topology Topology = Topology::Triangles;
			Engine::Cull Cull = Cull::Back;
			bool IsWireframe = false;

			// Depth is reversed: 1 is near and 0 is far. This gives far objects much better
			// precision. So "closer" means greater.
			bool DepthTest = true;
			bool DepthWrite = true;
			Compare DepthCompare = Compare::GreaterOrEqual;
			// Moves triangles away from the camera, or closer if negative. For shadow maps and
			// decals. The slope part grows with the angle between the surface and the camera.
			float DepthBias = 0.0f;
			float DepthBiasSlope = 0.0f;
			// Draws things in front of the near plane or behind the far plane with the depth of
			// that plane. Without it they are cut off. For shadow maps.
			bool DepthClamp = false;

			Engine::Blend Blend = Blend::None;
			std::string Name = {};
	};

	class Pipeline
	{
		public:
			static constexpr size_t MaxVertexBuffers = 8;

			virtual ~Pipeline() = default;

			Pipeline(const Pipeline&) = delete;
			Pipeline& operator=(const Pipeline&) = delete;

			[[nodiscard]] const PipelineDescription& GetDescription() const { return m_Description; }

		protected:
			explicit Pipeline(PipelineDescription description);

			PipelineDescription m_Description;
	};

}
