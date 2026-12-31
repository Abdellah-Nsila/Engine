// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "GameLayer.h"

#include "TestFiles.h"

#include <Engine/Core/Events/KeyEvent.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>

using namespace Wickling;
using namespace Engine;

namespace
{

	using Page = GameLayer::Page;

	// The whole game without a window. The test presses keys, and time passes frame by frame.
	class GameFixture
	{
		public:
			GameFixture() { Restart(); }

			// Like closing the program and opening it again
			void Restart()
			{
				static constexpr std::array<const char*, 2> arguments = { "test", "--headless" };
				ApplicationSpecification specification;
				specification.Name = "Wickling test";
				specification.Width = 320;
				specification.Height = 180;
				specification.EnableImGui = false;
				specification.Arguments = CommandLine(static_cast<int>(arguments.size()), arguments.data());
				m_Application.reset();
				m_Application = CreateScope<Application>(specification);
			}

			GameLayer& Start(GameLayer::Start start = {})
			{
				start.Folder = m_Folder / "";
				GameLayer& game = m_Application->PushLayer<GameLayer>(std::move(start));
				for (int i = 0; i < 500 && !game.GetSession(); i++)
				{
					AssetManager::WaitForAll();
					m_Application->RunFrames(1);
				}
				REQUIRE(game.GetSession());
				return game;
			}

			void Hold(Key key)
			{
				KeyPressedEvent event(key);
				m_Application->OnEvent(event);
			}
			void Release(Key key)
			{
				KeyReleasedEvent event(key);
				m_Application->OnEvent(event);
			}
			void Press(Key key, int times = 1)
			{
				for (int i = 0; i < times; i++)
				{
					Hold(key);
					m_Application->RunFrames(2);
					Release(key);
					m_Application->RunFrames(1);
				}
			}
			void Wait(float seconds) { m_Application->RunFrames(static_cast<int>(seconds * 60.0f)); }

			TemporaryFolder m_Folder = TemporaryFolder("wickling");
			Scope<Application> m_Application;
	};

}

TEST_CASE("PlayerInput: keys become what the hero does")
{
	const KeyBindings bindings;
	InputState input;
	input.OnEvent(KeyPressedEvent(Key::Right));
	input.OnEvent(KeyPressedEvent(Key::Down));
	input.OnEvent(KeyPressedEvent(Key::X));
	const HeroControls controls = ReadControls(input, bindings);
	CHECK(controls.Move == 1.0f);
	CHECK(controls.Look == -1.0f);
	CHECK(controls.Strike);
	CHECK_FALSE(controls.Jump);
	CHECK_FALSE(controls.Dash);
	input.OnEvent(KeyPressedEvent(Key::Left));
	CHECK(ReadControls(input, bindings).Move == 0.0f);
}

TEST_CASE("PlayerInput: a key never does two things")
{
	KeyBindings bindings;
	bindings.Set(Action::Jump, Key::Space);
	CHECK(bindings.Get(Action::Jump) == Key::Space);
	bindings.Set(Action::Jump, Key::X); // It was for striking.
	CHECK(bindings.Get(Action::Jump) == Key::X);
	CHECK(bindings.Get(Action::Strike) == Key::Space);
}

TEST_CASE("Wickling scripts: buttons and times")
{
	const std::vector<ScriptStep> script = ReadScript("right+jump:0.5,wait:1,up+strike:0.25");
	REQUIRE(script.size() == 3);
	CHECK(script[0].Controls.Move == 1.0f);
	CHECK(script[0].Controls.Jump);
	CHECK(script[0].Seconds == 0.5f);
	CHECK(script[1].Controls.Move == 0.0f);
	CHECK(script[2].Controls.Look == 1.0f);
	CHECK(script[2].Controls.Strike);
}

TEST_CASE_FIXTURE(GameFixture, "Wickling: from the title into a new game and back")
{
	GameLayer& game = Start();
	CHECK(game.GetPage() == Page::Title);
	Press(Key::Enter);
	REQUIRE(game.GetPage() == Page::Games);
	CHECK_FALSE(game.GetGames().Get(1));
	Press(Key::Down);
	Press(Key::Enter);
	REQUIRE(game.GetPage() == Page::None);
	CHECK(game.GetSession()->GetWorld().GetRoom().GetName() == "hearth");

	SUBCASE("the hero runs")
	{
		Wait(0.5f);
		const float start = game.GetSession()->GetWorld().GetHeroPosition().x;
		Hold(Key::Right);
		Wait(0.4f);
		CHECK(game.GetSession()->GetWorld().GetHeroPosition().x > start + 1.0f);
	}
	SUBCASE("nothing moves in a pause")
	{
		Wait(0.5f);
		Press(Key::Escape);
		REQUIRE(game.GetPage() == Page::Pause);
		const float seconds = game.GetSession()->GetWorld().GetProgress().Seconds;
		Wait(0.5f);
		CHECK(game.GetSession()->GetWorld().GetProgress().Seconds == seconds);
		Press(Key::Escape);
		CHECK(game.GetPage() == Page::None);
		Wait(0.1f);
		CHECK(game.GetSession()->GetWorld().GetProgress().Seconds > seconds);
	}
	SUBCASE("the key that closes the menu is not a jump")
	{
		Wait(0.5f);
		Press(Key::Escape);
		Hold(Key::Z); // Continue
		Wait(0.5f);
		REQUIRE(game.GetPage() == Page::None);
		CHECK(game.GetSession()->GetWorld().GetHero().Jumps == 0);
		Release(Key::Z);
		Wait(0.1f);
		Press(Key::Z);
		CHECK(game.GetSession()->GetWorld().GetHero().Jumps == 1);
	}
	SUBCASE("it is still there after a restart, until somebody clears it")
	{
		Wait(0.5f);
		Press(Key::Escape);
		Press(Key::Down, 2);
		Press(Key::Enter);
		REQUIRE(game.GetPage() == Page::Title);
		Restart();
		GameLayer& next = Start();
		REQUIRE(next.GetGames().Get(1));
		CHECK_FALSE(next.GetGames().Get(0));
		CHECK(next.GetGames().Get(1)->Seconds > 0.3f);
		Press(Key::Enter);
		Press(Key::Down, 4);
		Press(Key::Enter); // Clear a game
		Press(Key::Up, 3);
		Press(Key::Enter);
		REQUIRE(next.GetPage() == Page::Clear);
		Press(Key::Enter); // The focus is on "No".
		REQUIRE(next.GetPage() == Page::Games);
		CHECK(next.GetGames().Get(1));
		Press(Key::Down, 3);
		Press(Key::Enter);
		Press(Key::Up, 3);
		Press(Key::Enter);
		REQUIRE(next.GetPage() == Page::Clear);
		Press(Key::Up);
		Press(Key::Enter);
		CHECK_FALSE(next.GetGames().Get(1));
		CHECK_FALSE(SaveGames(m_Folder / "").Get(1));
	}
}

TEST_CASE_FIXTURE(GameFixture, "Wickling: options stay after a restart")
{
	GameLayer& game = Start({ .Page = "game" });
	REQUIRE(game.GetPage() == Page::Game);
	Press(Key::Enter);
	CHECK_FALSE(game.GetSettings().HasCameraShake);
	Press(Key::Escape);
	CHECK(game.GetPage() == Page::Options);
	Press(Key::Escape);
	CHECK(game.GetPage() == Page::Title);
	CHECK_FALSE(GameSettings::Load(m_Folder / "").HasCameraShake);
}

TEST_CASE_FIXTURE(GameFixture, "Wickling: another key for jumping")
{
	GameLayer& game = Start({ .Page = "keyboard" });
	Press(Key::Down, 4);
	Press(Key::Enter);
	Press(Key::Space);
	CHECK(game.GetSettings().Bindings.Get(Action::Jump) == Key::Space);
	CHECK(GameSettings::Load(m_Folder / "").Bindings.Get(Action::Jump) == Key::Space);
	CHECK(game.GetPage() == Page::Keyboard);
	Press(Key::Enter);
	Press(Key::Escape); // Changes nothing, and the page stays
	CHECK(game.GetPage() == Page::Keyboard);
	CHECK(game.GetSettings().Bindings.Get(Action::Jump) == Key::Space);
	Press(Key::Down, 5);
	Press(Key::Enter); // Reset
	CHECK(game.GetSettings().Bindings == KeyBindings());
}

TEST_CASE_FIXTURE(GameFixture, "Wickling: lighting the beacon ends the game")
{
	GameLayer& game = Start(
		{ .Room = "throne",
		  .Place = glm::vec2(41.0f, 3.0f),
		  .IsQueenDead = true,
		  .Script = ReadScript("wait:0.8,up:0.3") });
	Wait(4.0f);
	CHECK(game.GetSession()->GetWorld().GetProgress().IsFinished);
	CHECK(game.GetPage() == Page::None);
	Wait(3.0f);
	REQUIRE(game.GetPage() == Page::Ending);
	Press(Key::Enter);
	CHECK(game.GetPage() == Page::Title);
}

TEST_CASE_FIXTURE(GameFixture, "Wickling: a creature leaves something behind, and it goes away")
{
	GameLayer& game = Start({ .Room = "garden" });
	World& world = game.GetSession()->GetWorld();
	world.PlaceHero(world.GetRoom().Find('c')->Position - glm::vec2(1.8f, 0.0f));
	const auto hasRemains = [&] { return static_cast<bool>(world.GetScene().FindEntity("Remains")); };
	bool wasThere = false;
	const size_t count = world.GetCreatures().size();
	for (int i = 0; i < 40 && !wasThere; i++)
	{
		world.GetHero().SafeLeft = 1.0f;
		Press(Key::X);
		Wait(0.15f);
		wasThere = hasRemains();
	}
	CHECK(wasThere);
	CHECK(world.GetCreatures().size() == count - 1);
	Wait(2.5f);
	CHECK_FALSE(hasRemains());
}

TEST_CASE("Wickling settings: a damaged file is no problem")
{
	const TemporaryFolder folder("wickling");
	std::ofstream(folder / "settings.yaml") << "Volume: 7\nBrightness: -3\nKey jump: 88\nKey strike: 88\n";
	const GameSettings settings = GameSettings::Load(folder / "");
	CHECK(settings.Volume == 1.0f);
	CHECK(settings.Brightness == doctest::Approx(0.6f));
	CHECK(settings.Bindings == KeyBindings());
}
