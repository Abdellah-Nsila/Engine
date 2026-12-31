// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Sprite.h"
#include "Engine/Core/Assert.h"

namespace Engine
{

	glm::vec2 Sprite::GetSizeInPixels() const
	{
		if (!Image)
			return { 1.0f, 1.0f };
		return (BottomRight - TopLeft) * glm::vec2(Image->GetWidth(), Image->GetHeight());
	}

	float Sprite::GetAspectRatio() const
	{
		const glm::vec2 size = GetSizeInPixels();
		return size.x / size.y;
	}

	SpriteSheet::SpriteSheet(
		Ref<Texture> image, const glm::uvec2& pictureSize, Filter filter, uint32_t margin, uint32_t spacing)
		: m_Image(std::move(image)), m_PictureSize(pictureSize), m_Filter(filter), m_Margin(margin), m_Spacing(spacing)
	{
		ENGINE_CORE_ASSERT(m_Image && pictureSize.x > 0 && pictureSize.y > 0);
		const auto count = [&](uint32_t imageSize, uint32_t size)
		{
			const uint32_t used = 2 * margin;
			return imageSize < used + size ? 0 : (imageSize - used + spacing) / (size + spacing);
		};
		m_Columns = count(m_Image->GetWidth(), pictureSize.x);
		m_Rows = count(m_Image->GetHeight(), pictureSize.y);
		if (GetCount() == 0)
			ENGINE_CORE_ERROR(
				"The sprite sheet '{}' has {}x{} pixels, which is too small for a picture of {}x{}.",
				m_Image->GetDescription().Name, m_Image->GetWidth(), m_Image->GetHeight(), pictureSize.x,
				pictureSize.y);
	}

	Sprite SpriteSheet::Get(uint32_t index) const
	{
		// Without pictures the whole image is better than a crash.
		return GetCount() == 0 ? Sprite(m_Image, m_Filter) : Get(index % m_Columns, index / m_Columns);
	}

	Sprite SpriteSheet::Get(uint32_t column, uint32_t row) const
	{
		ENGINE_CORE_ASSERT(column < m_Columns && row < m_Rows, "There is no picture {}, {}.", column, row);
		const glm::vec2 imageSize = { m_Image->GetWidth(), m_Image->GetHeight() };
		const glm::uvec2 start = glm::uvec2(m_Margin) + glm::uvec2(column, row) * (m_PictureSize + m_Spacing);
		Sprite sprite(m_Image, m_Filter);
		sprite.TopLeft = glm::vec2(start) / imageSize;
		sprite.BottomRight = glm::vec2(start + m_PictureSize) / imageSize;
		return sprite;
	}

	uint32_t SpriteAnimation::GetPicture(float time) const
	{
		if (PictureCount == 0)
			return FirstPicture;
		const auto picture = static_cast<uint32_t>(std::max(time, 0.0f) * PicturesPerSecond);
		return FirstPicture + (IsLooping ? picture % PictureCount : std::min(picture, PictureCount - 1));
	}

}
