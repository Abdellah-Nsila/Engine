// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/RHI/Pipeline.h"
#include "Engine/Core/Assert.h"

namespace Engine
{

	Pipeline::Pipeline(PipelineDescription description) : m_Description(std::move(description))
	{
		ENGINE_CORE_ASSERT(m_Description.Shader, "The pipeline '{}' has no shader.", m_Description.Name);
		if (m_Description.VertexBuffers.size() > MaxVertexBuffers)
		{
			ENGINE_CORE_ERROR(
				"The pipeline '{}' uses {} vertex buffers, but only {} are possible.", m_Description.Name,
				m_Description.VertexBuffers.size(), MaxVertexBuffers);
			m_Description.VertexBuffers.resize(MaxVertexBuffers);
		}
	}

	uint32_t GetVertexFormatSize(VertexFormat format)
	{
		switch (format)
		{
			case VertexFormat::Float:
			case VertexFormat::Half2:
			case VertexFormat::UByte4:
			case VertexFormat::UByte4Normalized:
			case VertexFormat::Byte4Normalized:
			case VertexFormat::UShort2Normalized:
			case VertexFormat::Int1010102Normalized:
			case VertexFormat::Short2Normalized:
			case VertexFormat::UInt: return 4;
			case VertexFormat::Float2:
			case VertexFormat::Half4:
			case VertexFormat::Short4Normalized: return 8;
			case VertexFormat::Float3: return 12;
			case VertexFormat::Float4: return 16;
		}
		return 0;
	}

	VertexBufferLayout::VertexBufferLayout(
		std::initializer_list<VertexFormat> formats, uint32_t firstLocation, bool isPerInstance)
		: IsPerInstance(isPerInstance)
	{
		for (const VertexFormat format : formats)
		{
			Attributes.push_back({ firstLocation++, format, Stride });
			Stride += GetVertexFormatSize(format);
		}
	}

}
