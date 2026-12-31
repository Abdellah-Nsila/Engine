// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/RHI/Texture.h"
#include "Engine/Core/Assert.h"

namespace Engine
{

	Texture::Texture(TextureDescription description) : m_Description(std::move(description))
	{
		ENGINE_CORE_ASSERT(m_Description.Width > 0 && m_Description.Height > 0, "'{}' has no size", m_Description.Name);
		if (m_Description.MipLevels == 0)
			m_Description.MipLevels = GetFullMipCount(m_Description.Width, m_Description.Height);
	}

	uint64_t Texture::GetMemorySize() const
	{
		uint64_t size = 0;
		for (uint32_t mip = 0; mip < m_Description.MipLevels; mip++)
		{
			const uint32_t width = std::max(1u, m_Description.Width >> mip);
			const uint32_t height = std::max(1u, m_Description.Height >> mip);
			size += GetImageSize(m_Description.Format, width, height);
		}
		return size * GetLayerCount() * m_Description.Samples;
	}

}
