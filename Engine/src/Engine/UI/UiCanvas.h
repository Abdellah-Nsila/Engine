// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/Renderer/Renderer2D.h"

#include <string_view>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	class Font;
	class Texture;

	// A rectangle on the screen. X goes to the right and Y goes down from the top left corner.
	struct UiRect
	{
			glm::vec2 Position = { 0.0f, 0.0f }; // The top left corner
			glm::vec2 Size = { 0.0f, 0.0f };

			[[nodiscard]] glm::vec2 GetCenter() const { return Position + Size * 0.5f; }
			[[nodiscard]] glm::vec2 GetEnd() const { return Position + Size; }
			[[nodiscard]] bool Contains(const glm::vec2& point) const;
			bool operator==(const UiRect&) const = default;
	};

	struct UiTextStyle
	{
			glm::vec4 Color = Color::White;
			float Size = 32.0f;
			TextAlignment Alignment = TextAlignment::Left;
			float Weight = 0.0f; // Bolder letters, up to 0.05
			glm::vec4 Shadow = Color::Transparent; // A soft copy behind the text, readable on every background
	};

	// Draws the score, the bars and the menus of a game on top of the scene. All sizes are for a
	// window that is 1080 high, so the UI looks the same in every window:
	//
	//   canvas.Begin();
	//   canvas.DrawText("3 : 1", { canvas.GetWidth() * 0.5f, 60.0f },
	//                   { .Size = 56.0f, .Alignment = TextAlignment::Center });
	//   canvas.End();
	class UiCanvas
	{
		public:
			static constexpr float ScreenHeight = 1080.0f;

			// Null draws to the window.
			void Begin(const Framebuffer* target = nullptr);
			void End();

			// What follows belongs to a part of the screen, for example to one player of a split screen. The
			// numbers go from 0 to 1. A scale below 1 makes everything smaller, so more fits in.
			void SetPart(const glm::vec2& start, const glm::vec2& end, float scale = 1.0f);

			// Of the current part
			[[nodiscard]] float GetWidth() const { return m_Size.x; }
			[[nodiscard]] float GetHeight() const { return m_Size.y; }
			[[nodiscard]] const glm::vec2& GetSize() const { return m_Size; }
			// Converts a position in the window, such as the mouse, to the current part.
			[[nodiscard]] glm::vec2 FromWindow(const glm::vec2& position, const glm::vec2& windowSize) const;

			void DrawRectangle(const UiRect& rect, const ShapeStyle& style = {}, float rotation = 0.0f);
			void DrawCircle(const glm::vec2& center, float radius, const ShapeStyle& style = {});
			void DrawLine(
				const glm::vec2& from, const glm::vec2& to, float width, const glm::vec4& color = Color::White);
			// A part of a ring, for gauges. Angles are in radians, clockwise from the top.
			void DrawArc(
				const glm::vec2& center, float radius, float width, float start, float end,
				const glm::vec4& color = Color::White);
			void DrawImage(const Ref<Texture>& image, const UiRect& rect, const SpriteStyle& style = {});
			// The same for a part of an image, such as one picture of a sheet
			void DrawSprite(const Sprite& sprite, const UiRect& rect, const SpriteStyle& style = {});
			// The position is the left end, the middle or the right end of the text, at half the height
			// of its capital letters. So a text sits in the middle of a button without any math.
			void DrawText(std::string_view text, const glm::vec2& position, const UiTextStyle& style = {});
			[[nodiscard]] float MeasureText(std::string_view text, float size) const;

			// Null is the font of the engine.
			void SetFont(Ref<Font> font) { m_Font = std::move(font); }

		private:
			// From the current part to the camera of the renderer, where Y goes up
			[[nodiscard]] glm::vec2 ToWorld(const glm::vec2& position) const;
			[[nodiscard]] const Font& GetFont() const;

			Scope<Renderer2D> m_Renderer; // Created when it is needed
			Ref<Font> m_Font;
			glm::vec2 m_ScreenSize = { 1920.0f, ScreenHeight };
			glm::vec2 m_Origin = { 0.0f, 0.0f }; // Of the part, on the screen
			glm::vec2 m_Size = { 1920.0f, ScreenHeight };
			float m_Scale = 1.0f;
	};

}
