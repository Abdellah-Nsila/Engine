// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Hud.h"
#include "WorldView.h"

#include <glm/common.hpp>

#include <cmath>

using namespace Engine;

namespace Wickling
{

	Ref<Font> GetTitleFont()
	{
		return AssetManager::Get<Font>(AssetManager::GetHandle("wickling/fonts/Cinzel.ttf"));
	}

	Ref<Font> GetTextFont()
	{
		return AssetManager::Get<Font>(AssetManager::GetHandle("wickling/fonts/EBGaramond.ttf"));
	}

	void DrawPicture(
		UiCanvas& canvas, std::string_view name, const glm::vec2& center, float height, const SpriteStyle& style,
		const glm::ivec2& grid, int picture)
	{
		const Ref<Texture> image = AssetManager::Get<Texture>(WorldView::GetPicture(name));
		if (!image)
			return;
		const glm::vec2 cell(1.0f / static_cast<float>(grid.x), 1.0f / static_cast<float>(grid.y));
		Sprite sprite(image);
		sprite.TopLeft = glm::vec2(picture % grid.x, picture / grid.x) * cell;
		sprite.BottomRight = sprite.TopLeft + cell;
		const glm::vec2 size(height * sprite.GetAspectRatio(), height);
		canvas.DrawSprite(sprite, { center - size * 0.5f, size }, style);
	}

	void Hud::Handle(const WorldEvent& event, const World& world)
	{
		using Kind = WorldEvent::Kind;
		switch (event.Type)
		{
			case Kind::RoomEntered:
				if (event.Strength > 0.0f)
				{
					m_RoomName = world.GetRoom().GetTitle();
					m_RoomTime = 0.0f;
				}
				break;
			case Kind::WindFound: m_FoundTime = 0.0f; break;
			case Kind::Hurt: m_HurtTime = 0.0f; break;
			case Kind::Heal:
			case Kind::Rest: m_HealTime = 0.0f; break;
			default: break;
		}
	}

	void Hud::Update(const World& world, float time)
	{
		m_Time += time;
		m_RoomTime += time;
		m_FoundTime += time;
		m_HurtTime += time;
		m_HealTime += time;
		m_Wax = glm::mix(m_Wax, world.GetHero().Wax, 1.0f - std::exp(-9.0f * time));
		const char usable = world.GetUsable();
		if (usable != 0)
			m_Prompt = usable;
		m_PromptStrength = glm::mix(m_PromptStrength, usable != 0 ? 1.0f : 0.0f, 1.0f - std::exp(-8.0f * time));
	}

	void Hud::Draw(UiCanvas& canvas, const World& world, const GameSettings& settings) const
	{
		canvas.SetFont(GetTextFont());
		if (world.GetState() != World::State::Finished)
		{
			DrawLife(canvas, world);
			DrawPrompt(canvas, world, settings);
		}
		DrawRoomName(canvas);
		DrawFound(canvas, world, settings);
		if (settings.ShowsTime)
		{
			const int seconds = static_cast<int>(world.GetProgress().Seconds);
			canvas.DrawText(
				std::format("{}:{:02}", seconds / 60, seconds % 60), { canvas.GetWidth() - 50.0f, 50.0f },
				{ .Color = glm::vec4(1.0f, 1.0f, 1.0f, 0.8f),
				  .Size = 34.0f,
				  .Alignment = TextAlignment::Right,
				  .Shadow = Color::Black });
		}
	}

	void Hud::DrawLife(UiCanvas& canvas, const World& world) const
	{
		const HeroComponent& hero = world.GetHero();
		const glm::vec2 vessel(118.0f, 122.0f);
		const bool isFull = hero.Wax >= HeroComponent::HealCost;
		if (isFull)
			DrawPicture(
				canvas, "Glow", vessel, 280.0f,
				{ .Color = Color::Hex(0xFFD9A0, 0.22f + 0.05f * std::sin(m_Time * 3.0f)), .IsAdditive = true });
		DrawPicture(
			canvas, "Vessel", vessel, 184.0f, {}, { 4, 4 },
			static_cast<int>(std::lround(std::clamp(m_Wax, 0.0f, 1.0f) * 15.0f)));
		for (int i = 0; i < HeroComponent::MaxLife; i++)
		{
			const bool isLit = i < hero.Life;
			glm::vec2 place(238.0f + static_cast<float>(i) * 62.0f, 92.0f);
			float height = 84.0f;
			if (isLit)
				height += 2.5f * std::sin(m_Time * 6.0f + static_cast<float>(i) * 1.7f);
			// The one that was just lost or won is larger for a moment.
			if ((i == hero.Life && m_HurtTime < 0.3f) || (i == hero.Life - 1 && m_HealTime < 0.3f))
				height += 34.0f * (1.0f - std::min(m_HurtTime, m_HealTime) / 0.3f);
			// The last flame is afraid.
			if (hero.Life == 1 && i == 0)
				place.x += 2.0f * std::sin(m_Time * 40.0f);
			DrawPicture(canvas, "Life", place, height, {}, { 2, 1 }, isLit ? 0 : 1);
		}
	}

	void Hud::DrawRoomName(UiCanvas& canvas) const
	{
		static constexpr float duration = 4.2f;
		if (m_RoomTime > duration || m_RoomName.empty())
			return;
		const float strength =
			glm::smoothstep(0.5f, 1.4f, m_RoomTime) * (1.0f - glm::smoothstep(duration - 1.0f, duration, m_RoomTime));
		const glm::vec4 color(1.0f, 1.0f, 1.0f, strength);
		const glm::vec2 place(canvas.GetWidth() * 0.5f, 330.0f);
		DrawPicture(canvas, "Glow", place, 420.0f, { .Color = glm::vec4(0.0f, 0.0f, 0.0f, strength * 0.6f) });
		canvas.SetFont(GetTitleFont());
		canvas.DrawText(
			m_RoomName, place,
			{ .Color = color,
			  .Size = 74.0f,
			  .Alignment = TextAlignment::Center,
			  .Shadow = glm::vec4(0.0f, 0.0f, 0.0f, strength) });
		canvas.SetFont(GetTextFont());
		DrawPicture(canvas, "Ornament", place + glm::vec2(0.0f, 86.0f), 84.0f, { .Color = color });
	}

	void Hud::DrawFound(UiCanvas& canvas, const World& world, const GameSettings& settings) const
	{
		static constexpr float duration = 3.6f;
		if (m_FoundTime > duration || world.GetState() == World::State::Dying)
			return;
		const float strength =
			glm::smoothstep(0.1f, 0.6f, m_FoundTime) * (1.0f - glm::smoothstep(duration - 0.5f, duration, m_FoundTime));
		const glm::vec4 color(1.0f, 1.0f, 1.0f, strength);
		canvas.DrawRectangle(
			{ { 0.0f, 0.0f }, canvas.GetSize() }, { .Color = glm::vec4(0.0f, 0.0f, 0.0f, strength * 0.72f) });
		const float middle = canvas.GetWidth() * 0.5f;
		DrawPicture(
			canvas, "Glow", { middle, 330.0f }, 520.0f,
			{ .Color = Color::Hex(0x7FD8FF, strength * 0.35f), .IsAdditive = true });
		DrawPicture(canvas, "Wind", { middle, 330.0f }, 230.0f, { .Color = color });
		canvas.SetFont(GetTitleFont());
		canvas.DrawText(
			"Bottled Wind", { middle, 560.0f }, { .Color = color, .Size = 82.0f, .Alignment = TextAlignment::Center });
		canvas.SetFont(GetTextFont());
		DrawPicture(canvas, "Ornament", { middle, 640.0f }, 84.0f, { .Color = color });
		canvas.DrawText(
			std::format(
				"Press {} to dash, on the ground and once in the air", GetKeyName(settings.Bindings.Get(Action::Dash))),
			{ middle, 730.0f }, { .Color = color, .Size = 42.0f, .Alignment = TextAlignment::Center });
	}

	void Hud::DrawPrompt(UiCanvas& canvas, const World& world, const GameSettings& settings) const
	{
		if (m_PromptStrength < 0.02f)
			return;
		const std::string_view text = m_Prompt == 'B'										  ? "Light the beacon"
									  : world.GetProgress().Room == world.GetRoom().GetName() ? "Rest"
																							  : "Light and rest";
		const glm::vec4 color(1.0f, 1.0f, 1.0f, m_PromptStrength);
		const glm::vec2 place(canvas.GetWidth() * 0.5f, canvas.GetHeight() - 170.0f);
		DrawPicture(canvas, "Glow", place, 330.0f, { .Color = glm::vec4(0.0f, 0.0f, 0.0f, m_PromptStrength * 0.7f) });
		canvas.DrawText(
			std::format("[{}]   {}", GetKeyName(settings.Bindings.Get(Action::Up)), text), place,
			{ .Color = color,
			  .Size = 46.0f,
			  .Alignment = TextAlignment::Center,
			  .Shadow = glm::vec4(0.0f, 0.0f, 0.0f, m_PromptStrength) });
	}

}
