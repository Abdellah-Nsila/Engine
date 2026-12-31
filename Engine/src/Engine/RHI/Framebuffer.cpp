// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/RHI/Framebuffer.h"

namespace Engine
{

	Framebuffer::Framebuffer(FramebufferDescription description) : m_Description(std::move(description))
	{
		const Attachment& first = m_Description.Colors.empty() ? m_Description.Depth : m_Description.Colors.front();
		if (first.Target)
		{
			m_Width = std::max(1u, first.Target->GetWidth() >> first.Mip);
			m_Height = std::max(1u, first.Target->GetHeight() >> first.Mip);
		}
	}

}
