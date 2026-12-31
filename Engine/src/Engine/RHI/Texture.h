// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/RHI/Format.h"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace Engine
{

	enum class TextureType : uint8_t
	{
		Texture2D,
		Texture2DArray, // Several images of the same size
		TextureCube // Six images, one for each side of a cube, for the sky and reflections
	};

	struct TextureDescription
	{
			TextureType Type = TextureType::Texture2D;
			TextureFormat Format = TextureFormat::RGBA8;
			uint32_t Width = 1;
			uint32_t Height = 1;
			uint32_t Layers = 1; // Only for Texture2DArray
			uint32_t MipLevels = 1; // 0 means all levels down to 1x1
			uint32_t Samples = 1; // More than 1 gives smooth edges in render targets
			std::string Name = {};
	};

	// An image on the GPU.
	class Texture
	{
		public:
			virtual ~Texture() = default;

			Texture(const Texture&) = delete;
			Texture& operator=(const Texture&) = delete;

			// Replaces one mip level of one layer. The first row is the top of the image. In a
			// cube the layers are +X, -X, +Y, -Y, +Z, -Z.
			virtual void Write(std::span<const std::byte> pixels, uint32_t mip = 0, uint32_t layer = 0) = 0;

			// Fills the smaller mip levels from the first one.
			virtual void GenerateMipmaps() = 0;

			// Waits for the GPU, so use it only in tests and tools.
			[[nodiscard]] virtual std::vector<std::byte> Read(uint32_t mip = 0, uint32_t layer = 0) const = 0;

			// The id that ImGui::Image needs.
			[[nodiscard]] virtual uint64_t GetNativeHandle() const = 0;

			[[nodiscard]] const TextureDescription& GetDescription() const { return m_Description; }
			[[nodiscard]] TextureFormat GetFormat() const { return m_Description.Format; }
			[[nodiscard]] uint32_t GetWidth() const { return m_Description.Width; }
			[[nodiscard]] uint32_t GetHeight() const { return m_Description.Height; }
			[[nodiscard]] uint32_t GetLayerCount() const
			{
				return m_Description.Type == TextureType::TextureCube ? 6 : m_Description.Layers;
			}
			// The memory it needs on the GPU, in bytes.
			[[nodiscard]] uint64_t GetMemorySize() const;

		protected:
			// Replaces MipLevels = 0 with the real number.
			explicit Texture(TextureDescription description);

			TextureDescription m_Description;
	};

	enum class Filter : uint8_t
	{
		Nearest, // Sharp pixels
		Linear // Smooth
	};

	enum class Wrap : uint8_t
	{
		Repeat,
		MirroredRepeat,
		ClampToEdge,
		ClampToBorder // Outside the image everything is zero
	};

	// How a shader reads a texture between and outside its pixels.
	struct SamplerDescription
	{
			Filter Magnify = Filter::Linear;
			Filter Minify = Filter::Linear;
			Filter Mipmap = Filter::Linear;
			Wrap WrapU = Wrap::Repeat;
			Wrap WrapV = Wrap::Repeat;
			// Keeps surfaces sharp when seen at a flat angle, such as a road. 1 turns it off.
			float Anisotropy = 1.0f;
			// For shadow maps: the shader gets the result of a depth comparison.
			bool IsShadow = false;

			bool operator==(const SamplerDescription&) const = default;
	};

	// Created by Device::GetSampler, which keeps it until the device is destroyed.
	class Sampler
	{
		public:
			virtual ~Sampler() = default;

			Sampler(const Sampler&) = delete;
			Sampler& operator=(const Sampler&) = delete;

		protected:
			Sampler() = default;
	};

}
