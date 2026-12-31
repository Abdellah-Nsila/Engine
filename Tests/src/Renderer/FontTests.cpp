// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestFiles.h"
#include "TestGraphics.h"

#include "Engine/Core/FileSystem.h"
#include "Engine/Renderer/Font.h"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <fstream>
#include <initializer_list>
#include <string_view>
#include <vector>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>

using namespace Engine;
using Tests::GraphicsFixture;

TEST_CASE_FIXTURE(GraphicsFixture, "Font: letters and lengths")
{
	const Ref<Font> font = Renderer::GetDefaultFont();
	REQUIRE(font);
	CHECK(font == Renderer::GetDefaultFont());

	// All lengths are for a text size of 1. The letter H has a height of about 0.7.
	CHECK(font->GetAscent() > 0.7f);
	CHECK(font->GetDescent() > 0.1f);
	CHECK(font->GetLineHeight() >= font->GetAscent() + font->GetDescent());
	const Font::Glyph& letter = font->GetGlyph('H');
	const float padding = 8.0f / 48.0f; // The picture has a border.
	CHECK(letter.Min.y == doctest::Approx(-padding).epsilon(0.15));
	CHECK(letter.Max.y == doctest::Approx(0.711f + padding).epsilon(0.05));
	CHECK(letter.Advance > font->GetGlyph('i').Advance);
	CHECK(font->GetGlyph(U'é').Max.y > font->GetGlyph(U'e').Max.y);

	CHECK(font->MeasureLine("") == 0.0f);
	CHECK(font->MeasureLine("HH") == doctest::Approx(letter.Advance * 2.0f));
	CHECK(font->MeasureLine("AV") < font->GetGlyph('A').Advance + font->GetGlyph('V').Advance);
	CHECK(font->MeasureLine("é") == font->GetGlyph(U'é').Advance);

	const glm::vec2 size = font->Measure("H\nHHH\nH");
	CHECK(size.x == doctest::Approx(font->MeasureLine("HHH")));
	CHECK(size.y == doctest::Approx(font->GetLineHeight() * 3.0f));

	// A space moves the next letter but has no picture.
	int count = 0;
	float lastX = 0.0f;
	font->ForEachGlyph(
		"H H",
		[&](const Font::Glyph&, float x)
		{
			count++;
			lastX = x;
		});
	CHECK(count == 2);
	CHECK(lastX == doctest::Approx(letter.Advance + font->GetGlyph(' ').Advance));

	// Text files from Windows end their lines with \r\n.
	CHECK(font->MeasureLine("H\r") == font->MeasureLine("H"));
	CHECK(font->MeasureLine("\t") == doctest::Approx(font->MeasureLine("    ")));

	// Letters that the font does not have
	CHECK(font->GetGlyph(U'漢').UV == font->GetGlyph('?').UV);
}

// The value of the font image at a position of the letter: above 0.5 is inside.
static float GetDistanceValue(const Font& font, char32_t character, const glm::vec2& position)
{
	const Font::Glyph& glyph = font.GetGlyph(character);
	const Texture& texture = *font.GetImage();
	const std::vector<std::byte> pixels = texture.Read();
	const glm::vec2 part = (position - glyph.Min) / (glyph.Max - glyph.Min);
	const glm::vec2 uv = glm::mix(glm::vec2(glyph.UV.x, glyph.UV.w), glm::vec2(glyph.UV.z, glyph.UV.y), part);
	const auto x = static_cast<size_t>(uv.x * float(texture.GetWidth()));
	const auto y = static_cast<size_t>(uv.y * float(texture.GetHeight()));
	return float(std::to_integer<int>(pixels[y * texture.GetWidth() + x])) / 255.0f;
}

TEST_CASE_FIXTURE(GraphicsFixture, "Font: the image contains the distance to the edge")
{
	const Ref<Font> font = Renderer::GetDefaultFont();
	// The l is a vertical bar. Find its middle.
	const Font::Glyph& glyph = font->GetGlyph('l');
	const float center = (glyph.Min.x + glyph.Max.x) * 0.5f;
	CHECK(GetDistanceValue(*font, 'l', { center, 0.3f }) > 0.6f);
	// 0.1 outside of the bar. The bar is about 0.13 wide.
	const float outside = 0.5f - 0.1f / font->GetDistanceRange();
	CHECK(GetDistanceValue(*font, 'l', { center + 0.165f, 0.3f }) == doctest::Approx(outside).epsilon(0.2));
	// The hole of the o
	CHECK(GetDistanceValue(*font, 'o', { font->GetGlyph('o').Advance * 0.5f, 0.27f }) < 0.4f);
}

namespace
{

	// Writes numbers with the most significant byte first, as font files need them.
	class FontWriter
	{
		public:
			FontWriter& Byte(int value)
			{
				Data.push_back(static_cast<std::byte>(value));
				return *this;
			}
			FontWriter& Short(int value) { return Byte(value >> 8 & 0xFF).Byte(value & 0xFF); }
			FontWriter& Long(uint32_t value) { return Short(int(value >> 16)).Short(int(value & 0xFFFF)); }
			FontWriter& Text(std::string_view text)
			{
				for (const char letter : text)
					Byte(letter);
				return *this;
			}
			FontWriter& Append(const FontWriter& other)
			{
				Data.insert(Data.end(), other.Data.begin(), other.Data.end());
				return *this;
			}
			// An "INDEX" with one or more entries
			FontWriter& Index(std::initializer_list<FontWriter> entries)
			{
				Short(int(entries.size())).Byte(2).Short(1);
				size_t end = 1;
				for (const FontWriter& entry : entries)
					Short(int(end += entry.Data.size()));
				for (const FontWriter& entry : entries)
					Append(entry);
				return *this;
			}

			std::vector<std::byte> Data;
	};

	// A circle in four curves, drawn with the instructions of PostScript fonts
	void AddCircle(FontWriter& writer, int startX, int radius, bool isClockwise)
	{
		const auto number = [&](double value) { writer.Byte(28).Short(int(std::lround(value))); };
		number(startX);
		number(0);
		writer.Byte(21); // Move
		const double r = radius;
		const double k = r * 0.5523; // The distance of the control points for a circle
		const double side = isClockwise ? -1.0 : 1.0;
		const std::array<std::array<double, 6>, 4> curves = { {
			{ 0, k, k - r, r - k, -k, 0 },
			{ -k, 0, k - r, k - r, 0, -k },
			{ 0, -k, r - k, k - r, k, 0 },
			{ k, 0, r - k, r - k, 0, k },
		} };
		for (const std::array<double, 6>& curve : curves)
		{
			for (size_t i = 0; i < curve.size(); i++)
				number(curve[i] * (i % 2 == 1 ? side : 1.0));
			writer.Byte(8); // Curve
		}
	}

	// A font that contains only the letter O: a ring around (0.5, 0) with the radius 0.4 outside
	// and 0.2 inside. PostScript outlines use a different kind of curve than TrueType.
	std::vector<std::byte> CreatePostScriptFont()
	{
		FontWriter ring;
		AddCircle(ring, 900, 400, false);
		AddCircle(ring, -200, 200, true); // Starts where the first circle ended
		ring.Byte(14);
		const FontWriter empty = FontWriter().Byte(14);

		// Header, name, settings, no texts, no functions, then the letters
		FontWriter start;
		start.Byte(1).Byte(0).Byte(4).Byte(2).Index({ FontWriter().Text("Test") });
		constexpr size_t settingsSize = 7 + 6; // An index with one entry of 6 bytes
		constexpr size_t emptyIndexSize = 2;
		const auto lettersPosition = uint32_t(start.Data.size() + settingsSize + 2 * emptyIndexSize);
		start.Index({ FontWriter().Byte(29).Long(lettersPosition).Byte(17) }).Short(0).Short(0);
		REQUIRE(start.Data.size() == lettersPosition);
		start.Index({ empty, ring });

		FontWriter characterMap; // One table for Unicode, in which 'O' is letter 1
		characterMap.Short(0).Short(1).Short(3).Short(1).Long(12);
		characterMap.Short(6).Short(12).Short(0).Short('O').Short(1).Short(1);
		FontWriter head;
		head.Long(0x10000).Long(0).Long(0).Long(0x5F0F3CF5).Short(0).Short(1000);
		head.Data.resize(54);
		FontWriter horizontal;
		horizontal.Long(0x10000).Short(800).Short(-200).Short(0);
		horizontal.Data.resize(34);
		horizontal.Short(2);
		FontWriter widths;
		widths.Short(500).Short(0).Short(1000).Short(0);
		FontWriter count;
		count.Long(0x5000).Short(2);

		const std::array<std::pair<std::string_view, const FontWriter*>, 6> tables = { {
			{ "CFF ", &start },
			{ "cmap", &characterMap },
			{ "head", &head },
			{ "hhea", &horizontal },
			{ "hmtx", &widths },
			{ "maxp", &count },
		} };
		FontWriter font;
		font.Text("OTTO").Short(int(tables.size())).Short(0).Short(0).Short(0);
		size_t position = 12 + tables.size() * 16;
		for (const auto& [name, table] : tables)
		{
			font.Text(name).Long(0).Long(uint32_t(position)).Long(uint32_t(table->Data.size()));
			position += table->Data.size();
		}
		for (const auto& [name, table] : tables)
			font.Append(*table);
		return font.Data;
	}

}

TEST_CASE_FIXTURE(GraphicsFixture, "Font: PostScript outlines (.otf)")
{
	const TemporaryFolder folder("font");
	const std::vector<std::byte> file = CreatePostScriptFont();
	std::ofstream(folder / "Ring.otf", std::ios::binary)
		.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
	const Ref<Font> font = Font::Load(folder / "Ring.otf");
	REQUIRE(font);
	CHECK(font->GetGlyph('O').Advance == doctest::Approx(1.0));
	for (int i = 0; i < 16; i++)
	{
		const float angle = float(i) * glm::two_pi<float>() / 16.0f;
		const glm::vec2 direction = { std::cos(angle), std::sin(angle) };
		const glm::vec2 center = { 0.5f, 0.0f };
		CHECK(GetDistanceValue(*font, 'O', center + direction * 0.3f) > 0.7f);
		CHECK(GetDistanceValue(*font, 'O', center + direction * 0.1f) < 0.3f);
		CHECK(GetDistanceValue(*font, 'O', center + direction * 0.5f) < 0.3f);
	}
}

TEST_CASE_FIXTURE(GraphicsFixture, "Font: sizes")
{
	const std::filesystem::path path = FileSystem::GetAssetPath("engine/fonts/Roboto-Medium.ttf");
	const Ref<Font> small = Font::Load(path, 12.0f);
	const Ref<Font> large = Font::Load(path, 96.0f);
	REQUIRE(small);
	REQUIRE(large);
	CHECK(small->GetImage()->GetWidth() < large->GetImage()->GetWidth());
	CHECK(small->MeasureLine("Hello") == doctest::Approx(large->MeasureLine("Hello")));
	CHECK(small->GetDistanceRange() == large->GetDistanceRange());

	// Larger than any texture. This must not draw all letters before it fails.
	CHECK(Font::Load(path, 3000.0f) == nullptr);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Font: files that are not fonts")
{
	const TemporaryFolder folder("font");
	CHECK(Font::Load(folder / "missing.ttf") == nullptr);
	FileSystem::WriteText(folder / "short.ttf", "abc");
	CHECK(Font::Load(folder / "short.ttf") == nullptr);
	FileSystem::WriteText(folder / "text.ttf", "This is a text and not a font.");
	CHECK(Font::Load(folder / "text.ttf") == nullptr);
}
