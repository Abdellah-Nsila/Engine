// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/Texture.h"

#include <cstdint>

#include <glm/vec2.hpp>

namespace Engine
{

	// A picture that can be drawn: an image or a part of one.
	struct Sprite
	{
			Sprite() = default;
			explicit Sprite(Ref<Texture> image, Filter filter = Filter::Linear)
				: Image(std::move(image)), Filtering(filter)
			{
			}

			Ref<Texture> Image;
			// The part of the image, from 0 to 1. (0, 0) is the top left corner.
			glm::vec2 TopLeft = { 0.0f, 0.0f };
			glm::vec2 BottomRight = { 1.0f, 1.0f };
			// Use Nearest for pixel art, or it will look blurry.
			Filter Filtering = Filter::Linear;

			[[nodiscard]] glm::vec2 GetSizeInPixels() const;
			// Width divided by height
			[[nodiscard]] float GetAspectRatio() const;
	};

	// An image that contains many pictures of the same size, arranged in a grid.
	class SpriteSheet
	{
		public:
			SpriteSheet() = default;
			// The margin is the empty border of the image, and the spacing is between the
			// pictures. All sizes are in pixels.
			SpriteSheet(
				Ref<Texture> image, const glm::uvec2& pictureSize, Filter filter = Filter::Linear, uint32_t margin = 0,
				uint32_t spacing = 0);

			// Counts from the top left, row by row.
			[[nodiscard]] Sprite Get(uint32_t index) const;
			[[nodiscard]] Sprite Get(uint32_t column, uint32_t row) const;

			[[nodiscard]] uint32_t GetColumns() const { return m_Columns; }
			[[nodiscard]] uint32_t GetRows() const { return m_Rows; }
			[[nodiscard]] uint32_t GetCount() const { return m_Columns * m_Rows; }

		private:
			Ref<Texture> m_Image;
			glm::uvec2 m_PictureSize = { 1, 1 };
			Filter m_Filter = Filter::Linear;
			uint32_t m_Margin = 0;
			uint32_t m_Spacing = 0;
			uint32_t m_Columns = 0;
			uint32_t m_Rows = 0;
	};

	// Pictures of a sprite sheet that play one after the other.
	struct SpriteAnimation
	{
			uint32_t FirstPicture = 0;
			uint32_t PictureCount = 1;
			float PicturesPerSecond = 10.0f;
			bool IsLooping = true;

			// The number of the picture in the sheet, for the time since the start in seconds.
			[[nodiscard]] uint32_t GetPicture(float time) const;
			[[nodiscard]] float GetDuration() const { return static_cast<float>(PictureCount) / PicturesPerSecond; }
	};

}
