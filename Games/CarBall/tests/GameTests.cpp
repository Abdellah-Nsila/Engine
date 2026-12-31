// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "GameLayer.h"

#include "TestFiles.h"

#include <Engine/Core/Events/KeyEvent.h>
#include <Engine/Core/Events/MouseEvent.h>

#include <doctest/doctest.h>
#include <glm/glm.hpp>

using namespace CarBall;
using namespace Engine;

namespace
{

	using Page = GameLayer::Page;

	// The whole game without a window. The test presses keys, and time passes frame by frame.
	class GameFixture
	{
		public:
			GameFixture()
			{
				static constexpr std::array<const char*, 2> arguments = { "test", "--headless" };
				ApplicationSpecification specification;
				specification.Name = "CarBall test";
				specification.Width = 320;
				specification.Height = 180;
				specification.EnableImGui = false;
				specification.Arguments = CommandLine(static_cast<int>(arguments.size()), arguments.data());
				m_Application = CreateScope<Application>(specification);
			}

			GameLayer& Start(GameLayer::Start start = {})
			{
				start.SettingsPath = m_Folder / "settings.yaml";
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
			void Press(Key key)
			{
				Hold(key);
				m_Application->RunFrames(2);
				Release(key);
				m_Application->RunFrames(1);
			}
			void Wait(float seconds) { m_Application->RunFrames(static_cast<int>(seconds * 60.0f)); }

			TemporaryFolder m_Folder = TemporaryFolder("carball");
			Scope<Application> m_Application;
	};

}

TEST_CASE("PlayerInput: the keyboard of somebody who plays alone")
{
	InputState input;
	const PlayerInput player(input, 0, 1);
	const auto press = [&](Key key) { input.OnEvent(KeyPressedEvent(key)); };
	const auto release = [&](Key key) { input.OnEvent(KeyReleasedEvent(key)); };

	press(Key::W);
	press(Key::D);
	press(Key::Space);
	press(Key::LeftShift);
	CarControls controls = player.Read();
	CHECK(controls.Throttle == 1.0f);
	CHECK(controls.Pitch == -1.0f); // Forward lowers the nose, so a jump becomes a front flip.
	CHECK(controls.Steer == 1.0f);
	CHECK(controls.Yaw == 1.0f);
	CHECK(controls.Roll == 0.0f);
	CHECK(controls.Jump);
	CHECK(controls.Boost);
	CHECK_FALSE(controls.Drift);

	press(Key::LeftControl); // Now steering rolls the car in the air.
	controls = player.Read();
	CHECK(controls.Drift);
	CHECK(controls.Steer == 1.0f);
	CHECK(controls.Yaw == 0.0f);
	CHECK(controls.Roll == 1.0f);
	for (const Key key : { Key::W, Key::D, Key::Space, Key::LeftShift, Key::LeftControl })
		release(key);
	controls = player.Read();
	CHECK(controls.Throttle == 0.0f);
	CHECK_FALSE(controls.Jump);

	press(Key::Q);
	CHECK(player.Read().Roll == -1.0f);
	press(Key::Down);
	press(Key::Left);
	CHECK(player.Read().Throttle == -1.0f);
	CHECK(player.Read().Steer == -1.0f);
	input.OnEvent(MouseButtonPressedEvent(MouseButton::Left));
	input.OnEvent(MouseButtonPressedEvent(MouseButton::Right));
	CHECK(player.Read().Boost);
	CHECK(player.Read().Jump);
	CHECK_FALSE(player.IsCameraPressed());
	press(Key::C);
	CHECK(player.IsCameraPressed());
	CHECK_FALSE(PlayerInput::IsPausePressed(input));
	press(Key::Escape);
	CHECK(PlayerInput::IsPausePressed(input));
}

TEST_CASE("PlayerInput: two people share the keyboard and the gamepads")
{
	InputState input;
	const PlayerInput first(input, 0, 2);
	const PlayerInput second(input, 1, 2);
	input.OnEvent(KeyPressedEvent(Key::W));
	input.OnEvent(KeyPressedEvent(Key::Left));
	input.OnEvent(KeyPressedEvent(Key::RightShift));
	CHECK(first.Read().Throttle == 1.0f);
	CHECK(first.Read().Steer == 0.0f);
	CHECK_FALSE(first.Read().Boost);
	CHECK(second.Read().Throttle == 0.0f);
	CHECK(second.Read().Steer == -1.0f);
	CHECK(second.Read().Boost);

	// The only gamepad belongs to the second one.
	GamepadSnapshot gamepad = { .IsConnected = true, .Name = "Test" };
	gamepad.Buttons[static_cast<size_t>(GamepadButton::A)] = true;
	gamepad.Axes[static_cast<size_t>(GamepadAxis::RightTrigger)] = 1.0f;
	gamepad.Axes[static_cast<size_t>(GamepadAxis::LeftX)] = 1.0f;
	gamepad.Axes[static_cast<size_t>(GamepadAxis::LeftY)] = 0.0f;
	input.ReleaseAll();
	input.SetGamepad(0, gamepad);
	CHECK_FALSE(first.Read().Jump);
	CHECK(second.Read().Jump);
	CHECK(second.Read().Throttle == doctest::Approx(1.0f));
	CHECK(second.Read().Steer == doctest::Approx(1.0f));

	// With two of them, everybody has one.
	GamepadSnapshot other = { .IsConnected = true, .Name = "Other" };
	other.Buttons[static_cast<size_t>(GamepadButton::B)] = true;
	other.Axes[static_cast<size_t>(GamepadAxis::LeftTrigger)] = 1.0f;
	other.Axes[static_cast<size_t>(GamepadAxis::LeftY)] = 1.0f;
	input.SetGamepad(2, other);
	CHECK(first.Read().Jump);
	CHECK_FALSE(first.Read().Boost);
	CHECK_FALSE(second.Read().Jump);
	CHECK(second.Read().Boost);
	CHECK(second.Read().Throttle == doctest::Approx(-1.0f));
	CHECK(second.Read().Pitch == doctest::Approx(-1.0f));

	// Somebody who plays alone can use any of them.
	const PlayerInput alone(input, 0, 1);
	CHECK(alone.Read().Jump);
	CHECK(alone.Read().Boost);
}

TEST_CASE("GameSettings: they survive a restart, and wrong values do no harm")
{
	const TemporaryFolder folder("carball");
	const std::filesystem::path path = folder / "deep/settings.yaml";
	CHECK(GameSettings::Load(path) == GameSettings());
	GameSettings settings;
	settings.Quality = 2;
	settings.MusicVolume = 0.1f;
	settings.CameraDistance = 3.5f;
	settings.TeamSize = 3;
	settings.Save(path);
	CHECK(GameSettings::Load(path) == settings);
	settings.Quality = 77;
	settings.FieldOfView = -5.0f;
	settings.Save(path);
	CHECK(GameSettings::Load(path).Quality == 2);
	CHECK(GameSettings::Load(path).FieldOfView == 70.0f);
	CHECK(GameSettings::Load({}) == GameSettings()); // Without a home folder
}

TEST_CASE_FIXTURE(GameFixture, "Game: from the menu into a match, and back")
{
	GameLayer& game = Start();
	CHECK(game.GetPage() == Page::Main);
	CHECK(game.GetSession()->GetMatch().GetOptions().HumanCount == 0); // Bots play behind the menu.

	Press(Key::Enter); // Play
	CHECK(game.GetPage() == Page::Setup);
	Press(Key::Right); // Two in each team
	CHECK(game.GetSettings().TeamSize == 2);
	Press(Key::Up); // Back
	Press(Key::Up); // Start
	Press(Key::Enter);
	REQUIRE(game.GetPage() == Page::None);
	Match* match = &game.GetSession()->GetMatch();
	CHECK(match->GetOptions().HumanCount == 1);
	CHECK(match->GetOptions().TeamSize == 2);
	REQUIRE(match->GetPlayers().size() == 4);
	CHECK(match->GetPlayers()[0].Name == "You");

	Wait(3.1f);
	CHECK(match->GetPhase() == Phase::Playing);
	const Entity car = match->GetPlayers()[0].Car;
	const glm::vec3 start = car.GetTransform().Position;
	Hold(Key::W);
	Hold(Key::LeftShift);
	Wait(1.0f);
	CHECK(glm::distance(car.GetTransform().Position, start) > 4.0f);
	CHECK(car.Get<CarComponent>().Boost < CarComponent::StartBoost);
	Release(Key::W);
	Release(Key::LeftShift);

	Press(Key::Escape);
	CHECK(game.GetPage() == Page::Pause);
	const float clock = match->GetClock();
	const glm::vec3 ball = match->GetBall().GetTransform().Position;
	Wait(0.5f);
	CHECK(match->GetClock() == clock); // Nothing moves.
	CHECK(match->GetBall().GetTransform().Position == ball);
	Press(Key::Escape);
	CHECK(game.GetPage() == Page::None);
	Wait(0.5f);
	CHECK(match->GetClock() < clock);

	Press(Key::Escape);
	Press(Key::Up); // Main menu
	Press(Key::Enter);
	CHECK(game.GetPage() == Page::Main);
	CHECK(game.GetSession()->GetMatch().GetOptions().HumanCount == 0);
	CHECK(GameSettings::Load(m_Folder / "settings.yaml").TeamSize == 2);
}

TEST_CASE_FIXTURE(GameFixture, "Game: a finished match shows the results and starts again")
{
	GameLayer& game = Start({ .Match = MatchOptions{ .Seconds = 1.0f } });
	CHECK(game.GetPage() == Page::None);
	Wait(3.2f);
	Match* match = &game.GetSession()->GetMatch();
	match->PlaceBall({ 0.0f, 2.0f, -46.0f }, { 0.0f, 0.0f, -30.0f });
	// The goal, another kickoff, the rest of the time, and a moment to celebrate
	Wait(11.0f);
	CHECK(match->GetScore(Team::Blue) == 1);
	CHECK(match->GetPhase() == Phase::Finished);
	CHECK(game.GetPage() == Page::Results);
	Press(Key::Enter); // Play again
	CHECK(game.GetPage() == Page::None);
	CHECK(game.GetSession()->GetMatch().GetScore(Team::Blue) == 0);
	CHECK(game.GetSession()->GetMatch().GetPhase() == Phase::Countdown);
}

TEST_CASE_FIXTURE(GameFixture, "Game: two people have their own cars")
{
	MatchOptions options = { .TeamSize = 2, .HumanCount = 2 };
	bool isTogether = false;
	SUBCASE("against each other") {}
	SUBCASE("together")
	{
		isTogether = true;
	}
	options.AreHumansTogether = isTogether;
	GameLayer& game = Start({ .Match = options });
	Match& match = game.GetSession()->GetMatch();
	std::vector<const Player*> people;
	for (const Player& player : match.GetPlayers())
		if (player.Human >= 0)
			people.push_back(&player);
	REQUIRE(people.size() == 2);
	CHECK(people[0]->Name == "Player 1");
	CHECK(people[1]->Name == "Player 2");
	CHECK((people[0]->Side == people[1]->Side) == isTogether);

	Wait(3.1f);
	Hold(Key::W);
	Hold(Key::Down);
	Wait(1.0f);
	const auto getSpeed = [](const Player& player)
	{ return glm::dot(player.Car.Get<RigidBodyComponent>().Velocity, player.Car.GetTransform().GetForward()); };
	CHECK(getSpeed(*people[0]) > 5.0f);
	CHECK(getSpeed(*people[1]) < -3.0f);
}

TEST_CASE_FIXTURE(GameFixture, "Game: practice gives new balls")
{
	GameLayer& game = Start({ .Match = MatchOptions{ .IsPractice = true } });
	Match& match = game.GetSession()->GetMatch();
	Wait(0.5f);
	const glm::vec3 before = match.GetBall().GetTransform().Position;
	Press(Key::R);
	const glm::vec3 after = match.GetBall().GetTransform().Position;
	CHECK(glm::distance(before, after) > 5.0f);
	CHECK(after.y > 2.0f);
	CHECK(glm::distance(after, match.GetPlayers()[0].Car.GetTransform().Position) < 16.0f);
}
