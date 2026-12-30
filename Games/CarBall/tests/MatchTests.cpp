#include "Match.h"
#include "Stadium.h"

#include "TestGraphics.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

using namespace CarBall;
using namespace Engine;

namespace
{

	constexpr float Step = 1.0f / 120.0f;

	// A match in the real stadium. Nobody watches it.
	class MatchFixture : public Tests::GraphicsFixture
	{
		public:
			void Start(const MatchOptions& options)
			{
				m_Match.reset();
				m_Scene = CreateScope<Scene>();
				REQUIRE(CreateStadium(*m_Scene));
				m_Match = CreateScope<Match>(*m_Scene, options);
			}

			void Run(float seconds, const std::function<void()>& check = {})
			{
				const int count = static_cast<int>(std::lround(seconds / Step));
				for (int i = 0; i < count; i++)
				{
					m_Match->Update(Step);
					m_Scene->FixedUpdate(Step);
					for (const MatchEvent& event : m_Match->TakeEvents())
						m_Events.push_back(event);
					if (check)
						check();
				}
			}

			// Without anybody in the way, and after the countdown
			void StartEmpty(const MatchOptions& options)
			{
				Start(options);
				Run(3.05f);
				for (size_t i = 0; i < m_Match->GetPlayers().size(); i++)
					Move(i, { 30.0f, static_cast<float>(i) * 4.0f - 10.0f }, { 0.0f, 0.0f, -1.0f });
			}

			void Move(size_t player, const glm::vec2& position, const glm::vec3& direction, float boost = 0.0f)
			{
				Entity car = m_Match->GetPlayers()[player].Car;
				car.Get<CarComponent>().Reset(car, position, direction, boost);
			}

			CarComponent& GetCar(size_t player) { return m_Match->GetPlayers()[player].Car.Get<CarComponent>(); }
			RigidBodyComponent& GetBody(size_t player)
			{
				return m_Match->GetPlayers()[player].Car.Get<RigidBodyComponent>();
			}
			glm::vec3 GetPosition(size_t player) { return m_Match->GetPlayers()[player].Car.GetTransform().Position; }
			glm::vec3 GetBall() { return m_Match->GetBall().GetTransform().Position; }

			long Count(MatchEvent::Kind type)
			{
				return std::ranges::count_if(m_Events, [&](const MatchEvent& event) { return event.Type == type; });
			}

			Scope<Scene> m_Scene;
			Scope<Match> m_Match;
			std::vector<MatchEvent> m_Events;
	};

	// Two people who do nothing
	constexpr MatchOptions Quiet = { .TeamSize = 1, .HumanCount = 2 };

}

TEST_CASE_FIXTURE(MatchFixture, "Match: everybody waits for the kickoff")
{
	Start({ .TeamSize = 3, .HumanCount = 1 });
	REQUIRE(m_Match->GetPlayers().size() == 6);
	CHECK(m_Match->GetPhase() == Phase::Countdown);
	std::array<glm::vec3, 6> places = {};
	for (size_t i = 0; i < 6; i++)
	{
		places[i] = GetPosition(i);
		const float side = GetSide(m_Match->GetPlayers()[i].Side);
		CHECK(places[i].z * side > 20.0f); // In its own half
		CHECK((m_Match->GetPlayers()[i].Human == 0) == (i == 0));
		// The other team starts from the same places.
		if (i < 3)
			CHECK(glm::length(places[i] * glm::vec3(-1.0f, 1.0f, -1.0f) - GetPosition(i + 3)) < 0.01f);
	}
	GetCar(0).Controls.Boost = true;
	Run(2.9f);
	for (size_t i = 0; i < 6; i++)
		CHECK(glm::length(places[i] - GetPosition(i)) < 0.05f);
	CHECK(m_Match->GetClock() == 300.0f);
	CHECK(Count(MatchEvent::Kind::Countdown) == 3);
	CHECK(Count(MatchEvent::Kind::Start) == 0);

	Run(3.0f);
	CHECK(m_Match->GetPhase() == Phase::Playing);
	CHECK(Count(MatchEvent::Kind::Start) == 1);
	CHECK(m_Match->GetClock() < 297.5f);
	CHECK(Count(MatchEvent::Kind::Hit) > 0); // The bots drive to the ball.
}

TEST_CASE_FIXTURE(MatchFixture, "Match: a goal counts, and everybody returns to the kickoff")
{
	StartEmpty(Quiet);
	// Player 0 touches the ball last, and then it flies into the goal of orange.
	Move(0, { 0.0f, -36.5f }, { 0.0f, 0.0f, -1.0f });
	GetBody(0).Velocity = { 0.0f, 0.0f, -14.0f };
	m_Match->PlaceBall({ 0.0f, 0.93f, -40.0f }, { 0.0f, 0.0f, 0.0f });
	m_Events.clear();
	Run(2.0f);
	CHECK(m_Match->GetScore(Team::Blue) == 1);
	CHECK(m_Match->GetScore(Team::Orange) == 0);
	CHECK(m_Match->GetPhase() == Phase::Goal);
	CHECK(m_Match->GetScorer() == 0);
	CHECK(m_Match->GetPlayers()[0].Goals == 1);
	CHECK(m_Match->GetPlayers()[0].Shots == 1);
	CHECK(m_Match->GetPlayers()[0].GetPoints() == 120);
	CHECK(m_Match->GetGoalSpeed() > 10.0f);
	CHECK_FALSE(m_Match->HasBall());
	CHECK(Count(MatchEvent::Kind::Goal) == 1);
	const float clock = m_Match->GetClock();
	Run(4.0f);
	CHECK(m_Match->GetPhase() == Phase::Countdown);
	CHECK(m_Match->HasBall());
	CHECK(glm::length(GetBall() - glm::vec3(0.0f, BallComponent::Radius, 0.0f)) < 0.05f);
	CHECK(m_Match->GetClock() == clock); // It stands still between goals.
	CHECK(GetCar(0).Boost == doctest::Approx(CarComponent::StartBoost));
}

TEST_CASE_FIXTURE(MatchFixture, "Match: a goal needs the whole ball, inside the frame")
{
	StartEmpty(Quiet);
	m_Match->PlaceBall({ 0.0f, 0.93f, 51.24f }, glm::vec3(0.0f)); // On the line
	Run(0.5f);
	CHECK(m_Match->GetPhase() == Phase::Playing);
	// Against the crossbar and against a post: they are walls.
	m_Match->PlaceBall({ 0.0f, 7.6f, 47.0f }, { 0.0f, 1.0f, 25.0f });
	Run(0.5f);
	CHECK(m_Match->GetPhase() == Phase::Playing);
	CHECK(GetBall().z < 50.4f);
	m_Match->PlaceBall({ 10.3f, 3.0f, 47.0f }, { 0.0f, 1.0f, 25.0f });
	Run(0.5f);
	CHECK(m_Match->GetPhase() == Phase::Playing);
	CHECK(GetBall().z < 50.4f);
	m_Match->PlaceBall({ 7.5f, 5.0f, 47.0f }, { 0.0f, 1.0f, 25.0f }); // Just inside
	Run(0.5f);
	CHECK(m_Match->GetPhase() == Phase::Goal);
	CHECK(m_Match->GetScore(Team::Orange) == 1);
	CHECK(m_Match->GetScorer() == -1); // Nobody has touched it.
}

TEST_CASE_FIXTURE(MatchFixture, "Match: pads fill the tank and come back later")
{
	StartEmpty(Quiet);
	const auto& pads = m_Match->GetPads();
	const auto small = std::ranges::find_if(pads, [](const PadState& pad) { return !pad.IsLarge; });
	const auto large = std::ranges::find_if(pads, [](const PadState& pad) { return pad.IsLarge; });
	CHECK(std::ranges::count_if(pads, [](const PadState& pad) { return pad.IsLarge; }) == 6);

	Move(0, small->Position, { 0.0f, 0.0f, -1.0f });
	Run(0.1f);
	CHECK(GetCar(0).Boost == doctest::Approx(12.0f));
	CHECK(small->TimeToReturn > 3.8f);
	Run(2.0f);
	CHECK(GetCar(0).Boost == doctest::Approx(12.0f));
	Run(2.1f);
	CHECK(GetCar(0).Boost == doctest::Approx(24.0f));
	CHECK(Count(MatchEvent::Kind::SmallPad) == 2);

	Move(0, large->Position, { 0.0f, 0.0f, -1.0f });
	Run(0.1f);
	CHECK(GetCar(0).Boost == doctest::Approx(100.0f));
	CHECK(large->TimeToReturn > 9.8f);
	// A full tank leaves the pad for others.
	Move(1, small->Position, { 0.0f, 0.0f, -1.0f }, 100.0f);
	Run(4.5f);
	CHECK(small->TimeToReturn == 0.0f);
}

TEST_CASE_FIXTURE(MatchFixture, "Match: fast cars push others, and the fastest destroy opponents")
{
	StartEmpty(Quiet);
	Move(0, { 0.0f, 30.0f }, { 0.0f, 0.0f, -1.0f });
	Move(1, { 0.0f, 26.0f }, { 1.0f, 0.0f, 0.0f });
	GetBody(0).Velocity = { 0.0f, 0.0f, -14.0f };
	Run(0.5f);
	CHECK(Count(MatchEvent::Kind::Bump) == 1);
	CHECK(Count(MatchEvent::Kind::Demolition) == 0);
	CHECK(GetBody(1).Velocity.z < -9.0f);

	m_Events.clear();
	Move(0, { 0.0f, 30.0f }, { 0.0f, 0.0f, -1.0f }, 100.0f);
	Move(1, { 0.0f, 22.0f }, { 1.0f, 0.0f, 0.0f });
	GetBody(0).Velocity = { 0.0f, 0.0f, -22.8f };
	m_Match->SetControls(0, { .Throttle = 1.0f, .Boost = true });
	Run(0.5f);
	CHECK(Count(MatchEvent::Kind::Demolition) == 1);
	CHECK(GetCar(1).IsDemolished);
	CHECK(m_Match->GetPlayers()[0].Demolitions == 1);
	CHECK(GetPosition(1).y < -10.0f); // Out of sight
	m_Match->SetControls(0, {});
	Run(3.0f);
	CHECK_FALSE(GetCar(1).IsDemolished);
	CHECK(Count(MatchEvent::Kind::Return) == 1);
	CHECK(GetPosition(1).z < -40.0f); // In front of its own goal
	CHECK(GetCar(1).IsOnGround);
}

TEST_CASE_FIXTURE(MatchFixture, "Match: a draw continues until the next goal")
{
	MatchOptions options = Quiet;
	options.Seconds = 1.0f;
	StartEmpty(options);
	m_Match->PlaceBall({ 0.0f, 12.0f, 0.0f }, { 0.0f, 3.0f, 0.0f });
	Run(1.5f);
	CHECK(m_Match->GetClock() == 0.0f);
	CHECK(m_Match->GetPhase() == Phase::Playing); // The ball is still in the air.
	Run(2.0f);
	CHECK(m_Match->IsOvertime());
	CHECK(m_Match->GetPhase() == Phase::Countdown);
	CHECK(Count(MatchEvent::Kind::Overtime) == 1);
	Run(4.0f);
	CHECK(m_Match->GetPhase() == Phase::Playing);
	CHECK(m_Match->GetClock() > 1.0f); // It counts up now.
	m_Match->PlaceBall({ 0.0f, 3.0f, 45.0f }, { 0.0f, 1.0f, 20.0f });
	Run(5.0f);
	CHECK(m_Match->GetPhase() == Phase::Finished);
	CHECK(m_Match->GetScore(Team::Orange) == 1);
	CHECK(Count(MatchEvent::Kind::Finished) == 1);
	Run(5.0f);
	CHECK(m_Match->GetPhase() == Phase::Finished);
}

TEST_CASE_FIXTURE(MatchFixture, "Match: practice has no clock and no opponents")
{
	Start({ .IsPractice = true });
	REQUIRE(m_Match->GetPlayers().size() == 1);
	CHECK(m_Match->GetPhase() == Phase::Playing);
	m_Match->SetControls(0, { .Throttle = 1.0f, .Boost = true });
	Run(1.0f);
	CHECK(GetCar(0).Boost == doctest::Approx(CarComponent::StartBoost));
	CHECK(m_Match->GetClock() == 300.0f);
	m_Match->PlaceBall({ 0.0f, 3.0f, -45.0f }, { 0.0f, 1.0f, -20.0f });
	Run(1.0f);
	CHECK(m_Match->GetPhase() == Phase::Goal);
	Run(4.0f);
	CHECK(m_Match->GetPhase() == Phase::Playing);
}

TEST_CASE_FIXTURE(MatchFixture, "Match: bots play a real game")
{
	int skill = 0;
	int teamSize = 1;
	SUBCASE("beginners") {}
	SUBCASE("good ones")
	{
		skill = 1;
		teamSize = 2;
	}
	SUBCASE("the best")
	{
		skill = 2;
		teamSize = 3;
	}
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
		m_Match->GetScore(Team::Orange), ", ", steps / 120, " s played, hits ", Count(MatchEvent::Kind::Hit),
		", shots ", Count(MatchEvent::Kind::Shot), ", saves ", Count(MatchEvent::Kind::Save), ", bumps ",
		Count(MatchEvent::Kind::Bump), ", demolitions ", Count(MatchEvent::Kind::Demolition), ", pads ",
		Count(MatchEvent::Kind::SmallPad), "+", Count(MatchEvent::Kind::LargePad), ", speed ", speed / all,
		" m/s, slow ", 100.0 * slow / all, "%, on the roof ", 100.0 * flipped / all, "%, in a goal ",
		100.0 * inGoal / all, "%");
	CHECK(Count(MatchEvent::Kind::Hit) > 15);
	CHECK(speed / all > 6.0);
	CHECK(slow / all < 0.2);
	CHECK(flipped / all < 0.05);
}

TEST_CASE_FIXTURE(MatchFixture, "Match: better bots win")
{
	int better = 1;
	int worse = 0;
	uint64_t matches = 4;
	SUBCASE("good ones against beginners") {}
	SUBCASE("the best against good ones")
	{
		better = 2;
		worse = 1;
		matches = 12; // They are closer to each other, so luck needs more matches to even out.
	}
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
