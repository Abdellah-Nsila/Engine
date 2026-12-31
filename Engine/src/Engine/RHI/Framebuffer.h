// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/Texture.h"

#include <string>
#include <vector>

namespace Engine
{

	// One image that a render pass draws into.
	struct Attachment
	{
			Ref<Texture> Target = {};
			uint32_t Mip = 0;
			uint32_t Layer = 0;
	};

	struct FramebufferDescription
	{
			// Up to 8 images of the same size.
			std::vector<Attachment> Colors = {};
			// Leave Target empty when no depth is needed.
			Attachment Depth = {};
			std::string Name = {};
	};

	// The images that a render pass draws into. To change the size, create new textures
	// and a new framebuffer.
	class Framebuffer
	{
		public:
			static constexpr size_t MaxColors = 8;

			virtual ~Framebuffer() = default;

			Framebuffer(const Framebuffer&) = delete;
			Framebuffer& operator=(const Framebuffer&) = delete;

			[[nodiscard]] const FramebufferDescription& GetDescription() const { return m_Description; }
			[[nodiscard]] uint32_t GetWidth() const { return m_Width; }
			[[nodiscard]] uint32_t GetHeight() const { return m_Height; }

			[[nodiscard]] const Ref<Texture>& GetColor(size_t index = 0) const
			{
				return m_Description.Colors[index].Target;
			}
			[[nodiscard]] const Ref<Texture>& GetDepth() const { return m_Description.Depth.Target; }

		protected:
			explicit Framebuffer(FramebufferDescription description);

			FramebufferDescription m_Description;
			uint32_t m_Width = 0;
			uint32_t m_Height = 0;
	};

}
