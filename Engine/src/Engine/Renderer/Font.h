// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/Core/Utf8.h"
#include "Engine/RHI/Texture.h"
#include "Engine/Renderer/Image.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	// The letters of a typeface in one image. The image stores the distance to the edge of a
	// letter instead of its color, so text stays sharp at every size. All lengths are for a
	// text size of 1; multiply them by the size that you draw.
	class Font
	{
		public:
			struct Glyph
			{
					glm::vec4 UV = {}; // Left, top, right and bottom in the image
					// The corners of the picture, seen from the start of the letter on the baseline.
					glm::vec2 Min = {};
					glm::vec2 Max = {};
					float Advance = 0.0f; // The distance to the next letter
			};

			// Reads a TrueType or OpenType file (.ttf or .otf). Use only files that you trust,
			// because a damaged one can crash the program. The pixel size is the size of the
			// letters in the image: more keeps the corners of very large text sharp.
			// Returns null if the file cannot be read.
			[[nodiscard]] static Ref<Font> Load(const std::filesystem::path& path, float pixelSize = 48.0f);
			// Load in two steps: any thread may read the file, then the main thread creates the image.
			[[nodiscard]] static Ref<Font> Read(const std::filesystem::path& path, float pixelSize = 48.0f);
			void CreateImage();

			// Letters that the font does not have look like a question mark.
			[[nodiscard]] const Glyph& GetGlyph(char32_t character) const;
			// Some pairs, such as "AV", look better when they are closer together.
			[[nodiscard]] float GetKerning(char32_t left, char32_t right) const;

			[[nodiscard]] float GetAscent() const { return m_Ascent; } // From the baseline up
			[[nodiscard]] float GetDescent() const { return m_Descent; } // From the baseline down
			[[nodiscard]] float GetLineHeight() const { return m_LineHeight; }

			// The width of one line, without line breaks.
			[[nodiscard]] float MeasureLine(std::string_view line) const;
			// The width of the longest line and the height of all lines.
			[[nodiscard]] glm::vec2 Measure(std::string_view text) const;

			// Calls function(glyph, x) for every visible letter of a line.
			template <typename Function>
			void ForEachGlyph(std::string_view line, Function&& function) const;

			[[nodiscard]] const Ref<Texture>& GetImage() const { return m_Image; }
			// The distance between the darkest and the brightest value around an edge.
			[[nodiscard]] float GetDistanceRange() const { return m_DistanceRange; }

		private:
			struct Character
			{
					char32_t Code;
					Glyph Picture;
			};

			static constexpr char32_t FirstKerning = 32;
			static constexpr char32_t KerningCount = 95;

			Font() = default;

			std::vector<Character> m_Characters; // Sorted by code
			std::vector<float> m_Kerning; // For all pairs of ASCII letters
			Glyph m_Missing;
			Glyph m_Tab;
			Glyph m_Invisible;
			std::string m_Name;
			Image m_Pixels; // Only between Read and CreateImage
			Ref<Texture> m_Image;
			float m_Ascent = 0.0f;
			float m_Descent = 0.0f;
			float m_LineHeight = 1.0f;
			float m_DistanceRange = 0.0f;
	};

	template <typename Function>
	void Font::ForEachGlyph(std::string_view line, Function&& function) const
	{
		float x = 0.0f;
		char32_t previous = 0;
		for (size_t position = 0; position < line.size();)
		{
			const char32_t character = DecodeUtf8(line, position);
			const Glyph& glyph = GetGlyph(character);
			x += GetKerning(previous, character);
			if (glyph.Max.x > glyph.Min.x)
				function(glyph, x);
			x += glyph.Advance;
			previous = character;
		}
	}

}
