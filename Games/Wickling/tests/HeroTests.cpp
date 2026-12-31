// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Hero.h"
#include "MoveBox.h"

#include <doctest/doctest.h>

using namespace Engine;
using namespace Wickling;

namespace
{

	static constexpr float Step = 1.0f / 120.0f;

	// The hero alone in a small room
	class HeroFixture
	{
		public:
			void Load(std::string_view map)
			{
				m_Room = Room::Parse("test", "map:\n" + std::string(map));
				REQUIRE(m_Room);
				m_Room->CreateColliders(m_Scene);
				m_Scene.FixedUpdate(Step); // Creates the bodies
				const Room::Thing* start = m_Room->Find('@');
				REQUIRE(start);
				Position = start->Position + glm::vec2(0.0f, HeroComponent::Size.y * 0.5f);
				Run(0.1f);
				REQUIRE(Hero.IsOnGround);
			}

			// Returns the highest place of the feet.
			float Run(float seconds, const HeroControls& controls = {})
			{
				float highest = GetFeet();
				for (float time = 0.0f; time < seconds - Step * 0.5f; time += Step)
				{
					Hero.Step(m_Scene.GetPhysics2D(), Position, controls, Step);
					highest = std::max(highest, GetFeet());
				}
				return highest;
			}

			[[nodiscard]] float GetFeet() const { return Position.y - HeroComponent::Size.y * 0.5f; }

			HeroComponent Hero;
			glm::vec2 Position = { 0.0f, 0.0f };

		private:
			std::optional<Room> m_Room;
			Scene m_Scene;
	};

	static constexpr std::string_view Hall = R"(
####################
#..................#
#..................#
#..................#
#..................#
#..................#
#.@................#
####################
)";

}

TEST_CASE_FIXTURE(HeroFixture, "Wickling hero: runs, and stops at a wall")
{
	Load(Hall);
	CHECK(GetFeet() == doctest::Approx(1.0f).epsilon(0.02));
	Run(1.0f, { .Move = 1.0f });
	CHECK(Hero.Velocity.x == doctest::Approx(HeroComponent::RunSpeed));
	CHECK(Position.x > 9.0f);
	CHECK(Hero.Direction == 1);
	Run(0.15f);
	CHECK(Hero.Velocity.x == 0.0f); // It does not slide on.
	Run(5.0f, { .Move = 1.0f });
	CHECK(Position.x == doctest::Approx(19.0f - HeroComponent::Size.x * 0.5f).epsilon(0.002));
	CHECK(Hero.IsOnGround);
}

TEST_CASE_FIXTURE(HeroFixture, "Wickling hero: holding jump longer brings it higher")
{
	Load(Hall);
	const float full = Run(1.5f, { .Jump = true }) - 1.0f;
	CHECK(full > 3.4f);
	CHECK(full < 3.8f);
	CHECK(Hero.IsOnGround);
	CHECK(Hero.Landings == 2); // The first one was the start.

	Run(0.1f);
	Run(0.06f, { .Jump = true });
	const float half = Run(1.0f) - 1.0f;
	CHECK(half > 0.8f);
	CHECK(half < 2.0f);
	CHECK(Hero.Jumps == 2);
}

TEST_CASE_FIXTURE(HeroFixture, "Wickling hero: jumping is a little forgiving")
{
	Load(R"(
####################
#..................#
#..................#
#..................#
#.@................#
#####..............#
#####..............#
####################
)");
	// Right after the edge
	while (Hero.IsOnGround)
		Run(Step, { .Move = 1.0f });
	Run(0.06f, { .Move = 1.0f });
	Run(Step, { .Move = 1.0f, .Jump = true });
	CHECK(Hero.Jumps == 1);
	CHECK(Hero.Velocity.y > 10.0f);

	// Right before the ground
	Run(0.1f);
	while (Hero.Velocity.y > -5.0f || GetFeet() > 1.8f)
		Run(Step);
	Run(0.3f, { .Jump = true });
	CHECK(Hero.Jumps == 2);
	CHECK(GetFeet() > 2.0f);
	// But never twice in the air
	Run(0.05f);
	Run(0.05f, { .Jump = true });
	CHECK(Hero.Jumps == 2);
}

TEST_CASE_FIXTURE(HeroFixture, "Wickling hero: slides down walls and jumps up between them")
{
	Load(R"(
#######
#.....#
#.....#
#.....#
#.....#
#.....#
#.....#
#.....#
#.....#
#.....#
#.....#
#.....#
#.@...#
#######
)");
	Run(0.4f, { .Move = -1.0f, .Jump = true });
	Run(0.4f, { .Move = -1.0f });
	CHECK(Hero.IsSliding);
	CHECK(Hero.Velocity.y == doctest::Approx(-HeroComponent::SlideSpeed));

	float side = -1.0f;
	for (int i = 0; i < 12 && GetFeet() < 9.0f; i++)
	{
		while (Hero.Wall != static_cast<int>(side) && !Hero.IsOnGround)
			Run(Step, { .Move = side, .Jump = true });
		Run(Step, { .Move = side });
		side = -side;
		Run(0.1f, { .Move = side, .Jump = true });
	}
	CHECK(GetFeet() > 9.0f);
	CHECK(Hero.WallJumps >= 3);
}

TEST_CASE_FIXTURE(HeroFixture, "Wickling hero: ledges hold it, and let it through from below and on request")
{
	Load(R"(
##########
#........#
#........#
#........#
#...==...#
#........#
#...@....#
##########
)");
	Run(1.2f, { .Jump = true });
	CHECK(GetFeet() == doctest::Approx(4.0f).epsilon(0.02)); // On the ledge
	CHECK(Hero.IsOnLedge);
	Run(0.2f);
	Run(0.5f, { .Look = -1.0f, .Jump = true });
	CHECK(GetFeet() == doctest::Approx(1.0f).epsilon(0.02));
	CHECK(Hero.Jumps == 1);
}

TEST_CASE_FIXTURE(HeroFixture, "Wickling hero: dashes with the wind, once in the air")
{
	Load(Hall);
	Run(0.3f, { .Dash = true });
	CHECK(Hero.Dashes == 0); // It has not found the wind yet.
	Run(0.1f);

	Hero.HasWind = true;
	const float start = Position.x;
	Run(HeroComponent::DashTime, { .Dash = true });
	CHECK(Position.x - start == doctest::Approx(HeroComponent::DashSpeed * HeroComponent::DashTime).epsilon(0.1));

	Run(1.0f);
	Run(0.3f, { .Jump = true });
	const float height = GetFeet();
	Run(0.15f, { .Jump = true, .Dash = true });
	CHECK(GetFeet() == doctest::Approx(height).epsilon(0.02)); // It does not fall meanwhile.
	Run(0.05f);
	Run(0.1f, { .Dash = true });
	CHECK(Hero.Dashes == 2);
	Run(1.0f);
	Run(0.1f, { .Dash = true });
	CHECK(Hero.Dashes == 3);
}

TEST_CASE_FIXTURE(HeroFixture, "Wickling hero: strikes where the player looks")
{
	Load(Hall);
	CHECK_FALSE(Hero.GetStrikeBox(Position));
	Run(0.05f, { .Strike = true });
	REQUIRE(Hero.GetStrikeBox(Position));
	CHECK(Hero.GetStrikeBox(Position)->Center.x > Position.x);
	Run(0.4f, { .Strike = true }); // Holding the button is one strike.
	CHECK(Hero.Strikes == 1);
	CHECK_FALSE(Hero.GetStrikeBox(Position));

	Run(0.05f);
	Run(0.05f, { .Look = 1.0f, .Strike = true });
	CHECK(Hero.Strike == HeroComponent::StrikeKind::Up);
	CHECK(Hero.GetStrikeBox(Position)->Center.y > Position.y);
	Run(0.5f);
	Run(0.05f, { .Look = -1.0f, .Strike = true }); // Not into the ground
	CHECK(Hero.Strike == HeroComponent::StrikeKind::Forward);
	Run(0.5f);
	Run(0.1f, { .Jump = true });
	Run(0.05f, { .Look = -1.0f, .Jump = true, .Strike = true });
	CHECK(Hero.Strike == HeroComponent::StrikeKind::Down);
	CHECK(Hero.GetStrikeBox(Position)->Center.y < Position.y);
	Run(0.3f);
	Hero.Bounce();
	CHECK(Hero.Velocity.y == HeroComponent::BounceSpeed);
}

TEST_CASE_FIXTURE(HeroFixture, "Wickling hero: gets hurt once, and heals with wax")
{
	Load(Hall);
	CHECK(Hero.Hurt(Position, Position + glm::vec2(1.0f, 0.0f)));
	CHECK(Hero.Life == HeroComponent::MaxLife - 1);
	CHECK(Hero.Velocity.x < 0.0f); // Away from it
	CHECK_FALSE(Hero.Hurt(Position, Position));
	Run(1.0f);
	CHECK_FALSE(Hero.Hurt(Position, Position));
	Run(0.5f);
	CHECK(Hero.Hurt(Position, Position));
	Run(1.0f);

	Run(1.0f, { .Heal = true });
	CHECK(Hero.Heals == 0); // It has no wax.
	Hero.Wax = 0.6f;
	Run(HeroComponent::HealTime * 0.5f, { .Heal = true });
	CHECK(Hero.HealProgress > 0.4f);
	Run(0.1f); // Letting go keeps the wax.
	CHECK(Hero.HealProgress == 0.0f);
	CHECK(Hero.Wax == doctest::Approx(0.6f));
	Run(HeroComponent::HealTime + 0.05f, { .Move = 1.0f, .Heal = true });
	CHECK(Hero.Heals == 1);
	CHECK(Hero.Life == HeroComponent::MaxLife - 1);
	CHECK(Hero.Wax == doctest::Approx(0.6f - HeroComponent::HealCost));
	CHECK(Position.x < 5.0f); // It stands still meanwhile.
}

TEST_CASE("Wickling room: mistakes in the text give nothing instead of a broken room")
{
	CHECK_FALSE(Room::Parse("test", ""));
	CHECK_FALSE(Room::Parse("test", "map:\n"));
	CHECK_FALSE(Room::Parse("test", "map:\n###\n#.\n###\n")); // A row is too short
	CHECK_FALSE(Room::Parse("test", "map:\n###\n#?#\n###\n"));
	CHECK_FALSE(Room::Parse("test", "colour: 112233\nmap:\n###\n"));
	CHECK_FALSE(Room::Parse("test", "something\nmap:\n###\n"));

	const std::optional<Room> room = Room::Parse(
		"test", "name: A Room\nright: next\ncolor: FF0000\n1: Hello\nmap:\n######\n#....#\n#.1c..\n######\n");
	REQUIRE(room);
	CHECK(room->GetTitle() == "A Room");
	CHECK(room->GetSize() == glm::ivec2(6, 4));
	CHECK(room->GetNeighbor(Side::Right) == "next");
	CHECK(room->GetNeighbor(Side::Left).empty());
	CHECK(room->GetColor().g == 0.0f);
	REQUIRE(room->GetHints().size() == 1);
	CHECK(room->GetHints()[0].Text == "Hello");
	CHECK(room->GetHints()[0].Position == glm::vec2(2.5f, 1.0f));
	REQUIRE(room->Find('c'));
	CHECK(room->IsRock(0, 0));
	CHECK(room->IsRock(-5, 2)); // It goes on like at the edge.
	CHECK_FALSE(room->IsRock(9, 1));
	CHECK(room->GetEntrance(Side::Right) == glm::vec2(5.5f, 1.0f));
	CHECK_FALSE(room->GetEntrance(Side::Left));
}
