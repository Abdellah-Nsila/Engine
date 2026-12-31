// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "GameLayer.h"

#include <glm/common.hpp>

#include <charconv>
#include <ranges>

using namespace Engine;

namespace Wickling
{

	static const glm::vec4 Pale = Color::Hex(0xE9E4D8);

	std::vector<ScriptStep> ReadScript(std::string_view text)
	{
		std::vector<ScriptStep> script;
		for (const auto part : std::views::split(text, ','))
		{
			const std::string_view step(part.begin(), part.end());
			const size_t colon = step.find(':');
			ScriptStep result;
			for (const auto word : std::views::split(step.substr(0, colon), '+'))
			{
				const std::string_view name(word.begin(), word.end());
				HeroControls& controls = result.Controls;
				if (name == "left" || name == "right")
					controls.Move = name == "left" ? -1.0f : 1.0f;
				else if (name == "up" || name == "down")
					controls.Look = name == "up" ? 1.0f : -1.0f;
				else if (name == "jump")
					controls.Jump = true;
				else if (name == "strike")
					controls.Strike = true;
				else if (name == "dash")
					controls.Dash = true;
				else if (name == "heal")
					controls.Heal = true;
				else if (name == "cast")
					controls.Cast = true;
				else if (name != "wait")
					ENGINE_ERROR("A script has no '{}'", name);
			}
			if (colon != std::string_view::npos)
				std::from_chars(step.data() + colon + 1, step.data() + step.size(), result.Seconds);
			script.push_back(result);
		}
		return script;
	}

	GameLayer::GameLayer(Start start) : Layer("Wickling"), m_Start(std::move(start)) {}

	void GameLayer::OnAttach()
	{
		m_Settings = m_SavedSettings = GameSettings::Load(m_Start.Folder);
		m_Settings.Apply();
		m_Games = SaveGames(m_Start.Folder);
		WorldView::Preload();
		WorldSounds::Preload();
		for (const std::string_view name : { "Ornament", "Pointer" })
			(void)AssetManager::Get<Texture>(WorldView::GetPicture(name));
		(void)GetTitleFont();
		(void)GetTextFont();
	}

	// ---- Playing --------------------------------------------------------------------------------

	void GameLayer::Play(int slot)
	{
		m_Slot = slot;
		m_Session.reset();
		m_Session = CreateScope<Session>(m_Games.Get(slot).value_or(Progress()), m_Settings);
		Audio::SetPaused(SoundGroup::Effects, false);
		OpenPage(Page::None);
	}

	void GameLayer::ShowTitle()
	{
		m_Slot = -1;
		m_Session.reset();
		m_Session = CreateScope<Session>(Progress{ .Room = "title" }, m_Settings);
		Audio::SetPaused(SoundGroup::Effects, false);
		OpenPage(Page::Title);
	}

	void GameLayer::StartDirectly()
	{
		Progress progress;
		progress.HasWind = m_Start.HasEverything;
		progress.IsQueenDead = m_Start.IsQueenDead;
		progress.Room = m_Start.Room;
		m_Session = CreateScope<Session>(progress, m_Settings);
		if (m_Start.Place)
			m_Session->GetWorld().PlaceHero(*m_Start.Place);
		if (m_Start.HasEverything)
			m_Session->GetWorld().GetHero().Wax = 1.0f;
		OpenPage(Page::None);
	}

	void GameLayer::Save()
	{
		if (m_Slot >= 0 && m_Session)
			m_Games.Set(m_Slot, m_Session->GetWorld().GetProgress());
	}

	void GameLayer::OpenPage(Page page, int focus)
	{
		m_Page = page;
		m_PageTime = 0.0f;
		m_Menu.SetFocus(focus);
		m_WaitsForRelease = page == Page::None;
		Input::SetCursorMode(page == Page::None ? CursorMode::Hidden : CursorMode::Normal);
	}

	bool GameLayer::IsPaused() const
	{
		return m_Page != Page::None && m_Page != Page::Ending && m_Session &&
			   m_Session->GetWorld().GetRoom().GetName() != "title";
	}

	HeroControls GameLayer::GetControls(float time)
	{
		if (m_Page != Page::None)
			return {};
		if (m_ScriptStep < m_Start.Script.size())
		{
			const ScriptStep& step = m_Start.Script[m_ScriptStep];
			m_ScriptTime += time;
			if (m_ScriptTime >= step.Seconds)
			{
				m_ScriptTime = 0.0f;
				m_ScriptStep++;
			}
			return step.Controls;
		}
		const HeroControls controls = ReadControls(Application::Get().GetInputState(), m_Settings.Bindings);
		m_WaitsForRelease =
			m_WaitsForRelease && (controls.Jump || controls.Strike || controls.Dash || controls.Heal || controls.Cast);
		return m_WaitsForRelease ? HeroControls{ .Move = controls.Move, .Look = controls.Look } : controls;
	}

	void GameLayer::OnFixedUpdate(Timestep step)
	{
		if (m_Session && !IsPaused())
			m_Session->FixedUpdate(step, GetControls(step));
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
			if (m_Start.Room.empty())
				ShowTitle();
			else
				StartDirectly();
			static constexpr std::array<std::pair<std::string_view, Page>, 9> pages = { { { "games", Page::Games },
																						  { "options", Page::Options },
																						  { "game", Page::Game },
																						  { "sound", Page::Sound },
																						  { "video", Page::Video },
																						  { "keyboard",
																							Page::Keyboard },
																						  { "gamepad", Page::Gamepad },
																						  { "credits", Page::Credits },
																						  { "pause", Page::Pause } } };
			for (const auto& [name, page] : pages)
				if (name == m_Start.Page)
					OpenPage(page);
			for (float time = 0.0f; time < m_Start.SecondsToSkip; time += 1.0f / 60.0f)
			{
				m_Session->FixedUpdate(1.0f / 120.0f, GetControls(1.0f / 120.0f));
				m_Session->FixedUpdate(1.0f / 120.0f, GetControls(1.0f / 120.0f));
				m_Session->Update(1.0f / 60.0f, m_Settings);
			}
		}
		if (const std::optional<int> slot = std::exchange(m_NextSlot, {}))
			Play(*slot);
		if (std::exchange(m_WantsTitle, false))
		{
			Save();
			ShowTitle();
		}

		// F11 changes the window without asking the game.
		m_Settings.IsFullscreen = Application::Get().GetWindow().IsFullscreen();
		m_PageTime += timestep;
		if (m_Session->TakeSaveWish())
			Save();
		const World& world = m_Session->GetWorld();
		if (m_Page == Page::None && world.GetState() == World::State::Finished && world.GetStateTime() > 4.0f)
			OpenPage(Page::Ending);
		else if (m_Page == Page::None && IsPausePressed(Application::Get().GetInputState()))
		{
			OpenPage(Page::Pause);
			Audio::SetPaused(SoundGroup::Effects, true);
		}

		if (!IsPaused())
			m_Session->Update(timestep, m_Settings);
		m_Session->Render();
		m_Canvas.Begin();
		m_Session->Draw(m_Canvas, m_Settings, IsPaused());
		if (m_Page != Page::None)
			DrawMenu(timestep);
		m_Canvas.End();
	}

	// ---- Pages ----------------------------------------------------------------------------------

	void GameLayer::DrawLoading()
	{
		m_Canvas.Begin();
		m_Canvas.DrawRectangle({ { 0.0f, 0.0f }, m_Canvas.GetSize() }, { .Color = Color::Black });
		m_Canvas.End();
	}

	void GameLayer::DrawHeading(std::string_view title)
	{
		const float middle = m_Canvas.GetWidth() * 0.5f;
		const float strength = m_Menu.Style.Text.a;
		m_Canvas.DrawText(
			title, { middle, 170.0f },
			{ .Color = glm::vec4(glm::vec3(Pale), strength), .Size = 72.0f, .Alignment = TextAlignment::Center });
		DrawPicture(
			m_Canvas, "Ornament", { middle, 252.0f }, 84.0f, { .Color = glm::vec4(1.0f, 1.0f, 1.0f, strength) });
	}

	// For values: a soft bar shows where the focus is.
	void GameLayer::SetRowStyle(float height)
	{
		m_Menu.Style.IsCentered = false;
		m_Menu.Style.Focus = glm::vec4(1.0f, 1.0f, 1.0f, 0.10f);
		m_Menu.Style.ItemHeight = height;
		m_Menu.Style.TextSize = 34.0f;
	}

	void GameLayer::DrawPointers()
	{
		const std::optional<UiRect>& text = m_Menu.GetFocusText();
		if (!text)
			return;
		const float swing = 5.0f * std::sin(m_PageTime * 3.5f);
		const SpriteStyle style = { .Color = glm::vec4(1.0f, 1.0f, 1.0f, m_Menu.Style.Text.a) };
		SpriteStyle mirrored = style;
		mirrored.FlipX = true;
		const float y = text->GetCenter().y;
		DrawPicture(m_Canvas, "Pointer", { text->Position.x - 62.0f + swing, y }, 46.0f, style);
		DrawPicture(m_Canvas, "Pointer", { text->GetEnd().x + 62.0f - swing, y }, 46.0f, mirrored);
	}

	void GameLayer::DrawMenu(Timestep timestep)
	{
		const float strength = glm::smoothstep(0.0f, 0.25f, m_PageTime);
		const bool isTitle = m_Page == Page::Title;
		if (!isTitle)
			m_Canvas.DrawRectangle(
				{ { 0.0f, 0.0f }, m_Canvas.GetSize() }, { .Color = glm::vec4(0.0f, 0.0f, 0.0f, 0.72f) });

		UiMenuStyle& style = m_Menu.Style;
		style = {};
		style.Item = style.Focus = Color::Transparent;
		style.Text = glm::vec4(glm::vec3(Pale) * 0.75f, strength);
		style.FocusText = glm::vec4(1.0f, 1.0f, 1.0f, strength);
		style.IsCentered = true;
		style.TextSize = 42.0f;
		style.ItemHeight = 66.0f;
		style.CornerRadius = 4.0f;

		m_Canvas.SetFont(GetTitleFont());
		UiInput input = UiInput::Read(m_Canvas);
		// The key for jumping says yes too.
		input.Accept = input.Accept || Input::IsKeyDown(m_Settings.Bindings.Get(Action::Jump));
		if (m_ActionToBind)
			input = { .Mouse = input.Mouse };

		static constexpr float width = 1040.0f;
		const float y = isTitle																		   ? 640.0f
						: m_Page == Page::Ending || m_Page == Page::Gamepad || m_Page == Page::Credits ? 930.0f
																									   : 330.0f;
		m_Menu.Begin(m_Canvas, input, { (m_Canvas.GetWidth() - width) * 0.5f, y }, width, timestep);
		const Page page = m_Page;
		switch (page)
		{
			case Page::Title: DrawTitle(); break;
			case Page::Games: DrawGames(); break;
			case Page::Clear: DrawClear(); break;
			case Page::Options: DrawOptions(); break;
			case Page::Game: DrawGame(); break;
			case Page::Sound: DrawSound(); break;
			case Page::Video: DrawVideo(); break;
			case Page::Keyboard: DrawKeyboard(); break;
			case Page::Gamepad: DrawGamepad(); break;
			case Page::Credits: DrawCredits(); break;
			case Page::Pause: DrawPause(); break;
			case Page::Ending: DrawEnding(); break;
			case Page::None: break;
		}
		DrawPointers();
		m_Menu.End();

		if (m_Menu.HasChosen())
			WorldSounds::PlayMenu("MenuChoose.wav");
		else if (m_Menu.HasMoved())
			WorldSounds::PlayMenu("MenuMove.wav");
		if (!(m_Settings == m_SavedSettings))
		{
			m_Settings.Apply();
			m_Settings.Save(m_Start.Folder);
			m_SavedSettings = m_Settings;
		}
	}

	bool GameLayer::DrawBack(Page page, int focus)
	{
		m_Menu.Style.IsCentered = true;
		m_Menu.Style.Focus = Color::Transparent;
		m_Menu.Style.TextSize = 42.0f;
		if (!m_Menu.Button("Back") && !m_Menu.IsBackPressed())
			return false;
		OpenPage(page, focus);
		return true;
	}

	void GameLayer::DrawTitle()
	{
		const float middle = m_Canvas.GetWidth() * 0.5f;
		const glm::vec4 white(1.0f, 1.0f, 1.0f, m_Menu.Style.Text.a);
		DrawPicture(m_Canvas, "Glow", { middle, 300.0f }, 760.0f, { .Color = glm::vec4(0.0f, 0.0f, 0.0f, 0.55f) });
		DrawPicture(m_Canvas, "TitleFrame", { middle, 318.0f }, 720.0f, { .Color = white });
		m_Canvas.DrawText(
			"WICKLING", { middle, 316.0f },
			{ .Color = white,
			  .Size = 168.0f,
			  .Alignment = TextAlignment::Center,
			  .Shadow = glm::vec4(0.0f, 0.0f, 0.0f, white.a) });
		if (m_Menu.Button("Start Game"))
		{
			m_IsClearing = false;
			OpenPage(Page::Games);
		}
		if (m_Menu.Button("Options"))
		{
			m_PageBefore = Page::Title;
			OpenPage(Page::Options);
		}
		if (m_Menu.Button("Credits"))
			OpenPage(Page::Credits);
		if (m_Menu.Button("Quit Game"))
			Application::Get().Close();
	}

	void GameLayer::DrawGames()
	{
		DrawHeading(m_IsClearing ? "Clear which game?" : "Select a Game");
		SetRowStyle(96.0f);
		for (int i = 0; i < SaveGames::Count; i++)
		{
			const std::optional<Progress>& game = m_Games.Get(i);
			std::string label = std::format("{}.   New Game", i + 1);
			std::string value;
			if (game)
			{
				const std::optional<Room> room = Room::Load(game->Room);
				label = std::format("{}.   {}", i + 1, room ? room->GetTitle() : "Somewhere");
				const int minutes = static_cast<int>(game->Seconds / 60.0f);
				value = std::format(
					"{}{}h {:02}m", game->IsFinished ? "The light burns    " : "", minutes / 60, minutes % 60);
			}
			if (!m_Menu.Button(label, value))
				continue;
			if (!m_IsClearing)
				m_NextSlot = i;
			else if (game)
			{
				m_SlotToClear = i;
				OpenPage(Page::Clear, 1);
				return;
			}
		}
		m_Menu.Style.ItemHeight = 66.0f;
		m_Menu.Style.IsCentered = true;
		m_Menu.Style.Focus = Color::Transparent;
		m_Menu.Style.TextSize = 42.0f;
		if (m_Menu.Button(m_IsClearing ? "Keep them all" : "Clear a game"))
			m_IsClearing = !m_IsClearing;
		DrawBack(Page::Title, 0);
	}

	void GameLayer::DrawClear()
	{
		DrawHeading(std::format("Clear game {} forever?", m_SlotToClear + 1));
		const bool isSure = m_Menu.Button("Yes");
		if (isSure)
			m_Games.Clear(m_SlotToClear);
		if (m_Menu.Button("No") || isSure || m_Menu.IsBackPressed())
		{
			m_IsClearing = false;
			OpenPage(Page::Games, m_SlotToClear);
		}
	}

	void GameLayer::DrawOptions()
	{
		DrawHeading("Options");
		if (m_Menu.Button("Game"))
			OpenPage(Page::Game);
		if (m_Menu.Button("Audio"))
			OpenPage(Page::Sound);
		if (m_Menu.Button("Video"))
			OpenPage(Page::Video);
		if (m_Menu.Button("Controller"))
			OpenPage(Page::Gamepad);
		if (m_Menu.Button("Keyboard"))
			OpenPage(Page::Keyboard);
		if (m_Page == Page::Options)
			DrawBack(m_PageBefore, 1);
	}

	void GameLayer::DrawGame()
	{
		DrawHeading("Game");
		SetRowStyle(70.0f);
		m_Menu.Toggle("Camera Shake", m_Settings.HasCameraShake);
		m_Menu.Toggle("Hints", m_Settings.HasHints);
		m_Menu.Toggle("Show the Time", m_Settings.ShowsTime);
		DrawBack(Page::Options, 0);
	}

	void GameLayer::DrawSound()
	{
		DrawHeading("Audio");
		SetRowStyle(70.0f);
		m_Menu.Slider("Master Volume", m_Settings.Volume, { .Factor = 10.0f, .Unit = "" });
		m_Menu.Slider("Sound Volume", m_Settings.EffectsVolume, { .Factor = 10.0f, .Unit = "" });
		m_Menu.Slider("Music Volume", m_Settings.MusicVolume, { .Factor = 10.0f, .Unit = "" });
		DrawBack(Page::Options, 1);
	}

	void GameLayer::DrawVideo()
	{
		DrawHeading("Video");
		SetRowStyle(70.0f);
		m_Menu.Toggle("Fullscreen", m_Settings.IsFullscreen);
		m_Menu.Toggle("VSync", m_Settings.HasVSync);
		m_Menu.Slider("Brightness", m_Settings.Brightness, { .Min = 0.6f, .Max = 1.6f, .Step = 0.1f });
		DrawBack(Page::Options, 2);
	}

	void GameLayer::DrawKeyboard()
	{
		DrawHeading("Keyboard");
		SetRowStyle(50.0f);
		m_Menu.Style.TextSize = 29.0f;
		const InputState& input = Application::Get().GetInputState();
		if (m_ActionToBind)
		{
			const std::optional<Key> key = FindPressedKey(input);
			if (key)
				m_Settings.Bindings.Set(*m_ActionToBind, *key);
			if (key || input.IsKeyPressed(Key::Escape))
			{
				// The key is still down. It must not move the focus.
				m_ActionToBind.reset();
				m_Menu.SetFocus(m_Menu.GetFocus());
			}
		}
		std::optional<Action> chosen;
		for (size_t i = 0; i < ActionCount; i++)
		{
			const Action action = static_cast<Action>(i);
			const std::string value =
				m_ActionToBind == action ? "Press a key..." : GetKeyName(m_Settings.Bindings.Get(action));
			if (m_Menu.Button(GetInfo(action).Label, value))
				chosen = action;
		}
		m_Menu.Style.ItemHeight = 58.0f;
		m_Menu.Style.IsCentered = true;
		m_Menu.Style.Focus = Color::Transparent;
		m_Menu.Style.TextSize = 38.0f;
		if (m_Menu.Button("Reset to Defaults"))
			m_Settings.Bindings = {};
		DrawBack(Page::Options, 4);
		if (chosen)
			m_ActionToBind = chosen;
	}

	void GameLayer::DrawGamepad()
	{
		DrawHeading("Controller");
		const float left = (m_Canvas.GetWidth() - 900.0f) * 0.5f;
		float y = 350.0f;
		const auto row = [&](std::string_view label, std::string_view button)
		{
			m_Canvas.DrawText(label, { left, y }, { .Color = m_Menu.Style.Text, .Size = 34.0f });
			m_Canvas.DrawText(
				button, { left + 900.0f, y },
				{ .Color = m_Menu.Style.FocusText, .Size = 34.0f, .Alignment = TextAlignment::Right });
			y += 62.0f;
		};
		row("Move, look, use", "Left stick or D-pad");
		for (const Action action : { Action::Jump, Action::Strike, Action::Dash, Action::Heal, Action::Cast })
			row(GetInfo(action).Label, GetInfo(action).Gamepad);
		row("Pause", "Start");
		DrawBack(Page::Options, 3);
	}

	void GameLayer::DrawCredits()
	{
		DrawHeading("Credits");
		static constexpr std::array<std::string_view, 10> lines = {
			"A demo game for the Engine, inspired by Hollow Knight by Team Cherry",
			"Pictures, creatures, rooms and names are our own",
			"",
			"Music: cynicmusic, Cleyton Kauffman, SomeWeirdo, Juhani Junkala",
			"Cave ambience: Paul Wortmann",
			"Recorded sounds: StarNinjas, rubberduck, Fantozzi",
			"Fonts: Cinzel by Natanael Gama, EB Garamond by Georg Duffner",
			"",
			"All of them are free to use. The full list is in assets/CREDITS.md",
			"",
		};
		m_Canvas.SetFont(GetTextFont());
		float y = 350.0f;
		for (const std::string_view line : lines)
		{
			m_Canvas.DrawText(
				line, { m_Canvas.GetWidth() * 0.5f, y },
				{ .Color = m_Menu.Style.FocusText, .Size = 38.0f, .Alignment = TextAlignment::Center });
			y += line.empty() ? 30.0f : 58.0f;
		}
		m_Canvas.SetFont(GetTitleFont());
		DrawBack(Page::Title, 2);
	}

	void GameLayer::DrawPause()
	{
		DrawHeading("Paused");
		if (m_Menu.Button("Continue") || m_Menu.IsBackPressed())
		{
			OpenPage(Page::None);
			Audio::SetPaused(SoundGroup::Effects, false);
			return;
		}
		if (m_Menu.Button("Options"))
		{
			m_PageBefore = Page::Pause;
			OpenPage(Page::Options);
		}
		if (m_Menu.Button("Quit to Menu"))
			m_WantsTitle = true;
	}

	void GameLayer::DrawEnding()
	{
		DrawHeading("The Light Burns Again");
		const Progress& progress = m_Session->GetWorld().GetProgress();
		const int seconds = static_cast<int>(progress.Seconds);
		const std::array<std::string, 5> lines = {
			"The great light warms the caves, and the moths dance around it.",
			"Far below, a small candle sits down to rest.",
			"",
			std::format("Time   {}:{:02}:{:02}", seconds / 3600, seconds / 60 % 60, seconds % 60),
			std::format("Went out   {} times", progress.Deaths),
		};
		m_Canvas.SetFont(GetTextFont());
		float y = 400.0f;
		for (const std::string& line : lines)
		{
			m_Canvas.DrawText(
				line, { m_Canvas.GetWidth() * 0.5f, y },
				{ .Color = m_Menu.Style.FocusText, .Size = 44.0f, .Alignment = TextAlignment::Center });
			y += 66.0f;
		}
		m_Canvas.DrawText(
			"Thank you for playing", { m_Canvas.GetWidth() * 0.5f, y + 60.0f },
			{ .Color = Pale, .Size = 52.0f, .Alignment = TextAlignment::Center });
		m_Canvas.SetFont(GetTitleFont());
		if (m_Menu.Button("Return to the Menu"))
			m_WantsTitle = true;
	}

}
