// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "EditorDriver.h"
#include "Thumbnails.h"

#include <Engine.h>
#include <Engine/Scene/FieldFile.h>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace Editor;
using namespace Engine;
using namespace Tests;

namespace
{

	// Asks for one picture in every frame, like a panel does.
	class PictureLayer final : public Layer
	{
		public:
			explicit PictureLayer(std::string asset) : m_Asset(std::move(asset)) {}

			void OnImGuiRender() override
			{
				m_Thumbnails.Update();
				std::error_code error;
				const auto time = std::filesystem::last_write_time(FileSystem::GetAssetPath(m_Asset), error);
				m_Picture = m_Thumbnails.Get(m_Asset, time.time_since_epoch().count());
			}

			[[nodiscard]] bool IsBusy() const { return m_Thumbnails.IsBusy(); }
			[[nodiscard]] bool HasPicture() const { return m_Picture != nullptr; }

			// The color in the middle: 'r', 'g', 'b', 'w' for white, or '-'
			[[nodiscard]] char GetColor() const
			{
				if (!m_Picture)
					return '-';
				const std::vector<std::byte> pixels = m_Picture->Read();
				const size_t middle = (Thumbnails::Size / 2 * Thumbnails::Size + Thumbnails::Size / 2) * 4;
				std::array<int, 3> color = {};
				for (size_t i = 0; i < color.size(); i++)
					color[i] = std::to_integer<int>(pixels.at(middle + i));
				// Light makes every color a bit whiter.
				const auto strongest = std::ranges::max_element(color);
				return *strongest - std::ranges::min(color) < 40 ? 'w' : "rgb"[strongest - color.begin()];
			}

		private:
			std::string m_Asset;
			Thumbnails m_Thumbnails;
			Ref<Texture> m_Picture;
	};

	void WriteMaterial(const std::filesystem::path& path, const glm::vec4& color, const std::string& image = {})
	{
		MaterialFile file;
		file.Values.BaseColor = color;
		file.Values.Roughness = 1.0f;
		file.BaseColorImage = AssetManager::GetHandle(image);
		REQUIRE(SaveFields(path, file));
	}

	void WriteImage(const std::filesystem::path& path, uint8_t red, uint8_t green, uint8_t blue)
	{
		Image image(256, 256, 4);
		for (uint32_t y = 0; y < image.GetHeight(); y++)
		{
			for (uint32_t x = 0; x < image.GetWidth(); x++)
				std::ranges::copy(std::array<uint8_t, 4>{ red, green, blue, 255 }, image.GetPixel(x, y).begin());
		}
		REQUIRE(image.SavePng(path));
	}

	// Waits until the picture has this color. Changed files are noticed after about a second.
	bool GetsColor(EditorDriver& driver, const PictureLayer& layer, char color)
	{
		const Timer timer;
		while (layer.GetColor() != color && timer.GetSeconds() < 5.0f)
			driver.RunFrames(1);
		return layer.GetColor() == color;
	}

	// Files in a folder that the editor does not show, so only the test loads them
	class HiddenFiles
	{
		public:
			HiddenFiles() { std::filesystem::create_directories(m_Assets.GetPath("assets/hidden")); }
			[[nodiscard]] std::filesystem::path GetPath(const std::string& name) const
			{
				return m_Assets.GetPath("assets/hidden/" + name);
			}

		private:
			TemporaryAssets m_Assets;
	};

	constexpr glm::vec4 Red = { 1.0f, 0.0f, 0.0f, 1.0f };
	constexpr glm::vec4 Green = { 0.0f, 1.0f, 0.0f, 1.0f };
	constexpr glm::vec4 White = { 1.0f, 1.0f, 1.0f, 1.0f };

}

TEST_CASE("Thumbnails: a damaged model has no picture until it is repaired")
{
	const HiddenFiles files;
	REQUIRE(FileSystem::WriteText(files.GetPath("Tree.glb"), "This is not a model."));
	EditorDriver driver;
	const PictureLayer& layer = driver.GetApplication().PushLayer<PictureLayer>("hidden/Tree.glb");
	driver.RunFrames(1);
	AssetManager::WaitForAll();
	driver.RunFrames(3);
	CHECK(AssetManager::GetState(AssetManager::GetHandle("hidden/Tree.glb")) == AssetState::Failed);
	CHECK_FALSE(layer.IsBusy()); // Or the editor would never rest again.
	CHECK_FALSE(layer.HasPicture());

	const std::filesystem::path good = std::filesystem::path(ENGINE_TEST_DIRECTORY) / "models/Features.glb";
	REQUIRE(std::filesystem::exists(good));
	std::filesystem::copy_file(good, files.GetPath("Tree.glb"), std::filesystem::copy_options::overwrite_existing);
	const Timer timer;
	while (!layer.HasPicture() && timer.GetSeconds() < 5.0f)
		driver.RunFrames(1);
	CHECK(layer.HasPicture());
	CHECK_FALSE(layer.IsBusy());
}

TEST_CASE("Thumbnails: the picture of a material changes with its file")
{
	const HiddenFiles files;
	WriteMaterial(files.GetPath("Paint.material"), Red);
	EditorDriver driver;
	const PictureLayer& layer = driver.GetApplication().PushLayer<PictureLayer>("hidden/Paint.material");
	CHECK(GetsColor(driver, layer, 'r'));
	WriteMaterial(files.GetPath("Paint.material"), Green);
	CHECK(GetsColor(driver, layer, 'g'));
	driver.RunFrames(3);
	CHECK_FALSE(layer.IsBusy());
}

TEST_CASE("Thumbnails: the picture of a material has the images that come later")
{
	const HiddenFiles files;
	WriteImage(files.GetPath("Leaf.png"), 0, 255, 0);
	WriteMaterial(files.GetPath("Leaf.material"), White, "hidden/Leaf.png");
	EditorDriver driver;
	const PictureLayer& layer = driver.GetApplication().PushLayer<PictureLayer>("hidden/Leaf.material");
	CHECK(GetsColor(driver, layer, 'g'));
	CHECK_FALSE(layer.IsBusy());
}
