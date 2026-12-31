// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "MatchFixture.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

using namespace CarBall;
using namespace Engine;

// Two people who do nothing
static constexpr MatchOptions Quiet = { .TeamSize = 1, .HumanCount = 2 };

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
