// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Font.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/Core/Timer.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"

#include <stb_truetype.h>

namespace Engine
{

	// Western and central European languages, and the punctuation of games and menus.
	static constexpr std::array<std::pair<char32_t, char32_t>, 6> CharacterRanges = { {
		{ 0x0020, 0x007E }, // English
		{ 0x00A0, 0x017F }, // Accents
		{ 0x2013, 0x2026 }, // Dashes, quotes, bullet, three dots
		{ 0x20AC, 0x20AC }, // Euro
		{ 0x2190, 0x2193 }, // Arrows
		{ 0x2212, 0x2212 }, // Minus
	} };

	// How far around an edge the image knows the distance, for a text size of 1. Enough for soft
	// shadows, and little enough to keep 8 bits per pixel precise.
	static constexpr float MaxDistance = 1.0f / 6.0f;

	namespace
	{

		struct Line
		{
				glm::vec2 From;
				glm::vec2 To;
		};

		// Where a letter goes. All values are in pixels.
		struct GlyphPicture
		{
				std::vector<Line> Outline; // +Y is up.
				glm::ivec2 Minimum = { 0, 0 }; // The lower left corner, seen from the start of the letter
				glm::ivec2 Size = { 0, 0 };
				glm::ivec2 Position = { 0, 0 }; // The top left corner in the image of the font
		};

		// Replaces a curve by lines that are at most 1/20 of a pixel away from it.
		void AddCurve(
			std::vector<Line>& lines, const glm::vec2& start, const glm::vec2& control1, const glm::vec2& control2,
			const glm::vec2& end)
		{
			const float bend = std::max(
				glm::length(start - 2.0f * control1 + control2), glm::length(control1 - 2.0f * control2 + end));
			const int count = std::max(1, static_cast<int>(std::ceil(std::sqrt(0.75f * bend / 0.05f))));
			glm::vec2 last = start;
			for (int i = 1; i <= count; i++)
			{
				const float t = static_cast<float>(i) / static_cast<float>(count);
				const float u = 1.0f - t;
				const glm::vec2 point =
					u * u * u * start + 3.0f * u * u * t * control1 + 3.0f * u * t * t * control2 + t * t * t * end;
				lines.push_back({ last, point });
				last = point;
			}
		}

		std::vector<Line> GetOutline(const stbtt_fontinfo& info, int glyph, float scale)
		{
			std::vector<Line> lines;
			stbtt_vertex* vertices = nullptr;
			const int count = stbtt_GetGlyphShape(&info, glyph, &vertices);
			glm::vec2 last = { 0.0f, 0.0f };
			for (const stbtt_vertex& vertex : std::span(vertices, static_cast<size_t>(count)))
			{
				const glm::vec2 end = glm::vec2(vertex.x, vertex.y) * scale;
				const glm::vec2 control1 = glm::vec2(vertex.cx, vertex.cy) * scale;
				const glm::vec2 control2 = glm::vec2(vertex.cx1, vertex.cy1) * scale;
				if (vertex.type == STBTT_vline)
					lines.push_back({ last, end });
				else if (vertex.type == STBTT_vcurve) // One control point, in TrueType fonts
					AddCurve(
						lines, last, glm::mix(last, control1, 2.0f / 3.0f), glm::mix(end, control1, 2.0f / 3.0f), end);
				else if (vertex.type == STBTT_vcubic) // Two control points, in PostScript fonts
					AddCurve(lines, last, control1, control2, end);
				last = end;
			}
			stbtt_FreeShape(&info, vertices);
			return lines;
		}

		// A letter without an outline, such as a space, gets no size.
		GlyphPicture PlanGlyph(const stbtt_fontinfo& info, int glyph, float scale, float pixelSize)
		{
			GlyphPicture picture;
			picture.Outline = GetOutline(info, glyph, scale);
			if (picture.Outline.empty())
				return picture;

			glm::vec2 low = picture.Outline[0].From;
			glm::vec2 high = low;
			for (const Line& line : picture.Outline)
			{
				low = glm::min(low, glm::min(line.From, line.To));
				high = glm::max(high, glm::max(line.From, line.To));
			}
			const float border = MaxDistance * pixelSize;
			picture.Minimum = glm::floor(low - border);
			picture.Size = glm::ivec2(glm::ceil(high + border)) - picture.Minimum;
			return picture;
		}

		float GetSquaredDistance(const glm::vec2& point, const Line& line)
		{
			const glm::vec2 direction = line.To - line.From;
			const glm::vec2 offset = point - line.From;
			const float squaredLength = glm::dot(direction, direction);
			const float t =
				squaredLength > 0.0f ? glm::clamp(glm::dot(offset, direction) / squaredLength, 0.0f, 1.0f) : 0.0f;
			const glm::vec2 difference = offset - direction * t;
			return glm::dot(difference, difference);
		}

		// Every pixel stores the distance to the edge: 255 is deep inside of the letter, 0 is far
		// outside, and the edge is in the middle.
		void DrawGlyph(const GlyphPicture& picture, float pixelSize, Image& image)
		{
			const std::vector<Line>& lines = picture.Outline;
			if (lines.empty())
				return;

			const float maxDistance = MaxDistance * pixelSize;
			const auto width = static_cast<size_t>(picture.Size.x);
			const auto height = static_cast<size_t>(picture.Size.y);
			const glm::vec2 minimum = picture.Minimum;
			// The position of a pixel. The first row is the top one.
			const auto getX = [&](size_t column) { return minimum.x + static_cast<float>(column) + 0.5f; };
			const auto getY = [&](size_t row) { return minimum.y + static_cast<float>(height - row) - 0.5f; };

			// The distance to the closest line. Only pixels that a line can reach are visited.
			std::vector<float> distances(width * height, maxDistance * maxDistance);
			for (const Line& line : lines)
			{
				const glm::vec2 lineLow = glm::min(line.From, line.To) - maxDistance - minimum;
				const glm::vec2 lineHigh = glm::max(line.From, line.To) + maxDistance - minimum;
				const auto firstColumn = static_cast<size_t>(std::max(lineLow.x, 0.0f));
				const auto lastColumn = std::min(static_cast<size_t>(std::max(lineHigh.x, 0.0f)), width - 1);
				const auto firstRow =
					height - 1 - std::min(static_cast<size_t>(std::max(lineHigh.y, 0.0f)), height - 1);
				const auto lastRow = height - 1 - std::min(static_cast<size_t>(std::max(lineLow.y, 0.0f)), height - 1);
				for (size_t row = firstRow; row <= lastRow; row++)
				{
					for (size_t column = firstColumn; column <= lastColumn; column++)
					{
						float& distance = distances[row * width + column];
						distance = std::min(distance, GetSquaredDistance({ getX(column), getY(row) }, line));
					}
				}
			}

			// Walk through every row and count the edges: up is +1, down is -1. Everywhere the
			// sum is not zero, we are inside of the letter.
			std::vector<std::pair<float, int>> crossings;
			for (size_t row = 0; row < height; row++)
			{
				const float y = getY(row);
				crossings.clear();
				for (const Line& line : lines)
				{
					if ((line.From.y <= y) == (line.To.y <= y))
						continue;
					const float t = (y - line.From.y) / (line.To.y - line.From.y);
					crossings.emplace_back(glm::mix(line.From.x, line.To.x, t), line.From.y <= y ? 1 : -1);
				}
				std::ranges::sort(crossings);

				const size_t start = (static_cast<size_t>(picture.Position.y) + row) * image.GetWidth() +
									 static_cast<size_t>(picture.Position.x);
				const std::span<uint8_t> pixels = image.GetPixels().subspan(start, width);
				int sum = 0;
				size_t next = 0;
				for (size_t column = 0; column < width; column++)
				{
					for (; next < crossings.size() && crossings[next].first <= getX(column); next++)
						sum += crossings[next].second;
					const float distance = std::sqrt(distances[row * width + column]) * (sum != 0 ? 1.0f : -1.0f);
					pixels[column] = static_cast<uint8_t>(std::lround((distance / maxDistance * 0.5f + 0.5f) * 255.0f));
				}
			}
		}

		// Places the pictures in rows and returns the size of the image.
		glm::uvec2 Arrange(std::vector<GlyphPicture>& pictures)
		{
			// Pictures of similar height in one row waste little space.
			std::vector<GlyphPicture*> order;
			int64_t area = 0;
			int width = 64;
			for (GlyphPicture& picture : pictures)
			{
				order.push_back(&picture);
				area += static_cast<int64_t>(picture.Size.x) * picture.Size.y;
				width = std::max(width, picture.Size.x);
			}
			std::ranges::sort(
				order, std::ranges::greater(), [](const GlyphPicture* picture) { return picture->Size.y; });
			// About as wide as high
			width = std::max(width, static_cast<int>(std::ceil(std::sqrt(static_cast<double>(area) * 1.05))));

			glm::ivec2 position = { 0, 0 };
			int rowHeight = 0;
			for (GlyphPicture* picture : order)
			{
				if (position.x + picture->Size.x > width)
				{
					position = { 0, position.y + rowHeight };
					rowHeight = 0;
				}
				picture->Position = position;
				position.x += picture->Size.x;
				rowHeight = std::max(rowHeight, picture->Size.y);
			}
			return { width, std::max(position.y + rowHeight, 1) };
		}

	}

	Ref<Font> Font::Load(const std::filesystem::path& path, float pixelSize)
	{
		Ref<Font> font = Read(path, pixelSize);
		if (font)
			font->CreateImage();
		return font;
	}

	void Font::CreateImage()
	{
		const Image image = std::exchange(m_Pixels, {});
		// No smaller mip levels: they would mix the distances of neighbouring letters.
		TextureDescription description;
		description.Format = TextureFormat::R8;
		description.Width = image.GetWidth();
		description.Height = image.GetHeight();
		description.Name = m_Name;
		m_Image = Device::Get().CreateTexture(description);
		m_Image->Write(std::as_bytes(image.GetPixels()));
	}

	Ref<Font> Font::Read(const std::filesystem::path& path, float pixelSize)
	{
		ENGINE_PROFILE_FUNCTION();
		const Timer timer;
		const std::optional<std::vector<std::byte>> file = FileSystem::ReadBinary(path);
		if (!file)
			return nullptr;

		const auto* data = reinterpret_cast<const unsigned char*>(file->data());
		stbtt_fontinfo info;
		const int offset = file->size() < 12 ? -1 : stbtt_GetFontOffsetForIndex(data, 0);
		if (offset < 0 || !stbtt_InitFont(&info, data, offset))
		{
			ENGINE_CORE_ERROR("'{}' is not a TrueType or OpenType font.", path.string());
			return nullptr;
		}

		Ref<Font> font(new Font());
		font->m_Name = path.filename().string();
		const float scale = stbtt_ScaleForMappingEmToPixels(&info, pixelSize); // Font units to pixels
		const float unitScale = scale / pixelSize; // Font units to a text size of 1
		int ascent = 0;
		int descent = 0;
		int lineGap = 0;
		stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
		font->m_Ascent = static_cast<float>(ascent) * unitScale;
		font->m_Descent = static_cast<float>(-descent) * unitScale;
		font->m_LineHeight = static_cast<float>(ascent - descent + lineGap) * unitScale;
		font->m_DistanceRange = MaxDistance * 2.0f;

		std::vector<GlyphPicture> pictures;
		for (const auto& [first, last] : CharacterRanges)
		{
			for (char32_t code = first; code <= last; code++)
			{
				const int index = stbtt_FindGlyphIndex(&info, static_cast<int>(code));
				if (index == 0)
					continue;

				int advance = 0;
				stbtt_GetGlyphHMetrics(&info, index, &advance, nullptr);
				Character& character = font->m_Characters.emplace_back(Character{ code, {} });
				character.Picture.Advance = static_cast<float>(advance) * unitScale;

				const GlyphPicture& picture = pictures.emplace_back(PlanGlyph(info, index, scale, pixelSize));
				character.Picture.Min = glm::vec2(picture.Minimum) / pixelSize;
				character.Picture.Max = glm::vec2(picture.Minimum + picture.Size) / pixelSize;
			}
		}
		if (font->m_Characters.empty())
		{
			ENGINE_CORE_ERROR("The font '{}' has none of the letters that we need.", path.string());
			return nullptr;
		}

		// Draw them into one image.
		const glm::uvec2 imageSize = Arrange(pictures);
		constexpr uint32_t largest = 16384; // Every graphics card with OpenGL 4.6 supports this.
		if (std::max(imageSize.x, imageSize.y) > largest)
		{
			ENGINE_CORE_ERROR(
				"The font '{}' would need an image of {}x{} pixels. Use a smaller pixel size than {}.", path.string(),
				imageSize.x, imageSize.y, pixelSize);
			return nullptr;
		}
		Image& image = font->m_Pixels;
		image = Image(imageSize.x, imageSize.y, 1);
		for (size_t i = 0; i < pictures.size(); i++)
		{
			const GlyphPicture& picture = pictures[i];
			DrawGlyph(picture, pixelSize, image);
			font->m_Characters[i].Picture.UV =
				glm::vec4(picture.Position, picture.Position + picture.Size) / glm::vec4(imageSize, imageSize);
		}

		font->m_Missing = font->GetGlyph('?');
		font->m_Tab.Advance = font->GetGlyph(' ').Advance * 4.0f;

		std::array<int, KerningCount> indices = {};
		for (size_t i = 0; i < indices.size(); i++)
			indices[i] = stbtt_FindGlyphIndex(&info, static_cast<int>(FirstKerning + i));
		font->m_Kerning.reserve(indices.size() * indices.size());
		for (const int left : indices)
		{
			for (const int right : indices)
				font->m_Kerning.push_back(
					static_cast<float>(stbtt_GetGlyphKernAdvance(&info, left, right)) * unitScale);
		}

		ENGINE_CORE_INFO(
			"Loaded the font '{}' with {} letters in {:.0f} ms", path.filename().string(), font->m_Characters.size(),
			timer.GetMilliseconds());
		return font;
	}

	const Font::Glyph& Font::GetGlyph(char32_t character) const
	{
		if (character == '\t')
			return m_Tab;
		// Control characters, such as the \r in text files from Windows, and marks without a width
		if (character < ' ' || character == 0x7F || character == 0x200B || character == 0xFEFF)
			return m_Invisible;

		// The first letters have no gaps between them, so most searches end here.
		const auto direct = static_cast<size_t>(character - CharacterRanges[0].first);
		if (direct < m_Characters.size() && m_Characters[direct].Code == character)
			return m_Characters[direct].Picture;

		const auto found = std::ranges::lower_bound(m_Characters, character, {}, &Character::Code);
		return found != m_Characters.end() && found->Code == character ? found->Picture : m_Missing;
	}

	float Font::GetKerning(char32_t left, char32_t right) const
	{
		const char32_t leftIndex = left - FirstKerning; // Large if the letter comes before the first one
		const char32_t rightIndex = right - FirstKerning;
		if (leftIndex >= KerningCount || rightIndex >= KerningCount || m_Kerning.empty())
			return 0.0f;
		return m_Kerning[leftIndex * KerningCount + rightIndex];
	}

	float Font::MeasureLine(std::string_view line) const
	{
		float width = 0.0f;
		char32_t previous = 0;
		for (size_t position = 0; position < line.size();)
		{
			const char32_t character = DecodeUtf8(line, position);
			width += GetKerning(previous, character) + GetGlyph(character).Advance;
			previous = character;
		}
		return width;
	}

	glm::vec2 Font::Measure(std::string_view text) const
	{
		glm::vec2 size = { 0.0f, 0.0f };
		for (const auto line : std::views::split(text, '\n'))
		{
			size.x = std::max(size.x, MeasureLine(std::string_view(line.begin(), line.end())));
			size.y += m_LineHeight;
		}
		return size;
	}

}
