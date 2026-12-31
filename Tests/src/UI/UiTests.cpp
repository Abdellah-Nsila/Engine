// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/Color.h"
#include "Engine/RHI/Device.h"
#include "Engine/UI/UiCanvas.h"
#include "Engine/UI/UiMenu.h"
#include "TestGraphics.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <array>
#include <functional>

using namespace Engine;

namespace
{

	constexpr float Frame = 1.0f / 60.0f;

	class UiFixture : public Tests::GraphicsFixture
	{
		protected:
			Image Draw(const std::function<void()>& draw)
			{
				const Ref<Framebuffer> target = CreateTarget();
				m_Device->BeginFrame();
				m_Commands.BeginRenderPass({ .Name = "Clear", .Target = target.get(), .ClearColor = Color::Black });
				m_Commands.EndRenderPass();
				m_Canvas.Begin(target.get());
				draw();
				m_Canvas.End();
				m_Device->EndFrame();
				return ReadImage(*target->GetColor());
			}

			// The position goes from 0 to 1.
			static glm::ivec3 GetPixel(const Image& image, float x, float y)
			{
				const size_t column = static_cast<size_t>(x * float(Width));
				const size_t row = static_cast<size_t>(y * float(Height));
				const uint8_t* pixel = image.GetPixels().data() + (row * Width + column) * 4;
				return { pixel[0], pixel[1], pixel[2] };
			}

			UiCanvas m_Canvas;
	};

	// A menu with one item of each kind
	class MenuFixture : public UiFixture
	{
		protected:
			void Run(const UiInput& input, float time = Frame)
			{
				static constexpr std::array<std::string_view, 3> names = { "Low", "Medium", "High" };
				Draw(
					[&]
					{
						m_Menu.Begin(m_Canvas, input, { 100.0f, 100.0f }, 600.0f, time);
						m_Clicks += m_Menu.Button("Play") ? 1 : 0;
						m_FocusText = m_Menu.GetFocusText();
						m_Changes += m_Menu.Toggle("Sound", m_IsOn) ? 1 : 0;
						m_Changes += m_Menu.Choice("Quality", m_Quality, names) ? 1 : 0;
						m_Changes += m_Menu.Slider("Volume", m_Volume, { .Step = 0.25f }) ? 1 : 0;
						m_Menu.End();
					});
			}

			// Holds something for one frame and lets it go again.
			void Press(const UiInput& input)
			{
				Run(input);
				Run({ .Mouse = input.Mouse });
			}

			glm::vec2 GetPlace(int item, float x) const
			{
				const UiMenuStyle& style = m_Menu.Style;
				return { 100.0f + 600.0f * x,
						 100.0f + float(item) * (style.ItemHeight + style.Spacing) + style.ItemHeight * 0.5f };
			}

			UiMenu m_Menu;
			std::optional<UiRect> m_FocusText; // After the button
			int m_Clicks = 0;
			int m_Changes = 0;
			bool m_IsOn = false;
			int m_Quality = 1;
			float m_Volume = 0.5f;
	};

}

TEST_CASE_FIXTURE(UiFixture, "UI: sizes are for a window that is 1080 high, from the top left corner")
{
	const Image image = Draw(
		[&]
		{
			CHECK(m_Canvas.GetHeight() == 1080.0f);
			CHECK(m_Canvas.GetWidth() == doctest::Approx(1080.0f * Width / Height));
			const glm::vec4 red = { 1.0f, 0.0f, 0.0f, 1.0f };
			m_Canvas.DrawRectangle({ { 0.0f, 0.0f }, { m_Canvas.GetWidth() * 0.5f, 270.0f } }, { .Color = red });
		});
	CHECK(GetPixel(image, 0.02f, 0.02f) == glm::ivec3(255, 0, 0));
	CHECK(GetPixel(image, 0.48f, 0.23f) == glm::ivec3(255, 0, 0));
	CHECK(GetPixel(image, 0.52f, 0.1f) == glm::ivec3(0));
	CHECK(GetPixel(image, 0.1f, 0.27f) == glm::ivec3(0));
}

TEST_CASE_FIXTURE(UiFixture, "UI: a part of the screen has its own corner and scale")
{
	const Image image = Draw(
		[&]
		{
			m_Canvas.SetPart({ 0.0f, 0.5f }, { 1.0f, 1.0f }, 0.5f);
			CHECK(m_Canvas.GetHeight() == 1080.0f);
			CHECK(m_Canvas.GetWidth() == doctest::Approx(2.0f * 1080.0f * Width / Height));
			m_Canvas.DrawRectangle({ { 0.0f, 0.0f }, { m_Canvas.GetWidth() * 0.25f, 540.0f } });
			// The mouse in the middle of the window is at the top of this part.
			const glm::vec2 mouse = m_Canvas.FromWindow({ 400.0f, 300.0f }, { 800.0f, 600.0f });
			CHECK(mouse.x == doctest::Approx(m_Canvas.GetWidth() * 0.5f));
			CHECK(mouse.y == doctest::Approx(0.0f));
		});
	CHECK(GetPixel(image, 0.1f, 0.48f) == glm::ivec3(0));
	CHECK(GetPixel(image, 0.02f, 0.52f) == glm::ivec3(255));
	CHECK(GetPixel(image, 0.23f, 0.73f) == glm::ivec3(255));
	CHECK(GetPixel(image, 0.27f, 0.6f) == glm::ivec3(0));
	CHECK(GetPixel(image, 0.1f, 0.77f) == glm::ivec3(0));
}

TEST_CASE_FIXTURE(UiFixture, "UI: text is in the middle, with a shadow")
{
	const auto findText = [&](const glm::vec4& shadow)
	{
		const Image image = Draw(
			[&]
			{
				m_Canvas.DrawText(
					"HHH", m_Canvas.GetSize() * 0.5f,
					{ .Size = 200.0f, .Alignment = TextAlignment::Center, .Shadow = shadow });
			});
		glm::vec2 min(1.0f);
		glm::vec2 max(0.0f);
		for (uint32_t y = 0; y < Height; y++)
			for (uint32_t x = 0; x < Width; x++)
			{
				const glm::vec2 place = (glm::vec2(x, y) + 0.5f) / glm::vec2(Width, Height);
				if (GetPixel(image, place.x, place.y).r > 128)
				{
					min = glm::min(min, place);
					max = glm::max(max, place);
				}
			}
		return (min + max) * 0.5f;
	};
	const glm::vec2 middle = findText(Color::Transparent);
	CHECK(middle.x == doctest::Approx(0.5f).epsilon(0.02));
	CHECK(middle.y == doctest::Approx(0.5f).epsilon(0.02));
	const glm::vec2 withShadow = findText(Color::White);
	CHECK(withShadow.y > middle.y - 0.01f);
}

TEST_CASE_FIXTURE(UiFixture, "UI: an arc starts at the top and goes clockwise")
{
	const Image image = Draw(
		[&]
		{
			m_Canvas.DrawArc(m_Canvas.GetSize() * 0.5f, 300.0f, 80.0f, 0.0f, glm::half_pi<float>());
			m_Canvas.DrawArc(m_Canvas.GetSize() * 0.5f, 100.0f, 20.0f, 1.0f, 1.0f); // Nothing
		});
	const float side = 300.0f * std::sqrt(0.5f);
	const auto getPixel = [&](float x, float y)
	{ return GetPixel(image, 0.5f + x / (1080.0f * Width / Height), 0.5f + y / 1080.0f); };
	CHECK(getPixel(side, -side) == glm::ivec3(255));
	CHECK(getPixel(-side, -side) == glm::ivec3(0));
	CHECK(getPixel(side, side) == glm::ivec3(0));
	CHECK(getPixel(0.0f, 0.0f) == glm::ivec3(0));
}

TEST_CASE_FIXTURE(MenuFixture, "UI menu: the keyboard chooses and changes values")
{
	Press({});
	CHECK(m_Menu.GetFocus() == 0);
	Press({ .Accept = true });
	CHECK(m_Clicks == 1);
	Press({ .Down = true });
	Press({ .Accept = true });
	CHECK(m_IsOn);
	Press({ .Left = true });
	CHECK_FALSE(m_IsOn);
	Press({ .Down = true });
	Press({ .Right = true });
	CHECK(m_Quality == 2);
	Press({ .Accept = true }); // Starts again at the beginning
	CHECK(m_Quality == 0);
	Press({ .Left = true });
	CHECK(m_Quality == 2);
	Press({ .Down = true });
	for (int i = 0; i < 4; i++)
		Press({ .Right = true });
	CHECK(m_Volume == 1.0f);
	Press({ .Left = true });
	CHECK(m_Volume == 0.75f);
	CHECK(m_Clicks == 1);

	Press({ .Down = true }); // From the last one to the first one, and back
	CHECK(m_Menu.GetFocus() == 0);
	Press({ .Up = true });
	CHECK(m_Menu.GetFocus() == 3);
}

TEST_CASE_FIXTURE(MenuFixture, "UI menu: held keys repeat, held buttons do not")
{
	Run({});
	for (int i = 0; i < 100; i++)
		Run({ .Accept = true });
	CHECK(m_Clicks == 1);
	Press({ .Down = true });
	Press({ .Down = true });
	Press({ .Down = true });
	m_Volume = 0.0f;
	for (int i = 0; i < 20; i++) // Not long enough
		Run({ .Right = true });
	CHECK(m_Volume == 0.25f);
	for (int i = 0; i < 40; i++)
		Run({ .Right = true });
	CHECK(m_Volume == 1.0f);

	Run({ .Back = true });
	CHECK(m_Menu.IsBackPressed());
	Run({ .Back = true });
	CHECK_FALSE(m_Menu.IsBackPressed());
}

TEST_CASE_FIXTURE(MenuFixture, "UI menu: a page starts with buttons that are still held")
{
	Run({});
	Run({ .Down = true, .Accept = true });
	m_Clicks = 0;
	m_Menu.SetFocus(0);
	Run({ .Down = true, .Accept = true });
	Run({ .Down = true, .Accept = true });
	CHECK(m_Menu.GetFocus() == 0);
	CHECK(m_Clicks == 0);
}

TEST_CASE_FIXTURE(MenuFixture, "UI menu: the key that opens it does not close it")
{
	Run({});
	// The menu was invisible for a while, and now Escape opens it. The key is still down.
	m_Menu.SetFocus(0);
	Run({ .Back = true });
	CHECK_FALSE(m_Menu.IsBackPressed());
	Run({ .Back = true });
	CHECK_FALSE(m_Menu.IsBackPressed());
	Run({});
	Run({ .Back = true });
	CHECK(m_Menu.IsBackPressed());
}

TEST_CASE_FIXTURE(MenuFixture, "UI menu: the mouse chooses, clicks and drags")
{
	Run({});
	const auto click = [&](const glm::vec2& place)
	{
		Run({ .Mouse = place });
		Run({ .Mouse = place, .MouseButton = true });
		Run({ .Mouse = place });
	};
	click(GetPlace(0, 0.5f));
	CHECK(m_Clicks == 1);
	click(GetPlace(1, 0.5f));
	CHECK(m_IsOn);
	CHECK(m_Menu.GetFocus() == 1);
	click(GetPlace(2, 0.9f));
	CHECK(m_Quality == 2);
	click(GetPlace(2, 0.1f));
	CHECK(m_Quality == 1);
	CHECK(m_Changes == 3);

	// A slider follows the mouse until the button is released, even outside of its row.
	Run({ .Mouse = GetPlace(3, 0.45f) });
	Run({ .Mouse = GetPlace(3, 0.45f), .MouseButton = true });
	CHECK(m_Volume == 0.0f);
	Run({ .Mouse = GetPlace(1, 0.95f), .MouseButton = true });
	CHECK(m_Volume == 1.0f);
	CHECK(m_Menu.GetFocus() == 3);
	CHECK(m_IsOn);
	Run({ .Mouse = GetPlace(1, 0.95f) });
	Run({ .Mouse = GetPlace(1, 0.5f) });
	CHECK(m_Volume == 1.0f);

	// A mouse that lies still does not take the focus away from the keyboard.
	CHECK(m_Menu.GetFocus() == 1);
	Press({ .Down = true, .Mouse = GetPlace(1, 0.5f) });
	CHECK(m_Menu.GetFocus() == 2);
	click({ 5.0f, 5.0f });
	CHECK(m_Clicks == 1);
}

TEST_CASE_FIXTURE(MenuFixture, "UI menu: centered buttons tell where their text is")
{
	Run({});
	CHECK_FALSE(m_FocusText); // The text of other buttons starts at the left.
	m_Menu.Style.IsCentered = true;
	Run({});
	REQUIRE(m_FocusText);
	CHECK(m_FocusText->GetCenter().x == doctest::Approx(400.0f));
	CHECK(m_FocusText->Size.x == doctest::Approx(m_Canvas.MeasureText("Play", m_Menu.Style.TextSize)));
	Press({ .Down = true });
	Run({});
	CHECK_FALSE(m_FocusText); // The switch below has no text in the middle.
	Press({ .Accept = true });
	CHECK(m_IsOn);
}

TEST_CASE_FIXTURE(UiFixture, "UI: one picture of a sheet")
{
	Image image(2, 1, 4);
	std::ranges::copy(std::array<uint8_t, 8>{ 255, 0, 0, 255, 0, 255, 0, 255 }, image.GetPixels().begin());
	Sprite sprite(m_Device->CreateTexture(image, true, "Sheet"), Filter::Nearest);
	sprite.TopLeft = { 0.5f, 0.0f };
	const Image result = Draw([&] { m_Canvas.DrawSprite(sprite, { { 0.0f, 0.0f }, m_Canvas.GetSize() * 0.5f }); });
	CHECK(GetPixel(result, 0.1f, 0.25f) == glm::ivec3(0, 255, 0));
	CHECK(GetPixel(result, 0.4f, 0.25f) == glm::ivec3(0, 255, 0));
	CHECK(GetPixel(result, 0.75f, 0.75f) == glm::ivec3(0, 0, 0));
}
