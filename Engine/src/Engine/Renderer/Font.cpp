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

	static constexpr int Padding = 8; // Pixels around a letter for the distances
	static constexpr unsigned char EdgeValue = 128; // Where a letter ends

	namespace
	{

		struct GlyphBitmap
		{
				struct Free
				{
						void operator()(unsigned char* pixels) const { stbtt_FreeSDF(pixels, nullptr); }
				};

				std::unique_ptr<unsigned char, Free> Pixels;
				int Width = 0;
				int Height = 0;
				glm::ivec2 Position = {}; // In the image of the font
		};

		// Places the bitmaps in rows and returns the height of the image.
		uint32_t Arrange(std::vector<GlyphBitmap>& bitmaps, int imageWidth)
		{
			// Bitmaps of similar height in one row waste little space.
			std::vector<GlyphBitmap*> order;
			for (GlyphBitmap& bitmap : bitmaps)
				order.push_back(&bitmap);
			std::ranges::sort(order, std::ranges::greater(), &GlyphBitmap::Height);

			glm::ivec2 position = { 0, 0 };
			int rowHeight = 0;
			for (GlyphBitmap* bitmap : order)
			{
				if (position.x + bitmap->Width > imageWidth)
				{
					position = { 0, position.y + rowHeight };
					rowHeight = 0;
				}
				bitmap->Position = position;
				position.x += bitmap->Width;
				rowHeight = std::max(rowHeight, bitmap->Height);
			}
			return static_cast<uint32_t>(position.y + rowHeight);
		}

	}

	Ref<Font> Font::Load(const std::filesystem::path& path, float pixelSize)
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

		const Ref<Font> font(new Font());
		const float scale = stbtt_ScaleForMappingEmToPixels(&info, pixelSize); // Font units to pixels
		const float unitScale = scale / pixelSize; // Font units to a text size of 1
		int ascent = 0;
		int descent = 0;
		int lineGap = 0;
		stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
		font->m_Ascent = static_cast<float>(ascent) * unitScale;
		font->m_Descent = static_cast<float>(-descent) * unitScale;
		font->m_LineHeight = static_cast<float>(ascent - descent + lineGap) * unitScale;
		font->m_DistanceRange = 255.0f / (static_cast<float>(EdgeValue) / Padding) / pixelSize;

		// Draw every letter.
		std::vector<GlyphBitmap> bitmaps;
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

				GlyphBitmap& bitmap = bitmaps.emplace_back();
				glm::ivec2 start = { 0, 0 };
				bitmap.Pixels.reset(stbtt_GetGlyphSDF(
					&info, scale, index, Padding, EdgeValue, static_cast<float>(EdgeValue) / Padding, &bitmap.Width,
					&bitmap.Height, &start.x, &start.y));
				if (!bitmap.Pixels)
				{
					// A space
					bitmap.Width = 0;
					bitmap.Height = 0;
					continue;
				}
				// The library counts pixels downwards.
				character.Picture.Min = glm::vec2(start.x, -(start.y + bitmap.Height)) / pixelSize;
				character.Picture.Max = glm::vec2(start.x + bitmap.Width, -start.y) / pixelSize;
			}
		}
		if (font->m_Characters.empty())
		{
			ENGINE_CORE_ERROR("The font '{}' has none of the letters that we need.", path.string());
			return nullptr;
		}

		// Copy them into one image.
		constexpr int imageWidth = 1024;
		Image image(imageWidth, Arrange(bitmaps, imageWidth), 1);
		for (size_t i = 0; i < bitmaps.size(); i++)
		{
			const GlyphBitmap& bitmap = bitmaps[i];
			for (int row = 0; row < bitmap.Height; row++)
			{
				const std::span<uint8_t> target = image.GetPixels().subspan(
					static_cast<size_t>((bitmap.Position.y + row) * imageWidth + bitmap.Position.x));
				std::copy_n(bitmap.Pixels.get() + row * bitmap.Width, bitmap.Width, target.begin());
			}
			const glm::vec2 imageSize = { image.GetWidth(), image.GetHeight() };
			const glm::vec2 topLeft = glm::vec2(bitmap.Position) / imageSize;
			const glm::vec2 bottomRight =
				glm::vec2(bitmap.Position + glm::ivec2(bitmap.Width, bitmap.Height)) / imageSize;
			font->m_Characters[i].Picture.UV = { topLeft, bottomRight };
		}

		// No smaller mip levels: they would mix the distances of neighbouring letters.
		TextureDescription description;
		description.Format = TextureFormat::R8;
		description.Width = image.GetWidth();
		description.Height = image.GetHeight();
		description.Name = path.filename().string();
		font->m_Image = Device::Get().CreateTexture(description);
		font->m_Image->Write(std::as_bytes(image.GetPixels()));

		font->m_Missing = font->GetGlyph('?');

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
