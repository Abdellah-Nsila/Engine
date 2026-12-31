// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "World.h"

#include <doctest/doctest.h>
#include <glm/geometric.hpp>

#include <algorithm>
#include <map>

using namespace Engine;
using namespace Wickling;

namespace
{

	using Kind = WorldEvent::Kind;
	using Creature = CreatureComponent::Kind;

	static constexpr float Step = 1.0f / 120.0f;

	class WorldFixture
	{
		public:
			void Start(std::string_view room, Progress progress = {})
			{
				progress.Room = room;
				Game = CreateScope<World>(progress);
				Run(0.5f);
				Events.clear();
			}

			void Run(float seconds, const HeroControls& controls = {})
			{
				Game->SetControls(controls);
				for (float time = 0.0f; time < seconds - Step * 0.5f; time += Step)
				{
					Game->Update(Step);
					for (const WorldEvent& event : Game->TakeEvents())
						Events[event.Type]++;
				}
			}

			template <typename Condition>
			bool RunUntil(const Condition& condition, float seconds, const HeroControls& controls = {})
			{
				for (float time = 0.0f; time < seconds; time += Step)
				{
					if (condition())
						return true;
					Run(Step, controls);
				}
				return condition();
			}

			void PlaceAt(char letter, float aside = 0.0f)
			{
				const Room::Thing* const thing = Game->GetRoom().Find(letter);
				REQUIRE(thing);
				Game->PlaceHero(thing->Position + glm::vec2(aside, 0.0f));
			}

			// The closest one
			Entity FindCreature(Creature kind)
			{
				Entity closest;
				float best = 1000.0f;
				for (const Entity entity : Game->GetCreatures())
				{
					const float distance =
						glm::distance(glm::vec2(entity.GetTransform().Position), Game->GetHeroPosition());
					if (entity.Get<CreatureComponent>().Type != kind || distance >= best)
						continue;
					best = distance;
					closest = entity;
				}
				return closest;
			}

			Scope<World> Game;
			std::map<Kind, int> Events;
	};

}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: walking out of a room leads into the next one, and back")
{
	Start("hearth");
	CHECK(Game->GetRoom().GetName() == "hearth");
	Game->PlaceHero(Game->GetRoom().GetEntrance(Side::Right).value() - glm::vec2(2.0f, 0.0f));
	CHECK(RunUntil([&] { return Game->GetRoom().GetName() == "chimney"; }, 2.0f, { .Move = 1.0f }));
	CHECK(Events[Kind::RoomEntered] == 1);
	Run(1.0f);
	CHECK(Game->GetState() == World::State::Playing);
	CHECK(Game->GetHeroPosition().x > 1.0f);
	CHECK(Game->GetHeroPosition().x < 6.0f);
	CHECK(Game->GetProgress().Visited == std::vector<std::string>{ "hearth", "chimney" });
	CHECK(RunUntil([&] { return Game->GetRoom().GetName() == "hearth"; }, 3.0f, { .Move = -1.0f }));
	Run(1.0f);
	CHECK(Game->GetHeroPosition().x > 48.0f);
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: two strikes end a creeper and give wax")
{
	Start("hearth");
	PlaceAt('c', -1.6f);
	const Entity creeper = FindCreature(Creature::Creeper);
	REQUIRE(creeper);
	const auto strike = [&]
	{
		// It comes closer, and it is always the same distance.
		const float side = creeper.GetTransform().Position.x > Game->GetHeroPosition().x ? 1.0f : -1.0f;
		Run(0.02f, { .Move = side });
		Run(0.15f, { .Strike = true });
	};
	strike();
	CHECK(creeper.Get<CreatureComponent>().Life == 1);
	CHECK(Game->GetHero().Wax == doctest::Approx(HeroComponent::WaxPerHit));
	CHECK(creeper.Get<CreatureComponent>().Velocity.x > 0.0f); // It flies away from the hero.
	Run(0.3f);
	strike();
	CHECK(Events[Kind::Hit] == 2);
	CHECK(Events[Kind::Kill] == 1);
	CHECK(Game->GetCreatures().empty());
	CHECK(Events[Kind::Hurt] == 0);
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: creepers stay on their ground")
{
	Start("chimney");
	std::vector<float> heights;
	for (const Entity entity : Game->GetCreatures())
		heights.push_back(entity.GetTransform().Position.y);
	Game->PlaceHero({ 4.5f, 3.0f });
	// The hero cannot get hurt, so it watches all the time.
	for (int i = 0; i < 20; i++)
	{
		Game->GetHero().SafeLeft = 10.0f;
		Run(1.0f);
	}
	size_t i = 0;
	for (const Entity entity : Game->GetCreatures())
	{
		const float height = heights[i++];
		if (entity.Get<CreatureComponent>().Type == Creature::Creeper)
			CHECK(entity.GetTransform().Position.y == doctest::Approx(height).epsilon(0.01));
	}
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: thorns cost a flame and bring the hero back to safe ground")
{
	Start("hearth");
	Game->PlaceHero({ 21.0f, 3.0f });
	Run(0.2f);
	CHECK(RunUntil([&] { return Game->GetState() == World::State::Stumbling; }, 3.0f, { .Move = 1.0f }));
	CHECK(Game->GetHero().Life == HeroComponent::MaxLife - 1);
	Run(1.0f);
	CHECK(Game->GetState() == World::State::Playing);
	CHECK(Game->GetHeroPosition().x > 20.0f);
	CHECK(Game->GetHeroPosition().x < 24.0f);
	CHECK(Game->GetHero().IsOnGround);
	CHECK(Events[Kind::Thorns] == 1);
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: a strike downwards bounces off thorns")
{
	Start("hearth");
	Game->PlaceHero({ 26.0f, 2.9f });
	CHECK(RunUntil([&] { return Events[Kind::Clang] > 0; }, 1.0f, { .Look = -1.0f, .Strike = true }));
	CHECK(Game->GetHero().Velocity.y > 5.0f);
	CHECK(Game->GetHero().Life == HeroComponent::MaxLife);
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: the flare costs wax, and flies through creatures")
{
	Start("garden");
	Game->PlaceHero({ 28.8f, 6.0f });
	const Entity spitter = FindCreature(Creature::Spitter);
	REQUIRE(spitter);
	Run(0.05f, { .Heal = true }); // A tap, but without wax
	Run(0.05f);
	CHECK(Events[Kind::Cast] == 0);
	Game->GetHero().Wax = 0.5f;
	Run(0.02f, { .Move = 1.0f });
	Run(0.05f, { .Heal = true });
	Run(0.05f);
	CHECK(Events[Kind::Cast] == 1);
	CHECK(Game->GetHero().Wax == doctest::Approx(0.5f - HeroComponent::CastCost));
	Run(0.3f);
	CHECK(Events[Kind::Hit] == 1);
	CHECK(Events[Kind::Kill] == 1);
	Run(1.0f);
	CHECK(Events[Kind::FlareBurst] == 1);
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: moths follow, and spitters spit where the hero stands")
{
	Start("garden");
	Game->PlaceHero({ 15.5f, 4.0f });
	const Entity moth = FindCreature(Creature::Moth);
	REQUIRE(moth);
	CHECK(RunUntil([&] { return Events[Kind::Hurt] > 0; }, 6.0f));
	CHECK(moth.Get<CreatureComponent>().State == CreatureComponent::Mood::Follow);

	Start("garden");
	Game->PlaceHero({ 28.7f, 6.0f });
	CHECK(RunUntil([&] { return Events[Kind::Spit] > 0; }, 4.0f));
	CHECK(RunUntil([&] { return Events[Kind::Hurt] > 0; }, 3.0f));
	CHECK(Events[Kind::GlobBurst] >= 1);
	CHECK(Game->GetShots().empty());
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: a lantern heals and saves, and death returns to it")
{
	Start("garden");
	PlaceAt('L', 0.5f);
	Game->GetHero().Life = 2;
	Run(0.1f);
	CHECK(Game->GetUsable() == 'L');
	Run(0.1f, { .Look = 1.0f });
	CHECK(Events[Kind::Rest] == 1);
	CHECK(Game->GetHero().Life == HeroComponent::MaxLife);
	CHECK(Game->GetProgress().Room == "garden");

	Game->EnterRoom("hearth", {});
	Run(0.5f);
	Game->GetHero().Life = 1;
	Game->GetHero().Wax = 0.7f;
	PlaceAt('c');
	CHECK(RunUntil([&] { return Game->GetState() == World::State::Dying; }, 1.0f));
	CHECK(Events[Kind::Death] == 1);
	Run(3.0f);
	CHECK(Game->GetRoom().GetName() == "garden");
	CHECK(Game->GetHero().Life == HeroComponent::MaxLife);
	CHECK(Game->GetHero().Wax == 0.0f);
	CHECK(Game->GetProgress().Deaths == 1);
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: the wind is found once, and stays")
{
	Start("windhall");
	CHECK_FALSE(Game->GetHero().HasWind);
	PlaceAt('W');
	Run(0.1f);
	CHECK(Game->GetState() == World::State::Finding);
	CHECK(Game->GetHero().HasWind);
	Run(4.0f);
	CHECK(Game->GetState() == World::State::Playing);
	CHECK(Events[Kind::WindFound] == 1);
	Game->EnterRoom("bridge", Side::Left);
	CHECK(Game->GetHero().HasWind);
	CHECK(World(Game->GetProgress()).GetHero().HasWind);
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: the queen closes the gates, attacks, and leaves the way to the light")
{
	Start("throne", { .HasWind = true });
	Game->PlaceHero({ 9.0f, 3.0f });
	Run(0.5f);
	CHECK(Events[Kind::QueenWakes] == 0);
	CHECK(RunUntil([&] { return Events[Kind::QueenWakes] > 0; }, 3.0f, { .Move = 1.0f }));
	CHECK(Game->AreGatesClosed());
	Entity queen = Game->GetQueen();
	REQUIRE(queen);

	// A long fight. She uses everything that she can, and stays in her court.
	bool isInside = true;
	for (int i = 0; i < 60 * 4; i++)
	{
		Game->GetHero().SafeLeft = 10.0f;
		Run(0.25f, { .Move = i / 8 % 2 == 0 ? 1.0f : -1.0f });
		const glm::vec2 place = queen.GetTransform().Position;
		isInside &= place.x > 7.0f && place.x < 37.0f && place.y > 3.0f && place.y < 16.0f;
	}
	CHECK(isInside);
	CHECK(Events[Kind::QueenAttacks] >= 5);
	CHECK(Events[Kind::QueenLands] >= 2);
	CHECK(Events[Kind::Spit] >= 8);
	CHECK(Game->GetHeroPosition().x > 7.0f); // The gates hold.
	CHECK(Game->GetHeroPosition().x < 37.0f);

	queen.Get<CreatureComponent>().Life = 1;
	CHECK(RunUntil(
		[&]
		{
			Game->GetHero().SafeLeft = 10.0f;
			const float way = queen.GetTransform().Position.x - Game->GetHeroPosition().x;
			Game->SetControls(
				{ .Move = way < 0.0f ? -1.0f : 1.0f,
				  .Strike = Game->GetStateTime() * 2.0f - std::floor(Game->GetStateTime() * 2.0f) < 0.5f });
			Game->Update(Step);
			for (const WorldEvent& event : Game->TakeEvents())
				Events[event.Type]++;
			return Events[Kind::QueenDies] > 0;
		},
		60.0f));
	Run(3.0f);
	CHECK_FALSE(Game->AreGatesClosed());
	CHECK_FALSE(Game->GetQueen());
	CHECK(Game->GetProgress().IsQueenDead);

	PlaceAt('B');
	Run(0.1f);
	CHECK(Game->GetUsable() == 'B');
	Run(0.1f, { .Look = 1.0f });
	CHECK(Game->GetState() == World::State::Finished);
	CHECK(Game->GetProgress().IsFinished);
}

TEST_CASE_FIXTURE(WorldFixture, "Wickling world: a room that does not exist is an empty one")
{
	Start("nowhere");
	CHECK(Game->GetRoom().GetName() == "empty");
	Run(1.0f, { .Move = 1.0f });
	CHECK(Game->GetHero().IsOnGround);
}

// It walks away from dives, jumps over sweeps, and strikes when she is dazed. Nobody helps it with its life.
TEST_CASE_FIXTURE(WorldFixture, "Wickling world: somebody with patience wins against the queen")
{
	using Mood = CreatureComponent::Mood;
	int wins = 0;
	int fights = 0;
	for (; fights < 8 && wins == 0; fights++)
	{
		Start("throne", { .HasWind = true });
		Game->PlaceHero({ 15.0f + static_cast<float>(fights), 3.0f });
		float time = 0.0f;
		while (time < 150.0f && Events[Kind::QueenDies] == 0 && Events[Kind::Death] == 0)
		{
			const Entity queen = Game->GetQueen();
			time += Step;
			const CreatureComponent& creature = queen.Get<CreatureComponent>();
			const HeroComponent& hero = Game->GetHero();
			const glm::vec2 place = queen.GetTransform().Position;
			const glm::vec2 me = Game->GetHeroPosition();
			const float way = place.x - me.x;
			const float toQueen = way < 0.0f ? -1.0f : 1.0f;
			const bool isDive =
				creature.State == Mood::Attack || (creature.State == Mood::Aim && creature.Next == Mood::Attack);
			HeroControls controls;
			if (isDive)
				controls.Move = std::abs(way) < 6.0f ? (me.x > 33.0f ? -1.0f : me.x < 11.0f ? 1.0f : -toQueen) : 0.0f;
			else if (creature.State == Mood::Sweep)
				controls.Jump = std::abs(way) < 6.5f && way * static_cast<float>(creature.Direction) < 1.0f;
			else if (creature.State == Mood::Dazed)
			{
				controls.Move = std::abs(way) > 1.9f || hero.Direction != static_cast<int>(toQueen) ? toQueen : 0.0f;
				controls.Strike = std::abs(way) < 3.0f && std::fmod(time, 0.4f) < 0.2f;
			}
			else if (hero.Life < HeroComponent::MaxLife && hero.Wax >= HeroComponent::HealCost)
				controls.Heal = true;
			Game->SetControls(controls);
			Game->Update(Step);
			for (const WorldEvent& event : Game->TakeEvents())
				Events[event.Type]++;
		}
		wins += Events[Kind::QueenDies] > 0 ? 1 : 0;
	}
	CHECK(wins == 1);
}
