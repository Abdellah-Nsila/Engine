// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "GameSettings.h"

namespace Wickling
{

	// The fonts of the game. Null while they are loading: the canvas then uses the one of the engine.
	[[nodiscard]] Engine::Ref<Engine::Font> GetTitleFont();
	[[nodiscard]] Engine::Ref<Engine::Font> GetTextFont();

	// A picture in the middle of a place, as high as wanted
	void DrawPicture(
		Engine::UiCanvas& canvas, std::string_view name, const glm::vec2& center, float height,
		const Engine::SpriteStyle& style = {}, const glm::ivec2& grid = { 1, 1 }, int picture = 0);

	// Life and wax in the corner, the names of rooms, and what was found
	class Hud
	{
		public:
			void Handle(const WorldEvent& event, const World& world);
			void Update(const World& world, float time);
			void Draw(Engine::UiCanvas& canvas, const World& world, const GameSettings& settings) const;

		private:
			void DrawLife(Engine::UiCanvas& canvas, const World& world) const;
			void DrawRoomName(Engine::UiCanvas& canvas) const;
			void DrawFound(Engine::UiCanvas& canvas, const World& world, const GameSettings& settings) const;
			void DrawPrompt(Engine::UiCanvas& canvas, const World& world, const GameSettings& settings) const;

			std::string m_RoomName;
			float m_RoomTime = 100.0f; // Since it appeared
			float m_FoundTime = 100.0f;
			float m_HurtTime = 100.0f;
			float m_HealTime = 100.0f;
			float m_Wax = 0.0f; // Follows the real one slowly
			float m_PromptStrength = 0.0f;
			char m_Prompt = 0;
			float m_Time = 0.0f;
	};

}
