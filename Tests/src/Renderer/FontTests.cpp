#include "TestFiles.h"
#include "TestGraphics.h"

#include "Engine/Core/FileSystem.h"
#include "Engine/Renderer/Font.h"

#include <doctest/doctest.h>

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

	// Letters that the font does not have
	CHECK(font->GetGlyph(U'漢').UV == font->GetGlyph('?').UV);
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
