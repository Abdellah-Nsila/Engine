#include "enginepch.h"
#include "Engine/Renderer/Image.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/FileSystem.h"

#include <stb_image.h>
#include <stb_image_write.h>

namespace Engine
{

	Image::Image(uint32_t width, uint32_t height, uint32_t channels)
		: m_Width(width), m_Height(height), m_Channels(channels), m_Pixels(size_t(width) * height * channels)
	{
		ENGINE_CORE_ASSERT(channels >= 1 && channels <= 4);
	}

	std::optional<Image> Image::Load(const std::filesystem::path& path, uint32_t channels)
	{
		std::optional<std::vector<std::byte>> file = FileSystem::ReadBinary(path);
		if (!file)
			return std::nullopt;
		return Decode(*file, path.string(), channels);
	}

	std::optional<Image> Image::Decode(std::span<const std::byte> file, std::string_view name, uint32_t channels)
	{
		int width = 0;
		int height = 0;
		int fileChannels = 0;
		const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
			stbi_load_from_memory(
				reinterpret_cast<const stbi_uc*>(file.data()), static_cast<int>(file.size()), &width, &height,
				&fileChannels, static_cast<int>(channels)),
			&stbi_image_free);
		if (!pixels)
		{
			ENGINE_CORE_ERROR("Could not read the image '{}': {}", name, stbi_failure_reason());
			return std::nullopt;
		}

		if (channels == 0)
			channels = static_cast<uint32_t>(fileChannels);
		Image image(static_cast<uint32_t>(width), static_cast<uint32_t>(height), channels);
		std::copy_n(pixels.get(), image.m_Pixels.size(), image.m_Pixels.begin());
		return image;
	}

	bool Image::SavePng(const std::filesystem::path& path) const
	{
		std::vector<std::byte> file;
		const auto append = [](void* context, void* data, int size)
		{
			auto& output = *static_cast<std::vector<std::byte>*>(context);
			const auto* bytes = static_cast<const std::byte*>(data);
			output.insert(output.end(), bytes, bytes + size);
		};

		const int encoded = stbi_write_png_to_func(
			append, &file, static_cast<int>(m_Width), static_cast<int>(m_Height), static_cast<int>(m_Channels),
			m_Pixels.data(), static_cast<int>(m_Width * m_Channels));
		if (!encoded)
		{
			ENGINE_CORE_ERROR("Could not encode '{}'.", path.string());
			return false;
		}
		return FileSystem::WriteBinary(path, file);
	}

	void Image::FlipVertically()
	{
		const size_t rowSize = size_t(m_Width) * m_Channels;
		for (size_t top = 0, bottom = m_Height; top + 1 < bottom; top++)
		{
			bottom--;
			auto topRow = m_Pixels.begin() + static_cast<std::ptrdiff_t>(top * rowSize);
			auto bottomRow = m_Pixels.begin() + static_cast<std::ptrdiff_t>(bottom * rowSize);
			std::swap_ranges(topRow, topRow + static_cast<std::ptrdiff_t>(rowSize), bottomRow);
		}
	}

	std::span<uint8_t> Image::GetPixel(uint32_t x, uint32_t y)
	{
		ENGINE_CORE_ASSERT(x < m_Width && y < m_Height);
		return std::span(m_Pixels).subspan((size_t(y) * m_Width + x) * m_Channels, m_Channels);
	}

	std::span<const uint8_t> Image::GetPixel(uint32_t x, uint32_t y) const
	{
		ENGINE_CORE_ASSERT(x < m_Width && y < m_Height);
		return std::span(m_Pixels).subspan((size_t(y) * m_Width + x) * m_Channels, m_Channels);
	}

}
