// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace Engine
{

	// Pixels in normal memory: 8 bits per channel, top row first.
	class Image
	{
		public:
			Image() = default;
			Image(uint32_t width, uint32_t height, uint32_t channels);

			// Reads PNG, JPEG, TGA and BMP. With channels = 0 the image keeps the channels of
			// the file. Returns nothing if the file is missing or damaged; the log says why.
			[[nodiscard]] static std::optional<Image> Load(const std::filesystem::path& path, uint32_t channels = 0);
			// The same for a file that is already in memory. The name is only used in messages.
			[[nodiscard]] static std::optional<Image> Decode(
				std::span<const std::byte> file, std::string_view name, uint32_t channels = 0);

			// Creates missing folders. Returns false if the file cannot be written.
			bool SavePng(const std::filesystem::path& path) const;

			void FlipVertically();
			// A smaller copy whose longest side has the given size. Every pixel is the average of all
			// pixels that it replaces. Smaller images stay as they are.
			[[nodiscard]] Image Shrink(uint32_t longestSide) const;

			[[nodiscard]] uint32_t GetWidth() const { return m_Width; }
			[[nodiscard]] uint32_t GetHeight() const { return m_Height; }
			[[nodiscard]] uint32_t GetChannels() const { return m_Channels; }
			[[nodiscard]] bool IsEmpty() const { return m_Pixels.empty(); }

			[[nodiscard]] std::span<uint8_t> GetPixels() { return m_Pixels; }
			[[nodiscard]] std::span<const uint8_t> GetPixels() const { return m_Pixels; }
			// The channels of one pixel.
			[[nodiscard]] std::span<uint8_t> GetPixel(uint32_t x, uint32_t y);
			[[nodiscard]] std::span<const uint8_t> GetPixel(uint32_t x, uint32_t y) const;

		private:
			uint32_t m_Width = 0;
			uint32_t m_Height = 0;
			uint32_t m_Channels = 0;
			std::vector<uint8_t> m_Pixels;
	};

}
