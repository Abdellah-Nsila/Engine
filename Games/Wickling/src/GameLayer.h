// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Session.h"

namespace Wickling
{

	// Buttons that somebody holds for some seconds, for tests and pictures: "right+jump:0.5,strike:0.1"
	struct ScriptStep
	{
			HeroControls Controls;
			float Seconds = 0.0f;
	};
	[[nodiscard]] std::vector<ScriptStep> ReadScript(std::string_view text);

	// The whole game: the menus, and the world behind them.
	class GameLayer : public Engine::Layer
	{
		public:
			struct Start
			{
					std::filesystem::path Folder = {}; // For settings and saved games. Empty saves nothing.
					// Goes straight into a room, for tests and pictures
					std::string Room = {};
					std::optional<glm::vec2> Place = {}; // The feet of the hero
					bool HasEverything = false; // The wind, and all wax
					bool IsQueenDead = false;
					std::vector<ScriptStep> Script = {};
					std::string Page = {}; // Or into this menu
					float SecondsToSkip = 0.0f; // Plays this long before the first image.
			};

			explicit GameLayer(Start start);

			void OnAttach() override;
			void OnFixedUpdate(Engine::Timestep step) override;
			void OnUpdate(Engine::Timestep timestep) override;

			enum class Page : uint8_t
			{
				None, // Somebody plays.
				Title,
				Games, // The four saved ones
				Clear, // Asks before it deletes one
				Options,
				Game,
				Sound,
				Video,
				Keyboard,
				Gamepad,
				Credits,
				Pause,
				Ending
			};
			[[nodiscard]] Page GetPage() const { return m_Page; }
			[[nodiscard]] const GameSettings& GetSettings() const { return m_Settings; }
			[[nodiscard]] const SaveGames& GetGames() const { return m_Games; }
			// Null while the pictures are loading
			[[nodiscard]] Session* GetSession() const { return m_Session.get(); }

		private:
			void Play(int slot);
			void ShowTitle();
			void OpenPage(Page page, int focus = 0);
			void Save();
			void StartDirectly();
			[[nodiscard]] bool IsPaused() const;
			[[nodiscard]] HeroControls GetControls(float time);

			void DrawLoading();
			void DrawMenu(Engine::Timestep timestep);
			void DrawPointers();
			void DrawTitle();
			void DrawGames();
			void DrawClear();
			void DrawOptions();
			void DrawGame();
			void DrawSound();
			void DrawVideo();
			void DrawKeyboard();
			void DrawGamepad();
			void DrawCredits();
			void DrawPause();
			void DrawEnding();
			void DrawHeading(std::string_view title);
			void SetRowStyle(float height);
			// Back to the page before. True if somebody wants that.
			bool DrawBack(Page page, int focus);

			Start m_Start;
			GameSettings m_Settings;
			GameSettings m_SavedSettings;
			SaveGames m_Games;
			int m_Slot = -1; // Nobody plays, or it is not saved.
			Engine::Scope<Session> m_Session;
			std::optional<int> m_NextSlot; // Starts with the next frame
			bool m_WantsTitle = false;
			Engine::UiCanvas m_Canvas;
			Engine::UiMenu m_Menu;
			Page m_Page = Page::Title;
			Page m_PageBefore = Page::Title; // Of the options
			float m_PageTime = 0.0f;
			bool m_IsClearing = false; // The next chosen game will be deleted.
			int m_SlotToClear = 0;
			std::optional<Action> m_ActionToBind; // Waits for a key
			bool m_WaitsForRelease = false; // The button that closed a menu must not make the hero jump.
			size_t m_ScriptStep = 0;
			float m_ScriptTime = 0.0f;
	};

}
