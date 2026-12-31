// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Session.h"

#include <optional>

namespace CarBall
{

	// The whole game: the menus, and the match that is played or shown behind them.
	class GameLayer : public Engine::Layer
	{
		public:
			struct Start
			{
					std::filesystem::path SettingsPath = {}; // Empty saves nothing.
					// Goes straight into a match, for tests and pictures
					std::optional<MatchOptions> Match = {};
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
				Main,
				Setup,
				Settings,
				Controls,
				Pause,
				Results
			};
			[[nodiscard]] Page GetPage() const { return m_Page; }
			[[nodiscard]] const GameSettings& GetSettings() const { return m_Settings; }
			// Null while the models are loading
			[[nodiscard]] Session* GetSession() const { return m_Session.get(); }

		private:
			void StartMatch(const MatchOptions& options);
			void ShowMenu();
			void OpenPage(Page page);
			void UpdatePlaying();
			[[nodiscard]] bool IsPaused() const;

			void DrawLoading();
			void DrawMenu(Engine::Timestep timestep);
			void DrawMain();
			void DrawSetup();
			void DrawSettings();
			void DrawControls();
			void DrawPause();
			void DrawResults();
			void DrawTitle(std::string_view title);

			Start m_Start;
			GameSettings m_Settings;
			GameSettings m_SavedSettings;
			Engine::Scope<Session> m_Session;
			std::optional<MatchOptions> m_NextMatch; // Starts with the next frame
			Engine::UiCanvas m_Canvas;
			Engine::UiMenu m_Menu;
			Page m_Page = Page::Main;
			Page m_PageBefore = Page::Main; // Of the settings and the controls
			int m_PlayerCount = 1;
			bool m_IsTogether = false;
			float m_TimeSinceEnd = 0.0f;
			uint64_t m_Seed = 1;
			Engine::PlayingSound m_Music;
	};

}
