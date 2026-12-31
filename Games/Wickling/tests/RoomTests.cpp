// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Hero.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_set>

using namespace Engine;
using namespace Wickling;

namespace
{

	static constexpr float Step = 1.0f / 120.0f;

	struct Goal
	{
			glm::vec2 Min;
			glm::vec2 Max;
	};

	// Tries everything that a player could do, with the real motion of the hero, until it reaches the goal.
	// What is closest to the goal comes first. Touching thorns is not allowed. Strikes and creatures play no role.
	class Search
	{
		public:
			explicit Search(std::string_view name) : m_Room(Room::Load(name))
			{
				REQUIRE(m_Room);
				m_Room->CreateColliders(m_Scene);
				m_Scene.FixedUpdate(Step);
			}

			[[nodiscard]] const Room& GetRoom() const { return *m_Room; }

			[[nodiscard]] Goal GetExit(Side side) const
			{
				const glm::vec2 place = m_Room->GetEntrance(side).value();
				return { place - glm::vec2(0.5f, 0.0f), place + glm::vec2(0.5f, 3.0f) };
			}

			// To prove that something is impossible, it has to try everything. The area keeps that short.
			[[nodiscard]] bool CanReach(
				const glm::vec2& feet, const Goal& goal, bool hasWind,
				const Goal& area = { { -10.0f, -10.0f }, { 200.0f, 200.0f } })
			{
				const std::vector<int> ways = GetWays(goal);
				struct Moment
				{
						HeroComponent Hero;
						glm::vec2 Position;
						int Way = 0;

						bool operator<(const Moment& other) const { return Way > other.Way; }
				};
				std::priority_queue<Moment> open;
				std::unordered_set<uint64_t> known;
				Moment start = { .Hero = {}, .Position = feet + glm::vec2(0.0f, HeroComponent::Size.y * 0.5f) };
				start.Hero.HasWind = hasWind;
				open.push(start);
				const PhysicsWorld2D& physics = m_Scene.GetPhysics2D();
				while (!open.empty())
				{
					const Moment moment = open.top();
					open.pop();
					for (int action = 0; action < 12; action++)
					{
						HeroControls controls;
						controls.Move = static_cast<float>(action % 3 - 1);
						controls.Jump = action / 3 % 2 == 1;
						controls.Dash = action / 6 == 1;
						if (controls.Dash && !hasWind)
							continue;
						Moment next = moment;
						bool isHurt = false;
						// A new press needs a moment without the button.
						HeroControls before = controls;
						before.Jump = controls.Jump && next.Hero.Velocity.y > 0.0f;
						before.Dash = false;
						next.Hero.Step(physics, next.Position, before, Step);
						for (int i = 0; i < 13 && !isHurt; i++)
						{
							next.Hero.Step(physics, next.Position, controls, Step);
							isHurt = i % 4 == 0 &&
									 !physics
										  .FindInBox(
											  next.Position, HeroComponent::Size, { .Groups = GetMask(Group::Thorns) })
										  .empty();
						}
						if (isHurt)
							continue;
						const glm::vec2 place = next.Position - glm::vec2(0.0f, HeroComponent::Size.y * 0.5f);
						if (place.x > goal.Min.x && place.x < goal.Max.x && place.y > goal.Min.y - 0.1f &&
							place.y < goal.Max.y)
							return true;
						const bool isInArea = place.x > area.Min.x && place.x < area.Max.x && place.y > area.Min.y &&
											  place.y < area.Max.y;
						if (!isInArea || !known.insert(GetKey(next.Hero, next.Position)).second)
							continue;
						const glm::ivec2 size = m_Room->GetSize();
						const int x = std::clamp(static_cast<int>(next.Position.x), 0, size.x - 1);
						const int y = std::clamp(static_cast<int>(next.Position.y), 0, size.y - 1);
						next.Way = ways[size_t(y * size.x + x)];
						open.push(next);
					}
				}
				return false;
			}

		private:
			// How many fields it is from everywhere to the goal, for something that can fly
			[[nodiscard]] std::vector<int> GetWays(const Goal& goal) const
			{
				const glm::ivec2 size = m_Room->GetSize();
				std::vector<int> ways(size_t(size.x * size.y), 100000);
				std::queue<glm::ivec2> open;
				const glm::ivec2 start = (goal.Min + goal.Max) * 0.5f;
				ways[size_t(start.y * size.x + start.x)] = 0;
				open.push(start);
				while (!open.empty())
				{
					const glm::ivec2 field = open.front();
					open.pop();
					for (const glm::ivec2 step :
						 { glm::ivec2(1, 0), glm::ivec2(-1, 0), glm::ivec2(0, 1), glm::ivec2(0, -1) })
					{
						const glm::ivec2 next = field + step;
						if (next.x < 0 || next.y < 0 || next.x >= size.x || next.y >= size.y ||
							m_Room->IsRock(next.x, next.y))
							continue;
						int& way = ways[size_t(next.y * size.x + next.x)];
						if (way < 100000)
							continue;
						way = ways[size_t(field.y * size.x + field.x)] + 1;
						open.push(next);
					}
				}
				return ways;
			}

			// Two moments with the same key are the same for the search.
			static uint64_t GetKey(const HeroComponent& hero, const glm::vec2& position)
			{
				const auto part = [](float value, float size)
				{ return static_cast<uint64_t>(std::floor(value / size) + 64.0f); };
				uint64_t key = part(position.x, 0.25f);
				key = key * 1024 + part(position.y, 0.25f);
				key = key * 256 + part(hero.Velocity.y, 4.0f);
				key = key * 256 + part(hero.Velocity.x, 3.0f);
				return key * 4 + (hero.IsOnGround ? 1 : 0) + (hero.DashLeft > 0.0f ? 2 : 0);
			}

			std::optional<Room> m_Room;
			Scene m_Scene;
	};

	void CheckBothWays(std::string_view name, bool hasWind)
	{
		Search search(name);
		const glm::vec2 left = search.GetRoom().GetEntrance(Side::Left).value();
		const glm::vec2 right = search.GetRoom().GetEntrance(Side::Right).value();
		CHECK(search.CanReach(left, search.GetExit(Side::Right), hasWind));
		CHECK(search.CanReach(right, search.GetExit(Side::Left), hasWind));
	}

	Goal GetGoal(const Room& room, char letter)
	{
		const Room::Thing* const thing = room.Find(letter);
		REQUIRE(thing);
		return { thing->Position - glm::vec2(1.0f, 0.5f), thing->Position + glm::vec2(1.0f, 1.0f) };
	}

}

TEST_CASE("Wickling rooms: the neighbors know each other")
{
	static constexpr std::array<std::string_view, 6> names = { "hearth",   "chimney", "garden",
															   "windhall", "bridge",  "throne" };
	std::string next = "hearth";
	for (size_t i = 0; i < names.size(); i++)
	{
		REQUIRE(next == names[i]);
		const std::optional<Room> room = Room::Load(names[i]);
		REQUIRE(room);
		CHECK_FALSE(room->GetTitle().empty());
		CHECK(room->GetNeighbor(Side::Left) == (i == 0 ? "" : names[i - 1]));
		CHECK(room->GetEntrance(Side::Left).has_value() == (i > 0));
		next = room->GetNeighbor(Side::Right);
	}
	CHECK(next.empty());
}

TEST_CASE("Wickling rooms: the hearth has a way out, with every place on it")
{
	Search search("hearth");
	const glm::vec2 start = search.GetRoom().Find('@')->Position;
	CHECK(search.CanReach(start, search.GetExit(Side::Right), false));
}

TEST_CASE("Wickling rooms: the chimney can be crossed in both directions")
{
	CheckBothWays("chimney", false);
}

TEST_CASE("Wickling rooms: the garden can be crossed in both directions")
{
	CheckBothWays("garden", false);
}

TEST_CASE("Wickling rooms: the hall of winds needs the wind, and gives it")
{
	Search search("windhall");
	const glm::vec2 left = search.GetRoom().GetEntrance(Side::Left).value();
	const Room::Thing* const wind = search.GetRoom().Find('W');
	REQUIRE(wind);
	CHECK(search.CanReach(left, GetGoal(search.GetRoom(), 'W'), false));
	// The low way with the thorns, from its start to its end
	const Goal behind = { { 35.0f, 12.9f }, { 38.0f, 15.0f } };
	const Goal lowWay = { { 24.0f, 12.0f }, { 40.0f, 16.0f } };
	CHECK_FALSE(search.CanReach({ 26.5f, 13.0f }, behind, false, lowWay));
	CHECK(search.CanReach({ 26.5f, 13.0f }, behind, true, lowWay));
	CHECK(search.CanReach(wind->Position, search.GetExit(Side::Left), false)); // Nobody gets stuck.
	CHECK(search.CanReach(wind->Position, search.GetExit(Side::Right), true));
}

TEST_CASE("Wickling rooms: the way back through the hall of winds is free")
{
	Search search("windhall");
	const glm::vec2 right = search.GetRoom().GetEntrance(Side::Right).value();
	CHECK(search.CanReach(right, search.GetExit(Side::Left), true));
}

TEST_CASE("Wickling rooms: the bridge can be crossed in both directions")
{
	CheckBothWays("bridge", true);
}

TEST_CASE("Wickling rooms: the court of the queen leads to the great light")
{
	Search search("throne");
	const glm::vec2 left = search.GetRoom().GetEntrance(Side::Left).value();
	CHECK(search.CanReach(left, GetGoal(search.GetRoom(), 'B'), true));
}
