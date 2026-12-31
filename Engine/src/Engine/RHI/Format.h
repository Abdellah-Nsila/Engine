// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstdint>

namespace Engine
{

	// How the pixels of a texture are stored.
	enum class TextureFormat : uint8_t
	{
		None,

		// Whole numbers from 0 to 255, read as 0 to 1 in shaders
		R8,
		RG8,
		RGBA8,
		SRGBA8, // For colors. The GPU converts them to linear light when a shader reads them.

		// Floating point, for lighting and data
		R16F,
		RG16F,
		RGBA16F,
		R11G11B10F, // HDR color without alpha, half the size of RGBA16F
		R32F,
		RGBA32F,

		// Whole numbers that shaders read without conversion, for example object ids
		R32UI,

		// Compressed on disk and in memory, 4 to 8 times smaller
		BC1, // Color, no alpha
		BC1SRGB,
		BC3, // Color with alpha
		BC3SRGB,
		BC4, // One channel
		BC5, // Two channels, for normal maps
		BC7, // Color with alpha, best quality
		BC7SRGB,

		// Depth
		Depth16, // Enough for the shadow of a light that is far away, and half the size
		Depth32F
	};

	[[nodiscard]] constexpr bool IsDepthFormat(TextureFormat format)
	{
		return format == TextureFormat::Depth16 || format == TextureFormat::Depth32F;
	}

	[[nodiscard]] constexpr bool IsCompressedFormat(TextureFormat format)
	{
		return format >= TextureFormat::BC1 && format <= TextureFormat::BC7SRGB;
	}

	[[nodiscard]] constexpr bool IsSrgbFormat(TextureFormat format)
	{
		return format == TextureFormat::SRGBA8 || format == TextureFormat::BC1SRGB ||
			   format == TextureFormat::BC3SRGB || format == TextureFormat::BC7SRGB;
	}

	// The bytes of one pixel, or of one block of 4x4 pixels in a compressed format.
	[[nodiscard]] constexpr uint32_t GetBlockSize(TextureFormat format)
	{
		switch (format)
		{
			case TextureFormat::None: return 0;
			case TextureFormat::R8: return 1;
			case TextureFormat::RG8:
			case TextureFormat::R16F:
			case TextureFormat::Depth16: return 2;
			case TextureFormat::RGBA8:
			case TextureFormat::SRGBA8:
			case TextureFormat::RG16F:
			case TextureFormat::R11G11B10F:
			case TextureFormat::R32F:
			case TextureFormat::R32UI:
			case TextureFormat::Depth32F: return 4;
			case TextureFormat::RGBA16F:
			case TextureFormat::BC1:
			case TextureFormat::BC1SRGB:
			case TextureFormat::BC4: return 8;
			case TextureFormat::RGBA32F:
			case TextureFormat::BC3:
			case TextureFormat::BC3SRGB:
			case TextureFormat::BC5:
			case TextureFormat::BC7:
			case TextureFormat::BC7SRGB: return 16;
		}
		return 0;
	}

	// The bytes of one image, without its smaller mip levels.
	[[nodiscard]] constexpr uint64_t GetImageSize(TextureFormat format, uint32_t width, uint32_t height)
	{
		if (IsCompressedFormat(format))
			return uint64_t((width + 3) / 4) * ((height + 3) / 4) * GetBlockSize(format);
		return uint64_t(width) * height * GetBlockSize(format);
	}

	// The number of levels from this size down to 1x1.
	[[nodiscard]] constexpr uint32_t GetFullMipCount(uint32_t width, uint32_t height)
	{
		uint32_t levels = 1;
		for (uint32_t size = width > height ? width : height; size > 1; size /= 2)
			levels++;
		return levels;
	}

}
