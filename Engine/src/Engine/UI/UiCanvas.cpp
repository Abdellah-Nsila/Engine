// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/UI/UiCanvas.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Window.h"
#include "Engine/RHI/Framebuffer.h"
#include "Engine/Renderer/Camera2D.h"
#include "Engine/Renderer/Font.h"
#include "Engine/Renderer/Renderer.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace Engine
{

	// The height of capital letters in the font of the engine, for a text size of 1
	static constexpr float CapitalHeight = 0.711f;

	bool UiRect::Contains(const glm::vec2& point) const
	{
		return point.x >= Position.x && point.y >= Position.y && point.x < GetEnd().x && point.y < GetEnd().y;
	}

	void UiCanvas::Begin(const Framebuffer* target)
	{
		glm::vec2 pixels(1.0f);
		if (target)
			pixels = { target->GetWidth(), target->GetHeight() };
		else
		{
			const Window& window = Application::Get().GetWindow();
			pixels = { window.GetFramebufferWidth(), window.GetFramebufferHeight() };
		}
		pixels = glm::max(pixels, glm::vec2(1.0f)); // A minimized window
		m_ScreenSize = { ScreenHeight * pixels.x / pixels.y, ScreenHeight };
		SetPart({ 0.0f, 0.0f }, { 1.0f, 1.0f });

		if (!m_Renderer)
			m_Renderer = CreateScope<Renderer2D>();
		const Camera2D camera = { .Position = m_ScreenSize * 0.5f, .Height = ScreenHeight };
		m_Renderer->Begin(camera, { .Target = target, .Name = "Game UI" });
	}

	void UiCanvas::End()
	{
		m_Renderer->End();
	}

	void UiCanvas::SetPart(const glm::vec2& start, const glm::vec2& end, float scale)
	{
		m_Scale = scale;
		m_Origin = start * m_ScreenSize;
		m_Size = (end - start) * m_ScreenSize / scale;
	}

	glm::vec2 UiCanvas::FromWindow(const glm::vec2& position, const glm::vec2& windowSize) const
	{
		return (position / glm::max(windowSize, glm::vec2(1.0f)) * m_ScreenSize - m_Origin) / m_Scale;
	}

	glm::vec2 UiCanvas::ToWorld(const glm::vec2& position) const
	{
		const glm::vec2 onScreen = m_Origin + position * m_Scale;
		return { onScreen.x, m_ScreenSize.y - onScreen.y };
	}

	const Font& UiCanvas::GetFont() const
	{
		return m_Font ? *m_Font : *Renderer::GetDefaultFont();
	}

	void UiCanvas::DrawRectangle(const UiRect& rect, const ShapeStyle& style, float rotation)
	{
		ShapeStyle scaled = style;
		scaled.CornerRadius *= m_Scale;
		scaled.Outline *= m_Scale;
		m_Renderer->DrawRectangle(
			{ .Position = ToWorld(rect.GetCenter()), .Size = rect.Size * m_Scale, .Rotation = -rotation }, scaled);
	}

	void UiCanvas::DrawCircle(const glm::vec2& center, float radius, const ShapeStyle& style)
	{
		ShapeStyle scaled = style;
		scaled.Outline *= m_Scale;
		m_Renderer->DrawCircle(ToWorld(center), radius * m_Scale, scaled);
	}

	void UiCanvas::DrawLine(const glm::vec2& from, const glm::vec2& to, float width, const glm::vec4& color)
	{
		m_Renderer->DrawLine(ToWorld(from), ToWorld(to), width * m_Scale, color);
	}

	void UiCanvas::DrawArc(
		const glm::vec2& center, float radius, float width, float start, float end, const glm::vec4& color)
	{
		if (end <= start)
			return;
		// Short enough to look round. Each piece is a little longer than it has to be, which hides the gaps.
		const float length = (end - start) * radius;
		const int count = std::max(static_cast<int>(std::ceil(length / 5.0f)), 1);
		const float step = (end - start) / static_cast<float>(count);
		for (int i = 0; i < count; i++)
		{
			const float angle = start + (static_cast<float>(i) + 0.5f) * step;
			const glm::vec2 middle = center + glm::vec2(std::sin(angle), -std::cos(angle)) * radius;
			const glm::vec2 size = { step * (radius + width * 0.5f) + 0.7f, width };
			DrawRectangle({ middle - size * 0.5f, size }, { .Color = color }, angle);
		}
	}

	void UiCanvas::DrawImage(const Ref<Texture>& image, const UiRect& rect, const SpriteStyle& style)
	{
		DrawSprite(Sprite(image), rect, style);
	}

	void UiCanvas::DrawSprite(const Sprite& sprite, const UiRect& rect, const SpriteStyle& style)
	{
		m_Renderer->DrawSprite({ .Position = ToWorld(rect.GetCenter()), .Size = rect.Size * m_Scale }, sprite, style);
	}

	void UiCanvas::DrawText(std::string_view text, const glm::vec2& position, const UiTextStyle& style)
	{
		const float size = style.Size * m_Scale;
		const glm::vec2 baseline = ToWorld(position) - glm::vec2(0.0f, CapitalHeight * 0.5f * size);
		TextStyle textStyle = {
			.Color = style.Shadow,
			.Size = size,
			.Alignment = style.Alignment,
			.Weight = style.Weight + 0.03f,
			.Softness = 0.1f,
		};
		if (style.Shadow.a > 0.0f)
			m_Renderer->DrawText(GetFont(), text, baseline - glm::vec2(0.0f, size * 0.04f), textStyle);
		textStyle.Color = style.Color;
		textStyle.Weight = style.Weight;
		textStyle.Softness = 0.0f;
		m_Renderer->DrawText(GetFont(), text, baseline, textStyle);
	}

	float UiCanvas::MeasureText(std::string_view text, float size) const
	{
		return GetFont().Measure(text).x * size;
	}

}
