// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "GameLayer.h"

#include <chrono>

using namespace Engine;

namespace CarBall
{

	static constexpr std::array<std::string_view, 3> Skills = { "Beginner", "Good", "Expert" };
	static constexpr float MenuX = 110.0f;
	static constexpr float MenuWidth = 620.0f;

	GameLayer::GameLayer(Start start) : Layer("CarBall"), m_Start(std::move(start)) {}

	void GameLayer::OnAttach()
	{
		m_Settings = m_SavedSettings = GameSettings::Load(m_Start.SettingsPath);
		m_Settings.Apply();
		(void)AssetManager::Get<Scene>(AssetManager::GetHandle("carball/Stadium.glb"));
		(void)AssetManager::Get<Scene>(AssetManager::GetHandle("carball/Car.glb"));
		MatchSounds::Preload();
		// Tests always see the same match.
		if (!Application::Get().GetWindow().IsHeadless())
			m_Seed = static_cast<uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
	}

	void GameLayer::StartMatch(const MatchOptions& options)
	{
		m_Session.reset(); // Two stadiums at the same time would only need memory.
		m_Session = CreateScope<Session>(options);
		m_Music.Stop(1.0f);
		m_Music = {};
		Audio::SetPaused(SoundGroup::Effects, false);
		m_TimeSinceEnd = 0.0f;
		OpenPage(Page::None);
	}

	void GameLayer::ShowMenu()
	{
		m_Session.reset();
		m_Session = CreateScope<Session>(
			MatchOptions{ .TeamSize = 2, .HumanCount = 0, .Skill = 2, .Seconds = 600.0f, .Seed = m_Seed++ });
		Audio::SetPaused(SoundGroup::Effects, false);
		if (!m_Music.IsPlaying())
			m_Music = Audio::Play(
				"carball/sounds/Music.ogg",
				{ .Volume = 0.6f, .IsLooping = true, .FadeIn = 1.0f, .Group = SoundGroup::Music });
		OpenPage(Page::Main);
	}

	void GameLayer::OpenPage(Page page)
	{
		m_Page = page;
		m_Menu.SetFocus(0);
		Input::SetCursorMode(page == Page::None ? CursorMode::Hidden : CursorMode::Normal);
	}

	bool GameLayer::IsPaused() const
	{
		return m_Session && m_Session->GetMatch().GetOptions().HumanCount > 0 && m_Page != Page::None &&
			   m_Page != Page::Results;
	}

	void GameLayer::OnFixedUpdate(Timestep step)
	{
		if (m_Session && !IsPaused())
			m_Session->FixedUpdate(step);
	}

	void GameLayer::OnUpdate(Timestep timestep)
	{
		if (!m_Session && AssetManager::IsLoading())
		{
			DrawLoading();
			return;
		}
		if (!m_Session)
		{
			if (m_Start.Match)
				StartMatch(*m_Start.Match);
			else
				ShowMenu();
			if (m_Start.Page == "setup")
				OpenPage(Page::Setup);
			else if (m_Start.Page == "settings")
				OpenPage(Page::Settings);
			else if (m_Start.Page == "controls")
				OpenPage(Page::Controls);
			for (float time = 0.0f; time < m_Start.SecondsToSkip; time += 1.0f / 60.0f)
			{
				m_Session->FixedUpdate(1.0f / 120.0f);
				m_Session->FixedUpdate(1.0f / 120.0f);
				m_Session->Update(1.0f / 60.0f, m_Settings);
			}
		}
		if (m_NextMatch)
		{
			StartMatch(*m_NextMatch);
			m_NextMatch.reset();
		}

		// F11 changes the window without asking the game.
		m_Settings.IsFullscreen = Application::Get().GetWindow().IsFullscreen();
		if (m_Page == Page::None)
			UpdatePlaying();
		if (m_Page == Page::Results || !IsPaused())
			m_Session->Update(timestep, m_Settings);
		m_Session->Render(m_Canvas, m_Settings);
		if (m_Page != Page::None)
			DrawMenu(timestep);
	}

	void GameLayer::UpdatePlaying()
	{
		const Match& match = m_Session->GetMatch();
		if (match.GetPhase() == Phase::Finished)
		{
			m_TimeSinceEnd = match.GetPhaseTime();
			if (m_TimeSinceEnd > 2.5f)
				OpenPage(Page::Results);
		}
		else if (PlayerInput::IsPausePressed(Application::Get().GetInputState()))
		{
			OpenPage(Page::Pause);
			Audio::SetPaused(SoundGroup::Effects, true);
		}
	}

	// ---- Pages ----------------------------------------------------------------------------------

	void GameLayer::DrawLoading()
	{
		m_Canvas.Begin();
		m_Canvas.DrawRectangle({ { 0.0f, 0.0f }, m_Canvas.GetSize() }, { .Color = Color::Hex(0x0B111C) });
		m_Canvas.DrawText(
			"Loading...", m_Canvas.GetSize() * 0.5f, { .Size = 48.0f, .Alignment = TextAlignment::Center });
		m_Canvas.End();
	}

	void GameLayer::DrawTitle(std::string_view title)
	{
		m_Canvas.DrawText(title, { MenuX, 190.0f }, { .Size = 76.0f, .Weight = 0.03f, .Shadow = Color::Black });
	}

	void GameLayer::DrawMenu(Timestep timestep)
	{
		m_Canvas.Begin();
		// Dark behind the menu, and the match stays visible beside it.
		if (m_Page != Page::Results)
			m_Canvas.DrawRectangle(
				{ { 0.0f, 0.0f }, { MenuX * 2.0f + MenuWidth, m_Canvas.GetHeight() } },
				{ .Color = Color::Hex(0x070B14, 0.78f) });
		const float y = m_Page == Page::Main	  ? 430.0f
						: m_Page == Page::Results ? m_Canvas.GetHeight() - 250.0f
												  : 290.0f;
		const float x = m_Page == Page::Results ? (m_Canvas.GetWidth() - MenuWidth) * 0.5f : MenuX;
		m_Menu.Begin(m_Canvas, UiInput::Read(m_Canvas), { x, y }, MenuWidth, timestep);
		switch (m_Page)
		{
			case Page::Main: DrawMain(); break;
			case Page::Setup: DrawSetup(); break;
			case Page::Settings: DrawSettings(); break;
			case Page::Controls: DrawControls(); break;
			case Page::Pause: DrawPause(); break;
			case Page::Results: DrawResults(); break;
			case Page::None: break;
		}
		m_Menu.End();
		m_Canvas.End();

		if (m_Menu.HasChosen())
			Audio::Play("carball/sounds/MenuChoose.wav", { .Group = SoundGroup::Menu });
		else if (m_Menu.HasMoved())
			Audio::Play("carball/sounds/MenuMove.wav", { .Group = SoundGroup::Menu });
		if (!(m_Settings == m_SavedSettings))
		{
			m_Settings.Apply();
			m_Settings.Save(m_Start.SettingsPath);
			m_SavedSettings = m_Settings;
		}
	}

	void GameLayer::DrawMain()
	{
		m_Canvas.DrawText("CAR", { MenuX, 230.0f }, { .Size = 138.0f, .Weight = 0.035f, .Shadow = Color::Black });
		const float width = m_Canvas.MeasureText("CAR", 138.0f);
		m_Canvas.DrawText(
			"BALL", { MenuX + width + 8.0f, 230.0f },
			{ .Color = GetTeamColor(Team::Orange), .Size = 138.0f, .Weight = 0.035f, .Shadow = Color::Black });
		m_Canvas.DrawRectangle({ { MenuX, 322.0f }, { 270.0f, 8.0f } }, { .Color = GetTeamColor(Team::Blue) });
		m_Canvas.DrawRectangle(
			{ { MenuX + 280.0f, 322.0f }, { 270.0f, 8.0f } }, { .Color = GetTeamColor(Team::Orange) });

		if (m_Menu.Button("Play"))
		{
			m_PlayerCount = 1;
			OpenPage(Page::Setup);
		}
		if (m_Menu.Button("Two players"))
		{
			m_PlayerCount = 2;
			OpenPage(Page::Setup);
		}
		if (m_Menu.Button("Practice"))
			m_NextMatch = MatchOptions{ .IsPractice = true, .Seed = m_Seed++ };
		if (m_Menu.Button("Settings"))
		{
			m_PageBefore = Page::Main;
			OpenPage(Page::Settings);
		}
		if (m_Menu.Button("Controls"))
		{
			m_PageBefore = Page::Main;
			OpenPage(Page::Controls);
		}
		if (m_Menu.Button("Quit"))
			Application::Get().Close();
	}

	void GameLayer::DrawSetup()
	{
		DrawTitle(m_PlayerCount == 2 ? "Two players" : "Play");
		static constexpr std::array<std::string_view, 3> sizes = { "1 against 1", "2 against 2", "3 against 3" };
		static constexpr std::array<std::string_view, 2> sides = { "Against each other", "Together" };
		static constexpr std::array<std::string_view, 4> lengths = { "2 minutes", "3 minutes", "5 minutes",
																	 "10 minutes" };
		static constexpr std::array<int, 4> minutes = { 2, 3, 5, 10 };

		int size = m_Settings.TeamSize - 1;
		if (m_Menu.Choice("Teams", size, sizes))
			m_Settings.TeamSize = size + 1;
		if (m_PlayerCount == 2)
		{
			int side = m_IsTogether ? 1 : 0;
			if (m_Menu.Choice("Players", side, sides))
				m_IsTogether = side == 1;
		}
		m_Menu.Choice("Bots", m_Settings.Skill, Skills);
		int length = 2;
		for (int i = 0; i < 4; i++)
			if (minutes[static_cast<size_t>(i)] == m_Settings.Minutes)
				length = i;
		if (m_Menu.Choice("Time", length, lengths))
			m_Settings.Minutes = minutes[static_cast<size_t>(length)];
		if (m_Menu.Button("Start"))
			m_NextMatch = MatchOptions{
				// Two people cannot be together in a team of one.
				.TeamSize = m_IsTogether && m_PlayerCount == 2 ? std::max(m_Settings.TeamSize, 2) : m_Settings.TeamSize,
				.HumanCount = m_PlayerCount,
				.AreHumansTogether = m_IsTogether && m_PlayerCount == 2,
				.Skill = m_Settings.Skill,
				.Seconds = static_cast<float>(m_Settings.Minutes) * 60.0f,
				.Seed = m_Seed++
			};
		if (m_Menu.Button("Back") || m_Menu.IsBackPressed())
			OpenPage(Page::Main);
	}

	void GameLayer::DrawSettings()
	{
		DrawTitle("Settings");
		m_Menu.Style.ItemHeight = 54.0f;
		static constexpr std::array<std::string_view, 3> qualities = { "Low", "Medium", "High" };
		m_Menu.Choice("Graphics", m_Settings.Quality, qualities);
		m_Menu.Toggle("Fullscreen", m_Settings.IsFullscreen);
		m_Menu.Slider("Volume", m_Settings.Volume, {});
		m_Menu.Slider("Effects", m_Settings.EffectsVolume, {});
		m_Menu.Slider("Music", m_Settings.MusicVolume, {});
		m_Menu.Slider(
			"Field of view", m_Settings.FieldOfView,
			{ .Min = 70.0f, .Max = 120.0f, .Step = 5.0f, .Factor = 1.0f, .Unit = "°" });
		m_Menu.Slider(
			"Camera distance", m_Settings.CameraDistance,
			{ .Min = 1.8f, .Max = 4.5f, .Step = 0.1f, .Factor = 100.0f, .Unit = " cm" });
		m_Menu.Slider(
			"Camera height", m_Settings.CameraHeight,
			{ .Min = 0.4f, .Max = 2.0f, .Step = 0.1f, .Factor = 100.0f, .Unit = " cm" });
		m_Menu.Toggle("Camera shake", m_Settings.HasCameraShake);
		const bool isDone = m_Menu.Button("Back") || m_Menu.IsBackPressed();
		m_Menu.Style.ItemHeight = UiMenuStyle().ItemHeight;
		if (isDone)
			OpenPage(m_PageBefore);
	}

	void GameLayer::DrawControls()
	{
		DrawTitle("Controls");
		struct Row
		{
				std::string_view Action;
				std::string_view Keys;
				std::string_view Second;
				std::string_view Gamepad;
		};
		static constexpr std::array<Row, 9> rows = { {
			{ "Drive", "W A S D", "Arrows", "Triggers, stick" },
			{ "Jump, flip", "Space, right mouse", "Enter", "A" },
			{ "Boost", "Shift, left mouse", "Right Shift", "B" },
			{ "Drift, air roll", "Left Ctrl, X", "Right Ctrl", "X" },
			{ "Roll left, right", "Q  E", ",  .", "Bumpers" },
			{ "Ball camera", "C, middle mouse", "Backspace", "Y" },
			{ "Lower the nose", "W in the air", "Up", "Stick up" },
			{ "New ball", "R in practice", "", "D-pad up" },
			{ "Pause", "Esc", "", "Start" },
		} };
		if (m_Menu.Button("Back") || m_Menu.IsBackPressed())
		{
			OpenPage(m_PageBefore);
			return;
		}
		constexpr float rowHeight = 58.0f;
		const glm::vec2 start(MenuX, 430.0f);
		constexpr std::array<float, 4> columns = { 30.0f, 330.0f, 680.0f, 940.0f };
		constexpr std::array<std::string_view, 4> titles = { "", "Player 1", "Player 2", "Gamepad" };
		m_Canvas.DrawRectangle(
			{ start - glm::vec2(0.0f, 40.0f), { 1220.0f, rowHeight * 10.0f + 30.0f } },
			{ .Color = Color::Hex(0x0B111C, 0.92f), .CornerRadius = 14.0f });
		for (size_t i = 0; i < titles.size(); i++)
			m_Canvas.DrawText(
				titles[i], start + glm::vec2(columns[i], 0.0f), { .Color = Color::Hex(0x7FB2FF), .Size = 26.0f });
		for (size_t row = 0; row < rows.size(); row++)
		{
			const float y = rowHeight * (static_cast<float>(row) + 1.0f);
			const std::array<std::string_view, 4> texts = { rows[row].Action, rows[row].Keys, rows[row].Second,
															rows[row].Gamepad };
			for (size_t i = 0; i < texts.size(); i++)
				m_Canvas.DrawText(
					texts[i], start + glm::vec2(columns[i], y),
					{ .Color = i == 0 ? glm::vec4(1.0f, 1.0f, 1.0f, 0.7f) : Color::White, .Size = 28.0f });
		}
	}

	void GameLayer::DrawPause()
	{
		DrawTitle("Pause");
		const auto resume = [&]
		{
			OpenPage(Page::None);
			Audio::SetPaused(SoundGroup::Effects, false);
		};
		if (m_Menu.Button("Continue") || m_Menu.IsBackPressed())
			resume();
		if (m_Menu.Button("Restart"))
		{
			MatchOptions options = m_Session->GetMatch().GetOptions();
			options.Seed = m_Seed++;
			m_NextMatch = options;
		}
		if (m_Menu.Button("Settings"))
		{
			m_PageBefore = Page::Pause;
			OpenPage(Page::Settings);
		}
		if (m_Menu.Button("Controls"))
		{
			m_PageBefore = Page::Pause;
			OpenPage(Page::Controls);
		}
		if (m_Menu.Button("Main menu"))
			ShowMenu();
	}

	void GameLayer::DrawResults()
	{
		const Match& match = m_Session->GetMatch();
		const Team winner = match.GetScore(Team::Blue) > match.GetScore(Team::Orange) ? Team::Blue : Team::Orange;
		const float middle = m_Canvas.GetWidth() * 0.5f;
		m_Canvas.DrawText(
			winner == Team::Blue ? "Blue wins!" : "Orange wins!", { middle, 220.0f },
			{ .Color = GetTeamColor(winner),
			  .Size = 110.0f,
			  .Alignment = TextAlignment::Center,
			  .Weight = 0.03f,
			  .Shadow = Color::Black });
		Hud::DrawTable(m_Canvas, match, { middle, m_Canvas.GetHeight() * 0.5f });
		if (m_Menu.Button("Play again"))
		{
			MatchOptions options = match.GetOptions();
			options.Seed = m_Seed++;
			m_NextMatch = options;
		}
		if (m_Menu.Button("Main menu"))
			ShowMenu();
	}

}
