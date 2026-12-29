#include "enginepch.h"
#include "Engine/RHI/Pipeline.h"

namespace Engine
{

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
