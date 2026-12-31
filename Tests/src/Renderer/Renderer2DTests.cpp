// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestGraphics.h"

#include "Engine/Core/FileSystem.h"
#include "Engine/Renderer/Camera2D.h"
#include "Engine/Renderer/Font.h"
#include "Engine/Renderer/Renderer2D.h"

#include <doctest/doctest.h>

#include <array>
#include <functional>

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

using namespace Engine;
using Tests::GraphicsFixture;
using Tests::MatchesReference;

using Rgba = std::array<int, 4>;

static Rgba GetPixel(const Image& image, uint32_t x, uint32_t y)
{
	const std::span<const uint8_t> pixel = image.GetPixel(x, y);
	return { pixel[0], pixel[1], pixel[2], pixel.size() == 4 ? pixel[3] : 255 }; // The window has no alpha.
}

static bool IsNear(const Rgba& a, const Rgba& b)
{
	for (size_t i = 0; i < a.size(); i++)
	{
		if (std::abs(a[i] - b[i]) > 2)
			return false;
	}
	return true;
}

static constexpr Rgba White = { 255, 255, 255, 255 };
static constexpr Rgba Black = { 0, 0, 0, 255 };
static constexpr Rgba Red = { 255, 0, 0, 255 };
static constexpr Rgba Green = { 0, 255, 0, 255 };
static constexpr Rgba Blue = { 0, 0, 255, 255 };

namespace
{

	// The view is 32 wide and 20 high, so one unit has 10 pixels. The pixel of a position is
	// (160 + 10 * x, 100 - 10 * y).
	class Renderer2DFixture : public GraphicsFixture
	{
		protected:
			Renderer2DFixture() { m_Camera.Height = 20.0f; }

			Image Draw(const std::function<void()>& draw, TextureFormat format = TextureFormat::SRGBA8)
			{
				const Ref<Framebuffer> target = CreateTarget(format);
				m_Device->BeginFrame();
				m_Renderer.Begin(m_Camera, { .Target = target.get(), .ClearColor = m_ClearColor });
				draw();
				m_Renderer.End();
				m_Device->EndFrame();
				return ReadImage(*target->GetColor());
			}

			// 2x2 pixels: red, green / blue, white
			static Ref<Texture> CreateFourColors()
			{
				Image image(2, 2, 4);
				std::ranges::copy(
					std::array<uint8_t, 16>{ 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255 },
					image.GetPixels().begin());
				return Device::Get().CreateTexture(image, true);
			}

			Renderer2D m_Renderer;
			Camera2D m_Camera;
			glm::vec4 m_ClearColor = Color::Black;
	};

}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: rectangles are where they should be")
{
	const Image image = Draw(
		[&]
		{
			m_Renderer.DrawRectangle({ .Position = { 5.0f, 3.0f }, .Size = { 4.0f, 2.0f } });
			// Turned by 90 degrees, so it is 2 wide and 6 high
			m_Renderer.DrawRectangle(
				{ .Position = { -8.0f, 0.0f }, .Size = { 6.0f, 2.0f }, .Rotation = glm::half_pi<float>() },
				{ .Color = Color::Hex(0xFF0000) });
		});
	CHECK(GetPixel(image, 210, 70) == White);
	CHECK(GetPixel(image, 191, 61) == White);
	CHECK(GetPixel(image, 188, 70) == Black);
	CHECK(GetPixel(image, 210, 58) == Black);
	CHECK(GetPixel(image, 80, 72) == Red);
	CHECK(GetPixel(image, 80, 128) == Red);
	CHECK(GetPixel(image, 92, 100) == Black);
	CHECK(m_Device->GetStatistics().DrawCalls == 1);
}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: colors look the same on every target")
{
	// Also the clear color
	m_ClearColor = Color::Hex(0x20283C);
	const auto draw = [&]
	{
		m_Renderer.DrawRectangle({ .Size = { 4.0f, 4.0f } }, { .Color = Color::Hex(0xFF8040) });
		m_Renderer.DrawSprite({ .Position = { 8.0f, 0.0f } }, Sprite(), { .Color = Color::Hex(0x406080) });
	};
	for (const TextureFormat format : { TextureFormat::SRGBA8, TextureFormat::RGBA8 })
	{
		const Image image = Draw(draw, format);
		CHECK(IsNear(GetPixel(image, 160, 100), { 0xFF, 0x80, 0x40, 255 }));
		CHECK(IsNear(GetPixel(image, 240, 100), { 0x40, 0x60, 0x80, 255 }));
		CHECK(IsNear(GetPixel(image, 5, 5), { 0x20, 0x28, 0x3C, 255 }));
	}

	m_Device->BeginFrame();
	m_Renderer.Begin(m_Camera, { .ClearColor = m_ClearColor });
	draw();
	m_Renderer.End();
	const Image window = m_Device->ReadWindow();
	m_Device->EndFrame();
	CHECK(IsNear(GetPixel(window, 160, 100), { 0xFF, 0x80, 0x40, 255 }));
	CHECK(IsNear(GetPixel(window, 5, 5), { 0x20, 0x28, 0x3C, 255 }));
}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: sprites show the right part of the image")
{
	const Ref<Texture> colors = CreateFourColors();
	const Sprite whole(colors, Filter::Nearest);
	const SpriteSheet sheet(colors, { 1, 1 });
	const auto drawAt = [&](float x, const Sprite& sprite, const SpriteStyle& style)
	{ m_Renderer.DrawSprite({ .Position = { x, 0.0f }, .Size = { 4.0f, 4.0f } }, sprite, style); };
	const Image image = Draw(
		[&]
		{
			drawAt(-12.0f, whole, {});
			drawAt(-6.0f, whole, { .FlipX = true });
			drawAt(0.0f, whole, { .FlipY = true });
			drawAt(6.0f, whole, { .Repeat = { 2.0f, 1.0f } });
			drawAt(12.0f, sheet.Get(1), {}); // Blurred, but without its neighbours
		});
	// Red is at the top left.
	CHECK(GetPixel(image, 30, 90) == Red);
	CHECK(GetPixel(image, 50, 90) == Green);
	CHECK(GetPixel(image, 30, 110) == Blue);
	CHECK(GetPixel(image, 90, 90) == Green);
	CHECK(GetPixel(image, 110, 90) == Red);
	CHECK(GetPixel(image, 150, 90) == Blue);
	CHECK(GetPixel(image, 150, 110) == Red);
	// Two times red and green next to each other
	CHECK(GetPixel(image, 205, 90) == Red);
	CHECK(GetPixel(image, 215, 90) == Green);
	CHECK(GetPixel(image, 225, 90) == Red);
	CHECK(GetPixel(image, 235, 90) == Green);
	for (const uint32_t x : { 261u, 280u, 299u })
	{
		CHECK(GetPixel(image, x, 81) == Green);
		CHECK(GetPixel(image, x, 119) == Green);
	}
	// The different filters need two entries in the list of images, but not two draw calls.
	CHECK(m_Device->GetStatistics().DrawCalls == 1);
}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: small pictures of a sheet do not mix with their neighbours")
{
	// Four pictures of 10x10 pixels: red, green, blue, white. The smaller versions of the image
	// have blocks of 4x4 or 8x8 pixels, which do not fit into 10.
	Image pixels(40, 10, 4);
	const std::array<Rgba, 4> colors = { Red, Green, Blue, White };
	for (uint32_t y = 0; y < 10; y++)
	{
		for (uint32_t x = 0; x < 40; x++)
			std::ranges::copy(colors[x / 10], pixels.GetPixel(x, y).begin());
	}
	const SpriteSheet sheet(m_Device->CreateTexture(pixels, true), { 10, 10 });
	const Image image = Draw(
		[&]
		{
			// From 14 pixels down to 2 pixels
			for (uint32_t size = 1; size <= 7; size++)
			{
				for (uint32_t i = 0; i < 4; i++)
					m_Renderer.DrawSprite(
						{ .Position = { -15.0f + float(i) * 2.0f, -9.0f + float(size) * 2.0f },
						  .Size = glm::vec2(float(size) * 0.2f) },
						sheet.Get(i));
			}
		});
	for (uint32_t y = 0; y < Height; y++)
	{
		for (uint32_t x = 0; x < 80; x++)
		{
			const Rgba pixel = GetPixel(image, x, y);
			const Rgba& expected = colors[x / 20];
			REQUIRE_MESSAGE((pixel == Black || pixel == expected), x, " ", y);
		}
	}
}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: pixel art never blends two sizes of an image")
{
	const Ref<Texture> texture = m_Device->CreateTexture(
		{ .Format = TextureFormat::SRGBA8, .Width = 16, .Height = 16, .MipLevels = 2, .Name = "Two sizes" });
	const auto fill = [&](uint32_t mip, const std::array<uint8_t, 4>& color)
	{
		std::vector<std::array<uint8_t, 4>> pixels((16u >> mip) * (16u >> mip), color);
		texture->Write(std::as_bytes(std::span(pixels)), mip);
	};
	fill(0, { 255, 0, 0, 255 });
	fill(1, { 0, 255, 0, 255 });
	const Image image = Draw(
		[&]
		{
			// 11 pixels are between the two sizes.
			m_Renderer.DrawSprite(
				{ .Position = { -5.0f, 0.0f }, .Size = { 1.1f, 1.1f } }, Sprite(texture, Filter::Nearest));
			m_Renderer.DrawSprite({ .Position = { 5.0f, 0.0f }, .Size = { 1.1f, 1.1f } }, Sprite(texture));
		});
	const Rgba sharp = GetPixel(image, 110, 100);
	CHECK((sharp == Red || sharp == Green));
	const Rgba smooth = GetPixel(image, 210, 100);
	CHECK(smooth[0] > 50);
	CHECK(smooth[1] > 50);
}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: layers decide what is in front")
{
	const auto draw = [&](int layer, const glm::vec4& color)
	{ m_Renderer.DrawRectangle({ .Size = { 4.0f, 4.0f }, .Layer = layer }, { .Color = color }); };
	const glm::vec4 red = Color::Hex(0xFF0000);
	const glm::vec4 green = Color::Hex(0x00FF00);
	const glm::vec4 blue = Color::Hex(0x0000FF);

	Image image = Draw(
		[&]
		{
			draw(0, red);
			draw(0, green);
		});
	CHECK(GetPixel(image, 160, 100) == Green); // The last one is in front.

	image = Draw(
		[&]
		{
			draw(1, red);
			draw(-5, green);
			draw(0, blue);
		});
	CHECK(GetPixel(image, 160, 100) == Red);

	// The order within a layer stays, also when other layers are mixed in.
	image = Draw(
		[&]
		{
			for (int i = 0; i < 100; i++)
			{
				draw(3, i == 99 ? blue : red);
				draw(-i, green);
			}
		});
	CHECK(GetPixel(image, 160, 100) == Blue);
	CHECK(m_Device->GetStatistics().DrawCalls == 1);
}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: transparent and additive colors")
{
	const Image image = Draw(
		[&]
		{
			m_Renderer.DrawRectangle({ .Size = { 30.0f, 4.0f } }, { .Color = { 0.2f, 0.0f, 0.0f, 1.0f } });
			m_Renderer.DrawRectangle(
				{ .Position = { -10.0f, 0.0f }, .Size = { 2.0f, 2.0f } }, { .Color = { 0.0f, 1.0f, 0.0f, 0.5f } });
			m_Renderer.DrawSprite(
				{ .Position = { 10.0f, 0.0f }, .Size = { 2.0f, 2.0f } }, Sprite(),
				{ .Color = { 0.3f, 1.0f, 0.0f, 0.5f }, .IsAdditive = true });
		});
	const auto toByte = [](float linear)
	{ return static_cast<int>(std::lround(Color::LinearToSrgb(glm::vec3(linear)).r * 255.0f)); };
	CHECK(IsNear(GetPixel(image, 160, 100), { toByte(0.2f), 0, 0, 255 }));
	CHECK(IsNear(GetPixel(image, 60, 100), { toByte(0.1f), toByte(0.5f), 0, 255 }));
	CHECK(IsNear(GetPixel(image, 260, 100), { toByte(0.35f), toByte(0.5f), 0, 255 }));
	CHECK(m_Device->GetStatistics().DrawCalls == 1);
}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: many images need few draw calls")
{
	std::vector<Sprite> sprites;
	for (uint32_t i = 0; i < 40; i++)
	{
		Image pixel(1, 1, 4);
		std::ranges::copy(std::array<uint8_t, 4>{ static_cast<uint8_t>(i * 6), 0, 0, 255 }, pixel.GetPixels().begin());
		sprites.emplace_back(m_Device->CreateTexture(pixel, true));
	}
	const auto drawAll = [&]
	{
		for (uint32_t i = 0; i < 40; i++)
			m_Renderer.DrawSprite({ .Position = { -15.5f + float(i % 32), float(i / 32) } }, sprites[i]);
	};
	const Image image = Draw(
		[&]
		{
			drawAll();
			drawAll(); // Every image again
		});
	for (uint32_t i = 0; i < 40; i++)
		CHECK(IsNear(GetPixel(image, 5 + i % 32 * 10, 100 - i / 32 * 10), { int(i) * 6, 0, 0, 255 }));
	// 80 sprites with 16 images per draw call, 40 images two times
	CHECK(m_Device->GetStatistics().DrawCalls == 5);

	// Nothing from the last frame is left.
	const Image empty = Draw([] {});
	CHECK(GetPixel(empty, 5, 100) == Black);
	CHECK(m_Device->GetStatistics().DrawCalls == 0);
}

TEST_CASE_FIXTURE(Renderer2DFixture, "2D renderer: things in a 3D scene can be hidden")
{
	const Ref<Framebuffer> target = CreateTarget(TextureFormat::SRGBA8);
	const auto at = [](float x, float z)
	{ return glm::scale(glm::translate(glm::mat4(1.0f), { x, 0.0f, z }), glm::vec3(4.0f)); };
	m_Device->BeginFrame();
	// Depth goes from 1 (near) to 0 (far). This wall is in the middle.
	m_Commands.BeginRenderPass({ .Target = target.get(), .ClearDepth = 0.5f });
	m_Commands.EndRenderPass();
	const glm::mat4 matrix = m_Camera.GetViewProjection(1.6f);
	// A pass without a depth test must not change the depth.
	m_Renderer.Begin(matrix, { .Target = target.get() });
	m_Renderer.DrawRectangle({ .Position = { 0.0f, 8.0f } });
	m_Renderer.End();
	m_Renderer.Begin(matrix, { .Target = target.get(), .HasDepthTest = true });
	m_Renderer.DrawRectangle(at(-5.0f, 0.5f));
	m_Renderer.DrawRectangle(at(5.0f, -0.5f));
	m_Renderer.End();
	m_Device->EndFrame();
	const Image image = ReadImage(*target->GetColor());
	CHECK(GetPixel(image, 110, 100) == White);
	CHECK(IsNear(GetPixel(image, 210, 100), { 0, 0, 0, GetPixel(image, 5, 5)[3] }));
}

TEST_CASE_FIXTURE(Renderer2DFixture, "Image: 2D shapes, sprites and text")
{
	const std::optional<Image> coins = Image::Load(FileSystem::GetAssetPath("sandbox/textures/Coins.png"));
	REQUIRE(coins);
	const SpriteSheet sheet(m_Device->CreateTexture(*coins, true), { 32, 32 }, Filter::Nearest);
	const Font& font = *Renderer::GetDefaultFont();
	m_ClearColor = Color::Hex(0x20283C);
	const Image image = Draw(
		[&]
		{
			// Shapes
			m_Renderer.DrawRectangle({ .Position = { -13.0f, 7.0f }, .Size = { 4.0f, 4.0f } });
			m_Renderer.DrawRectangle(
				{ .Position = { -8.0f, 7.0f }, .Size = { 4.0f, 4.0f }, .Rotation = 0.4f },
				{ .Color = Color::Hex(0xE04040), .CornerRadius = 1.0f });
			m_Renderer.DrawRectangle(
				{ .Position = { -3.0f, 7.0f }, .Size = { 4.0f, 4.0f } },
				{ .Color = Color::Hex(0x40E080), .CornerRadius = 0.8f, .Outline = 0.4f });
			m_Renderer.DrawCircle({ 2.0f, 7.0f }, 2.0f, { .Color = Color::Hex(0x4080E0) });
			m_Renderer.DrawCircle({ 7.0f, 7.0f }, 2.0f, { .Color = Color::Hex(0xF0D040), .Outline = 0.3f });
			m_Renderer.DrawLine({ 10.0f, 5.0f }, { 15.0f, 9.0f }, 0.3f, Color::Hex(0xFF80FF));
			m_Renderer.DrawLine({ 10.0f, 9.0f }, { 15.0f, 5.0f }, 0.1f);

			// Sprites
			for (uint32_t i = 0; i < 8; i++)
				m_Renderer.DrawSprite(
					{ .Position = { -14.0f + float(i) * 4.0f, 2.0f }, .Size = { 3.2f, 3.2f } }, sheet.Get(i));

			// Text
			m_Renderer.DrawText(font, "Hello, World! ÄÖÜ é", { -15.0f, -3.0f }, { .Size = 3.0f });
			m_Renderer.DrawText(
				font, "right\nalignment", { 15.0f, -5.5f },
				{ .Color = Color::Hex(0xF0D040), .Size = 2.0f, .Alignment = TextAlignment::Right });
			m_Renderer.DrawText(font, "small text is readable", { -15.0f, -5.0f }, { .Size = 1.3f });
			m_Renderer.DrawText(
				font, "Glow", { -15.0f, -8.5f }, { .Color = Color::Hex(0x40C0FF), .Size = 3.0f, .Softness = 0.15f });
			m_Renderer.DrawText(font, "Glow", { -15.0f, -8.5f }, { .Size = 3.0f, .Weight = -0.02f });
			glm::mat4 transform = glm::translate(glm::mat4(1.0f), { -5.0f, -9.0f, 0.0f });
			transform = glm::rotate(transform, 0.2f, { 0.0f, 0.0f, 1.0f });
			m_Renderer.DrawText(font, "turned", transform, { .Size = 2.5f, .Weight = 0.04f });
		});
	CHECK(m_Device->GetStatistics().DrawCalls == 1);
	CHECK(MatchesReference(image, "Renderer2D"));
}
