// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Match.h"
#include "Curve.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

using namespace Engine;

namespace CarBall
{

	static constexpr float CountdownTime = 3.0f;
	static constexpr float GoalTime = 3.8f;
	static constexpr float ReturnTime = 3.0f;
	static constexpr int StepsPerPrediction = 6;
	static constexpr size_t PredictionLength = 120; // 4 seconds
	static constexpr float HiddenHeight = -60.0f; // For destroyed cars and the ball after a goal

	Match::Match(Scene& scene, const MatchOptions& options)
		: m_Scene(scene), m_Options(options), m_Random(options.Seed), m_Clock(options.Seconds)
	{
		SetUpPhysics(scene);
		m_Prediction.resize(PredictionLength);
		m_Ball = CreateBall(scene);

		static constexpr std::array<std::string_view, 10> names = { "Rusty",  "Sparks", "Piston", "Gizmo", "Turbine",
																	"Clutch", "Nitro",	"Bolt",	  "Axle",  "Diesel" };
		std::vector<std::string_view> freeNames(names.begin(), names.end());
		const int teamSize = m_Options.IsPractice ? 1 : std::clamp(m_Options.TeamSize, 1, 3);
		const int teamCount = m_Options.IsPractice ? 1 : 2;
		for (int team = 0; team < teamCount; team++)
			for (int i = 0; i < teamSize; i++)
			{
				Player player;
				player.Side = static_cast<Team>(team);
				if (m_Options.AreHumansTogether && teamSize > 1)
					player.Human = team == 0 && i < m_Options.HumanCount ? i : -1;
				else
					player.Human = i == 0 && team < m_Options.HumanCount ? team : -1;
				if (player.Human >= 0)
					player.Name = m_Options.HumanCount > 1 ? std::format("Player {}", player.Human + 1) : "You";
				else
				{
					const auto pick = static_cast<size_t>(m_Random.Range(0, static_cast<int>(freeNames.size()) - 1));
					player.Name = freeNames[pick];
					freeNames.erase(freeNames.begin() + static_cast<std::ptrdiff_t>(pick));
				}
				player.Brain = Bot(m_Options.Skill, options.Seed * 31 + static_cast<uint64_t>(m_Players.size()));
				player.Car = CreateCar(scene, player.Name, player.Side);
				player.Car.Get<CarComponent>().HasEndlessBoost = m_Options.IsPractice;
				m_Players.push_back(std::move(player));
			}
		for (size_t i = 0; i < m_Pads.size(); i++)
			m_Pads[i] = { Field::GetPads()[i].Position, Field::GetPads()[i].IsLarge, 0.0f };
		StartKickoff();
	}

	void Match::SetControls(int human, const CarControls& controls)
	{
		m_HumanControls[static_cast<size_t>(human)] = controls;
	}

	glm::vec3 Match::GetBallFocus() const
	{
		return m_HasBall ? glm::vec3(m_Ball.GetSmoothTransform()[3]) : m_BallFocus;
	}

	void Match::PlaceBall(const glm::vec3& position, const glm::vec3& velocity)
	{
		m_HasBall = true;
		m_Ball.Get<BallComponent>().Reset(m_Ball, position, velocity);
		m_LastBallVelocity = velocity;
		UpdatePrediction();
	}

	void Match::SetPhase(Phase phase)
	{
		m_Phase = phase;
		m_PhaseTime = 0.0f;
	}

	void Match::StartKickoff()
	{
		PlaceBall({ 0.0f, BallComponent::Radius, 0.0f }, glm::vec3(0.0f));
		m_IsKickoff = true;
		m_LastTouch = { -1, -1 };
		m_LastPlayer = -1;
		m_Threat = 0;
		m_TouchToCheck = -1;
		for (PadState& pad : m_Pads)
			pad.TimeToReturn = 0.0f;

		// Both teams start from the same places, seen from their side.
		std::array<size_t, 5> places = { 0, 1, 2, 3, 4 };
		for (size_t i = places.size() - 1; i > 0; i--)
			std::swap(places[i], places[static_cast<size_t>(m_Random.Range(0, static_cast<int>(i)))]);
		std::array<size_t, 2> next = { 0, 0 };
		for (Player& player : m_Players)
		{
			const Field::Place& place = Field::GetKickoffPlaces()[places[next[static_cast<size_t>(player.Side)]++]];
			const float side = GetSide(player.Side);
			const glm::vec2 position = place.Position * side;
			const glm::vec3 direction =
				place.LooksAtBall ? glm::vec3(-position.x, 0.0f, -position.y) : glm::vec3(0.0f, 0.0f, -side);
			player.Car.Get<CarComponent>().Reset(player.Car, position, direction, CarComponent::StartBoost);
			player.Car.Get<CarComponent>().IsFrozen = !m_Options.IsPractice;
			player.TimeToReturn = 0.0f;
			player.LastHitStep = m_Step - 10;
			player.Brain.Reset();
		}
		m_Ball.Get<BallComponent>().IsFrozen = !m_Options.IsPractice;
		SetPhase(m_Options.IsPractice ? Phase::Playing : Phase::Countdown);
	}

	BotView Match::CreateView(const Player& player) const
	{
		BotView view = { .Car = player.Car.Get<CarComponent>(),
						 .Place = player.Car.GetTransform(),
						 .Body = player.Car.Get<RigidBodyComponent>(),
						 .Ball = m_Prediction,
						 .Pads = m_Pads,
						 .IsKickoff = m_IsKickoff };
		const float own = Bot::GetTimeToBall(view.Car, view.Place, view.Body, m_Prediction);
		for (const Player& other : m_Players)
		{
			if (&other == &player || other.Side != player.Side || other.TimeToReturn > 0.0f)
				continue;
			const float time = Bot::GetTimeToBall(
				other.Car.Get<CarComponent>(), other.Car.GetTransform(), other.Car.Get<RigidBodyComponent>(),
				m_Prediction);
			if (time < own || (time == own && &other < &player))
				view.IsFirst = false;
		}
		return view;
	}

	void Match::Update(float time)
	{
		ENGINE_PROFILE_FUNCTION();
		m_Step++;
		UpdatePhase(time);
		UpdateReturns(time);
		if (m_Step % StepsPerPrediction == 0 && m_HasBall)
			UpdatePrediction();

		for (Player& player : m_Players)
		{
			CarComponent& car = player.Car.Get<CarComponent>();
			if (player.Human >= 0 && !m_Options.HasAutopilot)
				car.Controls = m_HumanControls[static_cast<size_t>(player.Human)];
			else if (m_Step % 2 == 0) // 60 decisions per second are enough.
				car.Controls =
					m_Phase == Phase::Playing ? player.Brain.Think(CreateView(player), time * 2.0f) : CarControls{};
			if (m_Phase == Phase::Finished)
				car.Controls = {};
			car.Step(player.Car, time);
		}
		m_Ball.Get<BallComponent>().Step(m_Ball);
		if (m_HasBall)
			UpdateHits();
		UpdateBumps(time);
		UpdatePads(time);
		if (m_HasBall)
			CheckGoal();

		// Nothing can leave the stadium, whatever happens.
		if (m_HasBall)
		{
			TransformComponent& ball = m_Ball.GetTransform();
			if (Field::GetSurface(ball.Position).Distance < -0.5f)
				ball.Position = Field::KeepInside(ball.Position, BallComponent::Radius);
		}
		for (Player& player : m_Players)
		{
			TransformComponent& place = player.Car.GetTransform();
			if (player.TimeToReturn <= 0.0f && Field::GetSurface(place.Position).Distance < -0.5f)
				place.Position = Field::KeepInside(place.Position, 0.5f);
		}
	}

	void Match::UpdatePhase(float time)
	{
		const float before = m_PhaseTime;
		m_PhaseTime += time;
		if (m_Phase == Phase::Countdown)
		{
			const float number = std::ceil(CountdownTime - before);
			if (number > 0.0f && (before == 0.0f || number != std::ceil(CountdownTime - before + time)))
				Add({ .Type = MatchEvent::Kind::Countdown, .Strength = number });
			if (m_PhaseTime < CountdownTime)
				return;
			for (Player& player : m_Players)
				player.Car.Get<CarComponent>().IsFrozen = false;
			m_Ball.Get<BallComponent>().IsFrozen = false;
			SetPhase(Phase::Playing);
			Add({ .Type = MatchEvent::Kind::Start });
		}
		else if (m_Phase == Phase::Playing && !m_Options.IsPractice)
		{
			if (m_IsOvertime)
			{
				m_Clock += time;
				return;
			}
			m_Clock = std::max(m_Clock - time, 0.0f);
			// The last attack may end. The match is over when the ball touches the ground.
			if (m_Clock > 0.0f || m_Ball.GetTransform().Position.y > BallComponent::Radius + 0.06f)
				return;
			Finish();
		}
		else if (m_Phase == Phase::Goal && m_PhaseTime >= GoalTime)
		{
			if (m_IsOvertime || (m_Clock <= 0.0f && !m_Options.IsPractice))
				Finish();
			else
				StartKickoff();
		}
	}

	void Match::Finish()
	{
		if (m_Score[0] == m_Score[1])
		{
			m_IsOvertime = true;
			m_Clock = 0.0f;
			Add({ .Type = MatchEvent::Kind::Overtime });
			StartKickoff();
			return;
		}
		SetPhase(Phase::Finished);
		Add({ .Type = MatchEvent::Kind::Finished, .Side = m_Score[0] > m_Score[1] ? Team::Blue : Team::Orange });
	}

	int Match::FindThreat() const
	{
		for (const BallState& state : m_Prediction)
		{
			if (std::abs(state.Position.z) > Field::GoalLine && std::abs(state.Position.x) < Field::GoalHalfWidth &&
				state.Position.y < Field::GoalHeight)
				return state.Position.z > 0.0f ? 1 : -1;
		}
		return 0;
	}

	void Match::UpdatePrediction()
	{
		const RigidBodyComponent& body = m_Ball.Get<RigidBodyComponent>();
		Predict({ m_Ball.GetTransform().Position, body.Velocity, body.AngularVelocity }, m_Prediction);

		const int threat = FindThreat();
		if (m_TouchToCheck >= 0 && m_Phase == Phase::Playing)
		{
			Player& player = m_Players[static_cast<size_t>(m_TouchToCheck)];
			const int own = static_cast<int>(GetSide(player.Side));
			const bool isSave = m_Threat == own && threat != own;
			const bool isShot = threat == -own && m_Threat != -own;
			if (isSave || isShot)
			{
				(isSave ? player.Saves : player.Shots)++;
				Add({ .Type = isSave ? MatchEvent::Kind::Save : MatchEvent::Kind::Shot,
					  .Position = m_Ball.GetTransform().Position,
					  .Player = m_TouchToCheck,
					  .Side = player.Side });
			}
		}
		m_TouchToCheck = -1;
		m_Threat = threat;
	}

	void Match::UpdateHits()
	{
		const RigidBodyComponent& ball = m_Ball.Get<RigidBodyComponent>();
		BallComponent& component = m_Ball.Get<BallComponent>();
		const glm::vec3 position = m_Ball.GetTransform().Position;

		// A bounce changes the speed at once.
		const Field::Surface surface = Field::GetSurface(position);
		const float bounce = glm::dot(ball.Velocity - m_LastBallVelocity, surface.Normal);
		if (surface.Distance < BallComponent::Radius + 0.1f && bounce > 2.5f)
			Add({ .Type = MatchEvent::Kind::Bounce,
				  .Position = position - surface.Normal * BallComponent::Radius,
				  .Strength = bounce / 1.6f });
		m_LastBallVelocity = ball.Velocity;

		if (component.IsFrozen)
			return;
		for (size_t i = 0; i < m_Players.size(); i++)
		{
			Player& player = m_Players[i];
			const TransformComponent& place = player.Car.GetTransform();
			if (GetDistanceToCar(position, place) > 0.02f)
				continue;
			const bool isNew = m_Step - player.LastHitStep > 12;
			if (m_Step - player.LastHitStep > 1)
			{
				const glm::vec3 speed = ball.Velocity - player.Car.Get<RigidBodyComponent>().Velocity;
				const glm::vec3 way = position - place.Position;
				component.AddedVelocity += GetExtraHit(way, speed, place.GetForward());
				player.LastHitStep = m_Step;
				if (isNew)
					Add({ .Type = MatchEvent::Kind::Hit,
						  .Position = position - glm::normalize(way) * BallComponent::Radius,
						  .Strength = glm::length(speed),
						  .Player = static_cast<int>(i),
						  .Side = player.Side });
			}
			if (isNew)
				m_TouchToCheck = static_cast<int>(i);
			m_LastTouch[static_cast<size_t>(player.Side)] = static_cast<int>(i);
			m_LastPlayer = static_cast<int>(i);
			m_IsKickoff = false;
		}
	}

	namespace
	{

		struct CarBox
		{
				glm::vec3 Center;
				glm::mat3 Axes;

				// Where it will be after the next step
				CarBox(const Player& player, float time)
				{
					const TransformComponent& place = player.Car.GetTransform();
					Axes = glm::mat3_cast(place.Rotation);
					Center = place.Position + Axes * CarComponent::BoxCenter +
							 player.Car.Get<RigidBodyComponent>().Velocity * time;
				}

				[[nodiscard]] float GetReach(const glm::vec3& direction) const
				{
					const glm::vec3 half = CarComponent::BoxSize * 0.5f;
					return std::abs(glm::dot(Axes[0], direction)) * half.x +
						   std::abs(glm::dot(Axes[1], direction)) * half.y +
						   std::abs(glm::dot(Axes[2], direction)) * half.z;
				}
		};

		// Two boxes are apart if one of these directions shows a gap between them.
		bool AreTouching(const CarBox& a, const CarBox& b)
		{
			const glm::vec3 way = b.Center - a.Center;
			const auto hasGap = [&](const glm::vec3& direction)
			{
				const float length = glm::length(direction);
				return length > 0.01f && std::abs(glm::dot(way, direction)) >
											 a.GetReach(direction) + b.GetReach(direction) + 0.03f * length;
			};
			for (int i = 0; i < 3; i++)
			{
				if (hasGap(a.Axes[i]) || hasGap(b.Axes[i]))
					return false;
				for (int j = 0; j < 3; j++)
					if (hasGap(glm::cross(a.Axes[i], b.Axes[j])))
						return false;
			}
			return true;
		}

	}

	void Match::UpdateBumps(float time)
	{
		static constexpr Curve<3> onGround = { { { { 0.0f, 0.0f }, { 14.0f, 11.0f }, { 22.0f, 15.3f } } } };
		static constexpr Curve<3> inAir = { { { { 0.0f, 0.0f }, { 14.0f, 13.9f }, { 22.0f, 19.45f } } } };
		static constexpr Curve<3> upwards = { { { { 0.0f, 0.0f }, { 14.0f, 2.78f }, { 22.0f, 4.17f } } } };
		for (Player& player : m_Players)
			player.TimeSinceBump += time;
		if (m_Phase == Phase::Countdown)
			return;
		for (size_t i = 0; i < m_Players.size(); i++)
			for (size_t j = 0; j < m_Players.size(); j++)
			{
				Player& player = m_Players[i];
				Player& other = m_Players[j];
				if (i == j || player.TimeToReturn > 0.0f || other.TimeToReturn > 0.0f || player.TimeSinceBump < 0.25f)
					continue;
				// The crash itself happens in the physics of the next step and slows both of them down. This
				// looks ahead, so it knows how fast they were.
				const TransformComponent& place = player.Car.GetTransform();
				const glm::vec3 way = other.Car.GetTransform().Position - place.Position;
				if (glm::dot(way, way) > 6.0f || !AreTouching(CarBox(player, time), CarBox(other, time)))
					continue;
				const glm::vec3 velocity = player.Car.Get<RigidBodyComponent>().Velocity;
				const float own = glm::length(velocity);
				if (own < 1.0f)
					continue;
				const glm::vec3 direction = velocity / own;
				const float speed = glm::dot(velocity, glm::normalize(way));
				if (speed <= std::max(glm::dot(other.Car.Get<RigidBodyComponent>().Velocity, direction), 0.0f))
					continue;
				// Only with the front of the car
				const glm::vec3 half = CarComponent::BoxSize * 0.5f;
				const glm::vec3 local = glm::inverse(place.Rotation) * way;
				const glm::vec3 closest =
					glm::clamp(local, CarComponent::BoxCenter - half, CarComponent::BoxCenter + half);
				if (closest.z > -0.645f)
					continue;

				player.TimeSinceBump = 0.0f;
				CarComponent& victim = other.Car.Get<CarComponent>();
				MatchEvent event = { .Type = MatchEvent::Kind::Bump,
									 .Position = other.Car.GetTransform().Position,
									 .Strength = speed,
									 .Player = static_cast<int>(i),
									 .Side = player.Side };
				if (player.Car.Get<CarComponent>().IsSupersonic && player.Side != other.Side)
				{
					event.Type = MatchEvent::Kind::Demolition;
					player.Demolitions++;
					victim.IsDemolished = true;
					other.TimeToReturn = ReturnTime;
					other.Car.GetTransform().Position = { static_cast<float>(j) * 3.0f, HiddenHeight, 0.0f };
				}
				else
				{
					const glm::vec3 up =
						victim.IsOnGround ? other.Car.GetTransform().GetUp() : glm::vec3(0.0f, 1.0f, 0.0f);
					victim.AddedVelocity +=
						direction * (victim.IsOnGround ? onGround : inAir).Get(speed) + up * upwards.Get(speed);
				}
				Add(event);
			}
	}

	void Match::UpdateReturns(float time)
	{
		for (size_t i = 0; i < m_Players.size(); i++)
		{
			Player& player = m_Players[i];
			if (player.TimeToReturn <= 0.0f)
				continue;
			player.TimeToReturn -= time;
			if (player.TimeToReturn > 0.0f)
				continue;
			player.TimeToReturn = 0.0f;
			const auto& places = Field::GetRespawnPlaces();
			const float side = GetSide(player.Side);
			const glm::vec2 position =
				places[static_cast<size_t>(m_Random.Range(0, static_cast<int>(places.size()) - 1))] * side;
			player.Car.Get<CarComponent>().Reset(player.Car, position, { 0.0f, 0.0f, -side }, CarComponent::StartBoost);
			player.Brain.Reset();
			Add({ .Type = MatchEvent::Kind::Return,
				  .Position = player.Car.GetTransform().Position,
				  .Player = static_cast<int>(i),
				  .Side = player.Side });
		}
	}

	void Match::UpdatePads(float time)
	{
		for (PadState& pad : m_Pads)
			pad.TimeToReturn = std::max(pad.TimeToReturn - time, 0.0f);
		for (size_t i = 0; i < m_Players.size(); i++)
		{
			CarComponent& car = m_Players[i].Car.Get<CarComponent>();
			if (car.Boost >= CarComponent::MaxBoost || car.IsDemolished || car.HasEndlessBoost)
				continue;
			const glm::vec3 position = m_Players[i].Car.GetTransform().Position;
			if (position.y > 0.95f)
				continue;
			for (PadState& pad : m_Pads)
			{
				const float radius = pad.IsLarge ? 2.08f : 1.44f;
				if (pad.TimeToReturn > 0.0f || glm::distance(pad.Position, { position.x, position.z }) > radius)
					continue;
				car.Boost = std::min(car.Boost + (pad.IsLarge ? 100.0f : 12.0f), CarComponent::MaxBoost);
				pad.TimeToReturn = pad.IsLarge ? 10.0f : 4.0f;
				Add({ .Type = pad.IsLarge ? MatchEvent::Kind::LargePad : MatchEvent::Kind::SmallPad,
					  .Position = { pad.Position.x, 0.3f, pad.Position.y },
					  .Player = static_cast<int>(i),
					  .Side = m_Players[i].Side });
				break;
			}
		}
	}

	void Match::CheckGoal()
	{
		const glm::vec3 position = m_Ball.GetTransform().Position;
		if (std::abs(position.z) > Field::GoalLine + BallComponent::Radius && m_Phase == Phase::Playing)
			ScoreGoal(position.z > 0.0f ? Team::Orange : Team::Blue);
	}

	void Match::ScoreGoal(Team team)
	{
		const glm::vec3 position = m_Ball.GetTransform().Position;
		m_Score[static_cast<size_t>(team)]++;
		m_GoalSpeed = glm::length(m_Ball.Get<RigidBodyComponent>().Velocity);
		m_Scorer = m_LastTouch[static_cast<size_t>(team)];
		if (m_Scorer >= 0)
			m_Players[static_cast<size_t>(m_Scorer)].Goals++;
		const int played = static_cast<int>(m_IsOvertime ? m_Options.Seconds + m_Clock : m_Options.Seconds - m_Clock);
		ENGINE_INFO(
			"Goal by {} after {}:{:02}. Blue {} : {} Orange",
			m_Scorer >= 0 ? m_Players[static_cast<size_t>(m_Scorer)].Name : "nobody", played / 60, played % 60,
			m_Score[0], m_Score[1]);
		m_BallFocus = position;
		m_HasBall = false;
		m_Ball.Get<BallComponent>().IsFrozen = true;
		m_Ball.GetTransform().Position.y = HiddenHeight;
		Add({ .Type = MatchEvent::Kind::Goal,
			  .Position = position,
			  .Strength = m_GoalSpeed,
			  .Player = m_Scorer,
			  .Side = team });

		// The explosion throws everybody away.
		for (Player& player : m_Players)
		{
			const glm::vec3 way = player.Car.GetTransform().Position - position;
			const float distance = glm::length(way);
			if (distance > 30.0f || player.TimeToReturn > 0.0f)
				continue;
			const float strength = 18.0f * (1.0f - distance / 30.0f);
			const glm::vec3 direction = distance > 0.1f ? way / distance : glm::vec3(0.0f, 1.0f, 0.0f);
			player.Car.Get<CarComponent>().AddedVelocity += (direction + glm::vec3(0.0f, 0.35f, 0.0f)) * strength;
		}
		SetPhase(Phase::Goal);
	}

}
