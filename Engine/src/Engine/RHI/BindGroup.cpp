// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/RHI/BindGroup.h"
#include "Engine/Core/Assert.h"
#include "Engine/RHI/Device.h"

namespace Engine
{

	// Returns the entry of the slot, or a new one at the end.
	template <typename Binding, size_t Size>
	static Binding& FindSlot(std::array<Binding, Size>& bindings, uint32_t& count, uint32_t slot)
	{
		ENGINE_CORE_ASSERT(slot < Size, "Slot {} is too high. The last one is {}.", slot, Size - 1);
		for (uint32_t i = 0; i < count; i++)
		{
			if (bindings[i].Slot == slot)
				return bindings[i];
		}
		bindings[count].Slot = slot;
		return bindings[count++];
	}

	BindGroup& BindGroup::SetTexture(uint32_t slot, Ref<const Texture> texture)
	{
		return SetTexture(slot, std::move(texture), {});
	}

	BindGroup& BindGroup::SetTexture(uint32_t slot, Ref<const Texture> texture, const SamplerDescription& sampler)
	{
		TextureBinding& binding = FindSlot(m_Textures, m_TextureCount, slot);
		binding.Texture = std::move(texture);
		binding.Sampler = &Device::Get().GetSampler(sampler);
		return *this;
	}

	BindGroup& BindGroup::SetUniformBuffer(uint32_t slot, BufferRange range)
	{
		FindSlot(m_UniformBuffers, m_UniformBufferCount, slot).Range = std::move(range);
		return *this;
	}

	BindGroup& BindGroup::SetStorageBuffer(uint32_t slot, BufferRange range)
	{
		FindSlot(m_StorageBuffers, m_StorageBufferCount, slot).Range = std::move(range);
		return *this;
	}

}
