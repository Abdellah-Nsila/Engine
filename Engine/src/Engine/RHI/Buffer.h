// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace Engine
{

	// What a buffer is used for. Combine values with |.
	enum class BufferUsage : uint8_t
	{
		Vertex = 1 << 0,
		Index = 1 << 1,
		Uniform = 1 << 2, // Small data that a whole draw call shares
		Storage = 1 << 3, // Large arrays, for example one entry per object
		Indirect = 1 << 4 // Draw calls that the GPU reads itself
	};

	[[nodiscard]] constexpr BufferUsage operator|(BufferUsage a, BufferUsage b)
	{
		return static_cast<BufferUsage>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
	}
	[[nodiscard]] constexpr bool HasUsage(BufferUsage value, BufferUsage usage)
	{
		return (static_cast<uint8_t>(value) & static_cast<uint8_t>(usage)) != 0;
	}

	struct BufferDescription
	{
			uint64_t Size = 0;
			BufferUsage Usage = BufferUsage::Vertex;
			// Allows Write after creation. For data that changes every frame, use
			// Device::AllocateTransient instead.
			bool IsDynamic = false;
			std::string Name = {};
	};

	// Memory on the GPU.
	class Buffer
	{
		public:
			virtual ~Buffer() = default;

			Buffer(const Buffer&) = delete;
			Buffer& operator=(const Buffer&) = delete;

			virtual void Write(std::span<const std::byte> data, uint64_t offset = 0) = 0;

			// Waits for the GPU, so use it only in tests and tools.
			virtual void Read(std::span<std::byte> data, uint64_t offset = 0) const = 0;

			[[nodiscard]] const BufferDescription& GetDescription() const { return m_Description; }
			[[nodiscard]] uint64_t GetSize() const { return m_Description.Size; }

		protected:
			explicit Buffer(BufferDescription description) : m_Description(std::move(description)) {}

			BufferDescription m_Description;
	};

}
