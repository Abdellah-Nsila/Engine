// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Bot.h"

#include <string>
#include <vector>

namespace CarBall
{

	struct MatchOptions
	{
			int TeamSize = 1; // 1 to 3
			int HumanCount = 1; // 0 to 2. Bots take all other cars.
			bool AreHumansTogether = false; // Both in the blue team
			int Skill = 1; // Of the bots, from 0 to 2
			float Seconds = 300.0f;
			bool IsPractice = false; // Nobody else, no clock and endless boost
			bool HasAutopilot = false; // Bots drive the cars of the people too, for tests and pictures.
			uint64_t Seed = 1;
	};

	enum class Phase : uint8_t
	{
		Countdown,
		Playing,
		Goal, // After a goal, until the next kickoff
		Finished
	};

	struct Player
	{
			std::string Name;
			Team Side = Team::Blue;
			int Human = -1; // The number of the person, or -1 for a bot
			Engine::Entity Car;
			Bot Brain;

			float TimeToReturn = 0.0f; // After it was destroyed
			float TimeSinceBump = 10.0f;
			int LastHitStep = -10; // The step in which it last hit the ball

			int Goals = 0;
			int Shots = 0;
			int Saves = 0;
			int Demolitions = 0;
			[[nodiscard]] int GetPoints() const { return Goals * 100 + Saves * 50 + Shots * 20 + Demolitions * 25; }
	};

	// Something that players should see or hear
	struct MatchEvent
	{
			enum class Kind : uint8_t
			{
				Countdown, // Strength is the number.
				Start,
				Hit,
				Bounce,
				Goal,
				SmallPad,
				LargePad,
				Bump,
				Demolition,
				Return, // After a demolition
				Shot,
				Save,
				Overtime,
				Finished
			};

			Kind Type;
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			float Strength = 0.0f; // Mostly a speed in m/s
			int Player = -1;
			Team Side = Team::Blue;
	};

	// The rules of the game. It moves nothing that people see except for the cars and the ball, and
	// it knows nothing about pictures, sounds and buttons, so tests can play whole matches.
	class Match
	{
		public:
			// Creates the cars and the ball. The scene must already have a floor and walls.
			Match(Engine::Scene& scene, const MatchOptions& options);

			// Before every fixed update of the scene
			void Update(float time);

			// What a person wants, until the next call
			void SetControls(int human, const CarControls& controls);
			// Practice: a new ball at a place
			void PlaceBall(const glm::vec3& position, const glm::vec3& velocity);

			[[nodiscard]] const MatchOptions& GetOptions() const { return m_Options; }
			[[nodiscard]] Phase GetPhase() const { return m_Phase; }
			[[nodiscard]] float GetPhaseTime() const { return m_PhaseTime; }
			[[nodiscard]] float GetClock() const { return m_Clock; } // Counts up in overtime
			[[nodiscard]] bool IsOvertime() const { return m_IsOvertime; }
			[[nodiscard]] int GetScore(Team team) const { return m_Score[static_cast<size_t>(team)]; }
			[[nodiscard]] std::vector<Player>& GetPlayers() { return m_Players; }
			[[nodiscard]] const std::vector<Player>& GetPlayers() const { return m_Players; }
			[[nodiscard]] Engine::Entity GetBall() const { return m_Ball; }
			// Where the ball is, or where it exploded
			[[nodiscard]] glm::vec3 GetBallFocus() const;
			[[nodiscard]] bool HasBall() const { return m_HasBall; }
			[[nodiscard]] const std::array<PadState, Field::PadCount>& GetPads() const { return m_Pads; }
			[[nodiscard]] std::span<const BallState> GetPrediction() const { return m_Prediction; }
			// The one who shot the last goal, or -1
			[[nodiscard]] int GetScorer() const { return m_Scorer; }
			[[nodiscard]] float GetGoalSpeed() const { return m_GoalSpeed; }

			// Since the last call of this function
			[[nodiscard]] std::vector<MatchEvent> TakeEvents() { return std::exchange(m_Events, {}); }

		private:
			void StartKickoff();
			void SetPhase(Phase phase);
			void UpdatePhase(float time);
			void UpdatePrediction();
			void UpdateHits();
			void UpdateBumps(float time);
			void UpdatePads(float time);
			void UpdateReturns(float time);
			void CheckGoal();
			void ScoreGoal(Team team);
			void Finish();
			void Add(MatchEvent event) { m_Events.push_back(event); }
			[[nodiscard]] BotView CreateView(const Player& player) const;
			// The goal that the ball will fly into: 1 for blue, -1 for orange, 0 for none
			[[nodiscard]] int FindThreat() const;

			Engine::Scene& m_Scene;
			MatchOptions m_Options;
			Engine::Random m_Random;
			std::vector<Player> m_Players;
			std::array<CarControls, 2> m_HumanControls = {};
			Engine::Entity m_Ball;
			std::array<PadState, Field::PadCount> m_Pads = {};
			std::vector<BallState> m_Prediction;
			std::vector<MatchEvent> m_Events;

			Phase m_Phase = Phase::Countdown;
			float m_PhaseTime = 0.0f;
			float m_Clock = 0.0f;
			std::array<int, 2> m_Score = { 0, 0 };
			bool m_IsOvertime = false;
			bool m_IsKickoff = true; // Nobody has touched the ball yet.
			bool m_HasBall = true;
			int m_Step = 0;
			glm::vec3 m_BallFocus = { 0.0f, 0.0f, 0.0f };
			glm::vec3 m_LastBallVelocity = { 0.0f, 0.0f, 0.0f };

			std::array<int, 2> m_LastTouch = { -1, -1 }; // The last player of each team
			int m_LastPlayer = -1;
			int m_Scorer = -1;
			float m_GoalSpeed = 0.0f;
			int m_Threat = 0;
			int m_TouchToCheck = -1; // A touch that may turn out to be a shot or a save
	};

}
