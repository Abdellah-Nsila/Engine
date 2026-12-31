// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/Buffer.h"
#include "Engine/RHI/Texture.h"

#include <array>
#include <cstdint>
#include <span>

namespace Engine
{

	// A piece of a buffer.
	struct BufferRange
	{
			static constexpr uint64_t WholeBuffer = ~0ull; // From the offset to the end

			Ref<const Engine::Buffer> Buffer = {};
			uint64_t Offset = 0;
			uint64_t Size = WholeBuffer;
	};

	// The resources that shaders read. A slot is the number in layout(binding = N).
	// Textures, uniform buffers and storage buffers count separately. Several groups can be
	// active together, for example one for the frame and one for the material, as long as they
	// use different slots.
	class BindGroup
	{
		public:
			static constexpr uint32_t MaxTextures = 16;
			static constexpr uint32_t MaxBuffers = 8;

			struct TextureBinding
			{
					uint32_t Slot = 0;
					Ref<const Engine::Texture> Texture;
					const Engine::Sampler* Sampler = nullptr;
			};

			struct BufferBinding
			{
					uint32_t Slot = 0;
					BufferRange Range;
			};

			// Setting a slot again replaces the resource. The default sampler is smooth and repeats.
			BindGroup& SetTexture(uint32_t slot, Ref<const Texture> texture);
			BindGroup& SetTexture(uint32_t slot, Ref<const Texture> texture, const SamplerDescription& sampler);
			BindGroup& SetUniformBuffer(uint32_t slot, BufferRange range);
			BindGroup& SetStorageBuffer(uint32_t slot, BufferRange range);

			[[nodiscard]] std::span<const TextureBinding> GetTextures() const
			{
				return std::span(m_Textures).first(m_TextureCount);
			}
			[[nodiscard]] std::span<const BufferBinding> GetUniformBuffers() const
			{
				return std::span(m_UniformBuffers).first(m_UniformBufferCount);
			}
			[[nodiscard]] std::span<const BufferBinding> GetStorageBuffers() const
			{
				return std::span(m_StorageBuffers).first(m_StorageBufferCount);
			}

		private:
			// Fixed arrays, so a group can be built every frame without allocating memory.
			std::array<TextureBinding, MaxTextures> m_Textures;
			std::array<BufferBinding, MaxBuffers> m_UniformBuffers;
			std::array<BufferBinding, MaxBuffers> m_StorageBuffers;
			uint32_t m_TextureCount = 0;
			uint32_t m_UniformBufferCount = 0;
			uint32_t m_StorageBufferCount = 0;
	};

}
