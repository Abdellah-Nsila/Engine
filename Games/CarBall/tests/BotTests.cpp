// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "MatchFixture.h"

using namespace CarBall;
using namespace Engine;

namespace
{

	// Every variant is a test of its own, so they can run at the same time.
	class BotFixture : public MatchFixture
	{
		public:
			void Play(int skill, int teamSize)
			{
				Start({ .TeamSize = teamSize, .HumanCount = 0, .Skill = skill, .Seconds = 60.0f, .Seed = 7 });

				const size_t count = m_Match->GetPlayers().size();
				double speed = 0.0;
				double slow = 0.0;
				double flipped = 0.0;
				double inGoal = 0.0;
				int steps = 0;
				Run(100.0f,
					[&]
					{
						if (m_Match->GetPhase() != Phase::Playing)
							return;
						steps++;
						REQUIRE(Field::GetSurface(GetBall()).Distance > 0.0f);
						for (size_t i = 0; i < count; i++)
						{
							if (GetCar(i).IsDemolished)
								continue;
							const glm::vec3 position = GetPosition(i);
							REQUIRE(Field::GetSurface(position).Distance > -0.3f);
							const float now = glm::length(GetBody(i).Velocity);
							speed += now;
							slow += now < 1.5f ? 1.0 : 0.0;
							flipped += GetCar(i).TouchesGround && !GetCar(i).IsOnGround ? 1.0 : 0.0;
							inGoal += std::abs(position.z) > Field::GoalLine ? 1.0 : 0.0;
						}
					});
				const double all = steps * static_cast<double>(count);
				MESSAGE(
					"skill ", skill, ", ", teamSize, " per team: ", m_Match->GetScore(Team::Blue), ":",
					m_Match->GetScore(Team::Orange), ", ", steps / 120, " s played, hits ",
					Count(MatchEvent::Kind::Hit), ", shots ", Count(MatchEvent::Kind::Shot), ", saves ",
					Count(MatchEvent::Kind::Save), ", bumps ", Count(MatchEvent::Kind::Bump), ", demolitions ",
					Count(MatchEvent::Kind::Demolition), ", pads ", Count(MatchEvent::Kind::SmallPad), "+",
					Count(MatchEvent::Kind::LargePad), ", speed ", speed / all, " m/s, slow ", 100.0 * slow / all,
					"%, on the roof ", 100.0 * flipped / all, "%, in a goal ", 100.0 * inGoal / all, "%");
				CHECK(Count(MatchEvent::Kind::Hit) > 15);
				CHECK(speed / all > 6.0);
				CHECK(slow / all < 0.2);
				CHECK(flipped / all < 0.05);
			}

			void Compare(int better, int worse, uint64_t matches)
			{
				int goals = 0;
				int against = 0;
				long hits = 0;
				for (uint64_t seed = 1; seed <= matches; seed++)
				{
					m_Events.clear();
					Start({ .TeamSize = 1, .HumanCount = 0, .Seconds = 100.0f, .Seed = seed });
					// Both sides of the field are fair.
					const size_t first = seed % 2;
					m_Match->GetPlayers()[first].Brain = Bot(better, seed);
					m_Match->GetPlayers()[1 - first].Brain = Bot(worse, seed + 100);
					Run(120.0f);
					goals += m_Match->GetPlayers()[first].Goals;
					against += m_Match->GetPlayers()[1 - first].Goals;
					hits += Count(MatchEvent::Kind::Hit);
				}
				MESSAGE("skill ", better, " against ", worse, ": ", goals, ":", against, " with ", hits, " hits");
				CHECK(goals > against);
			}
	};

}

TEST_CASE_FIXTURE(BotFixture, "Match: beginners play a real game")
{
	Play(0, 1);
}

TEST_CASE_FIXTURE(BotFixture, "Match: good bots play a real game")
{
	Play(1, 2);
}

TEST_CASE_FIXTURE(BotFixture, "Match: the best bots play a real game")
{
	Play(2, 3);
}

TEST_CASE_FIXTURE(BotFixture, "Match: good bots beat beginners")
{
	Compare(1, 0, 4);
}

// They are closer to each other: the best score only a few more goals. A few matches can end either way,
// and do so on another processor, which rounds a little differently. Optimized builds are fast enough to
// play so many that luck evens out.
TEST_CASE_FIXTURE(BotFixture, "Match: the best bots beat good ones")
{
#ifdef NDEBUG
	Compare(2, 1, 240);
#else
	Compare(2, 1, 12);
#endif
}
