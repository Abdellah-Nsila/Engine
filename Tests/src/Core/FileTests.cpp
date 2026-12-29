#include <doctest/doctest.h>

#include "Engine/Core/FileSystem.h"
#include "Engine/Renderer/Image.h"
#include "TestFiles.h"

using namespace Engine;

TEST_CASE("FileSystem: writes and reads a file, and creates its folder")
{
	const TemporaryFolder folder("files");
	const std::string text = "first line\nsecond line\0after a zero";

	REQUIRE(FileSystem::WriteText(folder / "new/folder/file.txt", text));
	CHECK(FileSystem::ReadText(folder / "new/folder/file.txt") == text);

	REQUIRE(FileSystem::WriteText(folder / "new/folder/file.txt", "short"));
	CHECK(FileSystem::ReadText(folder / "new/folder/file.txt") == "short");
	CHECK_FALSE(std::filesystem::exists(folder / "new/folder/file.txt.tmp"));
}

TEST_CASE("FileSystem: missing files and folders give no value")
{
	const TemporaryFolder folder("missing");
	CHECK_FALSE(FileSystem::ReadText(folder / "nothing.txt").has_value());
	CHECK_FALSE(FileSystem::ReadBinary(folder / "").has_value());
	CHECK_FALSE(FileSystem::WriteText("/proc/engine/cannot-write-here.txt", "text"));
}

TEST_CASE("Image: a saved PNG loads with the same pixels")
{
	const TemporaryFolder folder("image");
	Image image(3, 2, 4);
	for (size_t i = 0; i < image.GetPixels().size(); i++)
		image.GetPixels()[i] = static_cast<uint8_t>(i * 10);
	REQUIRE(image.SavePng(folder / "image.png"));

	const std::optional<Image> loaded = Image::Load(folder / "image.png");
	REQUIRE(loaded.has_value());
	CHECK(loaded->GetWidth() == 3);
	CHECK(loaded->GetHeight() == 2);
	CHECK(loaded->GetChannels() == 4);
	CHECK(std::ranges::equal(loaded->GetPixels(), image.GetPixels()));

	const std::optional<Image> gray = Image::Load(folder / "image.png", 1);
	REQUIRE(gray.has_value());
	CHECK(gray->GetPixels().size() == 6);
}

TEST_CASE("Image: a damaged file is an error, not a crash")
{
	const TemporaryFolder folder("damaged");
	REQUIRE(FileSystem::WriteText(folder / "not-an-image.png", "hello"));
	CHECK_FALSE(Image::Load(folder / "not-an-image.png").has_value());
	REQUIRE(FileSystem::WriteText(folder / "empty.png", ""));
	CHECK_FALSE(Image::Load(folder / "empty.png").has_value());
}

TEST_CASE("Image: flipping swaps the rows")
{
	Image image(1, 3, 1);
	image.GetPixel(0, 0)[0] = 1;
	image.GetPixel(0, 1)[0] = 2;
	image.GetPixel(0, 2)[0] = 3;
	image.FlipVertically();
	CHECK(image.GetPixel(0, 0)[0] == 3);
	CHECK(image.GetPixel(0, 1)[0] == 2);
	CHECK(image.GetPixel(0, 2)[0] == 1);
}
