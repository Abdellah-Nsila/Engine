// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Bot.h"
#include "Curve.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>

using namespace Engine;

namespace CarBall
{

	static glm::vec3 Flatten(const glm::vec3& vector)
	{
		return { vector.x, 0.0f, vector.z };
	}

	static glm::vec3 GetDirection(const glm::vec3& vector, const glm::vec3& otherwise)
	{
		const float length = glm::length(vector);
		return length > 0.001f ? vector / length : otherwise;
	}

	void Bot::Reset()
	{
		m_IsDodging = false;
		m_StuckTime = 0.0f;
		m_ReverseTime = 0.0f;
		m_TimeSinceDodge = 10.0f;
		m_TimeToChange = 0.0f;
	}

	float Bot::GetTravelTime(float distance, float speed, float boost)
	{
		const float highest = boost > 15.0f ? 21.0f : 14.0f;
		const float acceleration = boost > 15.0f ? 17.0f : 8.0f;
		const float start = std::clamp(speed, 1.0f, highest);
		const float time = (highest - start) / acceleration;
		const float way = (start + highest) * 0.5f * time;
		if (distance > way)
			return time + (distance - way) / highest;
		return (std::sqrt(start * start + 2.0f * acceleration * std::max(distance, 0.0f)) - start) / acceleration;
	}

	float Bot::GetTimeToBall(
		const CarComponent& car, const TransformComponent& place, const RigidBodyComponent& body,
		std::span<const BallState> ball)
	{
		const glm::vec3 forward = place.GetForward();
		for (size_t i = 0; i < ball.size(); i += 3)
		{
			const float time = static_cast<float>(i + 1) * PredictionStep;
			const glm::vec3 way = Flatten(ball[i].Position - place.Position);
			const float distance = glm::length(way);
			const float turn = std::acos(std::clamp(glm::dot(forward, GetDirection(way, forward)), -1.0f, 1.0f));
			const float need =
				GetTravelTime(distance - 1.5f, glm::dot(body.Velocity, forward), car.Boost) + turn * 0.35f;
			if (need <= time && ball[i].Position.y < 3.0f)
				return time;
		}
		return static_cast<float>(ball.size()) * PredictionStep + 1.0f;
	}

	CarControls Bot::Think(const BotView& view, float time)
	{
		m_TimeSinceDodge += time;
		m_TimeToChange -= time;
		if (m_TimeToChange <= 0.0f) // Nobody aims perfectly.
		{
			static constexpr std::array<float, 3> errors = { 0.60f, 0.16f, 0.04f };
			m_AimError = m_Random.Range(-1.0f, 1.0f) * errors[static_cast<size_t>(m_Skill)];
			m_TimeToChange = m_Random.Range(0.8f, 1.6f);
		}
		if (view.Ball.empty())
			return {};
		if (m_IsDodging)
			return Dodge(view, time);
		if (!view.Car.IsOnGround)
		{
			CarControls controls = Fly(view);
			m_JumpTimer += time;
			if (view.Car.TouchesGround && std::fmod(m_JumpTimer, 0.6f) < 0.1f)
				controls.Jump = true; // It lies on its roof.
			return controls;
		}
		m_JumpTimer = 0.0f;

		if (view.IsKickoff)
		{
			const glm::vec3 ball = view.Ball.front().Position;
			const glm::vec3 way = Flatten(ball - view.Place.Position);
			const float distance = glm::length(way);
			if (!view.IsFirst)
				return Drive(view, Defend(view), time);
			if (m_Skill > 0 && distance < 6.0f && view.Body.Velocity != glm::vec3(0.0f))
				StartDodge(ball, 0.05f);
			const glm::vec3 side(m_AimError * 1.5f, 0.0f, 0.0f);
			return Drive(view, { ball + side, 23.0f, m_Skill > 0 || distance > 20.0f }, time);
		}
		const bool isFirst = view.IsFirst || m_Skill == 0;
		return Drive(view, isFirst ? Attack(view) : Defend(view), time);
	}

	Bot::Goal Bot::Attack(const BotView& view)
	{
		const float side = GetSide(view.Car.Side);
		const glm::vec3 position = view.Place.Position;
		const glm::vec3 forward = view.Place.GetForward();
		const float speed = glm::dot(view.Body.Velocity, forward);
		static constexpr std::array<float, 3> heights = { 1.5f, 2.1f, 3.0f };
		const float highest = heights[static_cast<size_t>(m_Skill)];

		// The first moment at which it can be where the ball is
		glm::vec3 ball = view.Ball.back().Position;
		glm::vec3 direction(0.0f, 0.0f, -side);
		float time = static_cast<float>(view.Ball.size()) * PredictionStep;
		float distance = 0.0f;
		for (size_t i = 0; i < view.Ball.size(); i++)
		{
			const glm::vec3 place = view.Ball[i].Position;
			const float moment = static_cast<float>(i + 1) * PredictionStep;
			const bool isLast = i + 1 == view.Ball.size();
			if (place.y > highest && !isLast)
				continue;
			// Towards the closest part of the goal
			const glm::vec3 aim(std::clamp(place.x, -6.0f, 6.0f) * 0.6f, 0.0f, -side * (Field::HalfLength + 2.0f));
			const float angle = m_AimError;
			glm::vec3 wanted = GetDirection(Flatten(aim - place), direction);
			wanted = glm::angleAxis(angle, glm::vec3(0.0f, 1.0f, 0.0f)) * wanted;
			const glm::vec3 way = Flatten(place - wanted * 1.3f - position);
			const float length = glm::length(way);
			const glm::vec3 course = GetDirection(way, forward);
			const float turn = std::acos(std::clamp(glm::dot(forward, course), -1.0f, 1.0f));
			const float detour = (1.0f - glm::dot(course, wanted)) * std::min(length, 12.0f) * 0.4f;
			const float need = GetTravelTime(length + detour, speed, view.Car.Boost) + turn * 0.3f;
			if (need <= moment || isLast)
			{
				ball = place;
				direction = wanted;
				time = moment;
				distance = length;
				break;
			}
		}

		// Is the ball between me and my own goal? Then get behind it first.
		const float behind = side * (position.z - ball.z);
		const float ownGoal = Field::HalfLength - side * ball.z;
		if (behind < -1.0f && ownGoal < 70.0f)
		{
			const float post = ball.x > position.x ? -1.0f : 1.0f;
			glm::vec3 target(ball.x + post * 4.5f, 0.0f, ball.z + side * 7.0f);
			if (ownGoal < 25.0f)
				target = { std::clamp(ball.x * -0.5f, -5.0f, 5.0f), 0.0f, side * (Field::HalfLength - 3.0f) };
			target.z = std::clamp(target.z, -Field::HalfLength + 2.0f, Field::HalfLength - 2.0f);
			return { target, 23.0f, true };
		}

		const glm::vec3 toBall = GetDirection(Flatten(ball - position), forward);
		const float alignment = glm::dot(toBall, direction);
		glm::vec3 target = ball - direction * (1.2f + (1.0f - alignment) * 0.5f * std::min(distance, 18.0f));
		if (alignment < 0.0f)
		{
			glm::vec3 across(-direction.z, 0.0f, direction.x);
			if (glm::dot(position - ball, across) < 0.0f)
				across = -across;
			target = ball - direction * 6.0f + across * 4.0f;
		}
		target.y = 0.0f;

		Goal goal = { target, std::clamp(distance / std::max(time - 0.05f, 0.05f), 6.0f, 23.0f), true };
		if (alignment > 0.8f)
			goal.Speed = std::max(goal.Speed, distance < 12.0f ? 14.0f : 10.0f);

		// The last meters: jump into the ball.
		const BallState& now = view.Ball.front();
		const glm::vec3 way = now.Position - position;
		const float closing = glm::dot(view.Body.Velocity - now.Velocity, GetDirection(way, forward));
		const float timeToHit = (glm::length(way) - 1.5f) / std::max(closing, 0.1f);
		const bool isInFront = glm::dot(GetDirection(Flatten(way), forward), forward) > 0.9f;
		if (m_Skill > 0 && isInFront && closing > 5.0f && m_TimeSinceDodge > 1.5f && alignment > 0.6f)
		{
			const auto index = static_cast<size_t>(std::clamp(timeToHit / PredictionStep, 0.0f, 20.0f));
			const float height = view.Ball[std::min(index, view.Ball.size() - 1)].Position.y;
			const float rise = height < 1.5f ? 0.05f : height < 2.2f ? 0.12f : 0.2f;
			if (height < highest + 0.5f && timeToHit < rise + 0.14f)
				StartDodge(now.Position + direction * 2.0f, rise);
		}
		return goal;
	}

	// A pad that is almost on the way to a place far away
	const PadState* Bot::FindPadOnTheWay(const BotView& view, const glm::vec3& target)
	{
		const glm::vec2 position(view.Place.Position.x, view.Place.Position.z);
		const glm::vec2 way = glm::vec2(target.x, target.z) - position;
		const float distance = glm::length(way);
		if (distance < 10.0f || view.Car.Boost > 85.0f)
			return nullptr;
		const glm::vec2 direction = way / distance;
		const PadState* best = nullptr;
		float closest = distance - 5.0f;
		for (const PadState& pad : view.Pads)
		{
			const glm::vec2 toPad = pad.Position - position;
			const float ahead = glm::dot(toPad, direction);
			const float beside = glm::length(toPad - direction * ahead);
			if (ahead > 3.0f && ahead < closest && beside < ahead * (pad.IsLarge ? 0.4f : 0.22f) &&
				pad.TimeToReturn < ahead / 23.0f)
			{
				closest = ahead;
				best = &pad;
			}
		}
		return best;
	}

	// Between the ball and the own goal, with a full tank
	Bot::Goal Bot::Defend(const BotView& view)
	{
		const float side = GetSide(view.Car.Side);
		const glm::vec3 position = view.Place.Position;
		const glm::vec3 ball = view.Ball[std::min<size_t>(view.Ball.size() - 1, 20)].Position;
		if (view.Car.Boost < 60.0f)
		{
			const PadState* best = nullptr;
			float shortest = view.Car.Boost < 25.0f ? 45.0f : 28.0f;
			for (const PadState& pad : view.Pads)
			{
				if (pad.TimeToReturn > 0.8f || side * (pad.Position.y - ball.z) < -4.0f)
					continue; // Not on the wrong side of the ball
				const float distance =
					glm::distance(pad.Position, { position.x, position.z }) + (pad.IsLarge ? 0.0f : 14.0f);
				if (distance < shortest)
				{
					shortest = distance;
					best = &pad;
				}
			}
			if (best)
				return { { best->Position.x, 0.0f, best->Position.y }, 23.0f, false };
		}
		const float distance = std::clamp((side * Field::HalfLength - ball.z) * side * 0.55f, 5.0f, 30.0f);
		glm::vec3 target(ball.x * 0.45f, 0.0f, ball.z + side * distance);
		if (std::abs(target.z) > Field::HalfLength - 4.0f)
			target = { std::clamp(ball.x * 0.3f, -5.0f, 5.0f), 0.0f, side * (Field::HalfLength - 3.0f) };
		const float way = glm::distance(target, Flatten(position));
		if (way < 5.0f) // Look at the ball and roll.
			return { ball, 3.0f, false };
		return { target, std::clamp(way * 1.2f, 5.0f, 21.0f), way > 30.0f };
	}

	CarControls Bot::Drive(const BotView& view, const Goal& goal, float time)
	{
		static constexpr Curve<5> speedForRadius = {
			{ { { 2.5f, 5.0f }, { 4.25f, 10.0f }, { 6.37f, 14.0f }, { 9.26f, 18.0f }, { 11.36f, 23.0f } } }
		};
		const glm::vec3 position = view.Place.Position;
		glm::vec3 target = goal.Target;
		// Out of a goal through its opening, and not through a post
		if (std::abs(position.z) > Field::HalfLength - 1.0f && std::abs(target.z) < Field::HalfLength - 2.0f &&
			std::abs(position.x) < Field::GoalHalfWidth)
			target = { std::clamp(target.x, -6.0f, 6.0f), 0.0f, std::copysign(Field::HalfLength - 5.0f, position.z) };
		else if (const PadState* const pad = m_Skill > 0 ? FindPadOnTheWay(view, target) : nullptr)
			target = { pad->Position.x, 0.0f, pad->Position.y };

		const glm::vec3 local = glm::inverse(view.Place.Rotation) * (target - position);
		const float angle = std::atan2(local.x, -local.z);
		const float speed = glm::dot(view.Body.Velocity, view.Place.GetForward());
		CarControls controls;
		controls.Steer = std::clamp(angle * 2.8f, -1.0f, 1.0f);

		float wanted = goal.Speed;
		static constexpr std::array<float, 3> highestSpeeds = { 10.5f, 19.0f, 23.0f };
		wanted = std::min(wanted, highestSpeeds[static_cast<size_t>(m_Skill)]);
		const float distance = std::hypot(local.x, local.z);
		if (std::abs(angle) > 0.25f)
		{
			// The circle through the target
			const float radius = distance * distance / std::max(2.0f * std::abs(local.x), 0.1f);
			wanted = std::min(wanted, std::max(speedForRadius.Get(radius), 5.0f));
			controls.Drift = std::abs(angle) > 1.5f && speed > 9.0f && m_Skill > 0;
		}
		const float missing = wanted - speed;
		controls.Throttle = missing > 1.0f ? 1.0f : missing < -3.0f ? -1.0f : std::clamp(missing, 0.05f, 1.0f);
		controls.Boost = goal.MayBoost && m_Skill > 0 && std::abs(angle) < 0.25f && missing > 2.0f && speed < 22.5f &&
						 (wanted > 14.5f || missing > 5.0f);

		// Without boost, a flip is the fastest way to become faster.
		const float farAway = glm::distance(Flatten(position), Flatten(goal.Target));
		const float toBall = glm::distance(Flatten(position), Flatten(view.Ball.front().Position));
		if (m_Skill > 0 && !controls.Boost && std::abs(angle) < 0.1f && wanted > 18.0f && speed > 10.0f &&
			speed < 18.5f && farAway > 22.0f && toBall > 12.0f && m_TimeSinceDodge > 1.8f &&
			std::abs(position.x) < Field::HalfWidth - 4.0f)
			StartDodge(position + (target - position) * 10.0f, 0.12f); // Lower flips end on the roof.

		// Something is in the way.
		if (m_ReverseTime > 0.0f)
		{
			m_ReverseTime -= time;
			return { .Throttle = -1.0f, .Steer = -controls.Steer };
		}
		m_StuckTime = std::abs(speed) < 1.0f && controls.Throttle > 0.5f ? m_StuckTime + time : 0.0f;
		if (m_StuckTime > 1.0f)
		{
			m_StuckTime = 0.0f;
			m_ReverseTime = 0.7f;
		}
		return controls;
	}

	// Turns so that it lands on its wheels.
	CarControls Bot::Fly(const BotView& view)
	{
		const TransformComponent& place = view.Place;
		const glm::vec3 right = place.GetRight();
		const glm::vec3 up = place.GetUp();
		const glm::vec3 forward = place.GetForward();
		const Field::Surface surface = Field::GetSurface(place.Position);
		const glm::vec3 wantedUp = surface.Distance < 6.0f ? surface.Normal : glm::vec3(0.0f, 1.0f, 0.0f);
		glm::vec3 wantedForward = Flatten(view.Body.Velocity);
		wantedForward -= wantedUp * glm::dot(wantedForward, wantedUp);
		wantedForward = GetDirection(wantedForward, forward);

		const glm::vec3& turn = view.Body.AngularVelocity;
		const auto steer = [](float error, float speed, float strength, float damping)
		{ return std::clamp(error * strength - speed * damping, -1.0f, 1.0f); };
		CarControls controls;
		controls.Pitch = steer(glm::dot(wantedForward, up), glm::dot(turn, right), 3.5f, 0.75f);
		controls.Yaw = steer(glm::dot(wantedForward, right), -glm::dot(turn, up), 3.0f, 0.75f);
		controls.Roll = steer(glm::dot(wantedUp, right), glm::dot(turn, forward), 2.5f, 0.35f);
		if (glm::dot(wantedUp, up) < -0.2f && std::abs(controls.Roll) < 0.3f)
			controls.Roll = 1.0f; // Upside down, so any side is right.
		controls.Throttle = 1.0f;
		return controls;
	}

	void Bot::StartDodge(const glm::vec3& target, float holdTime)
	{
		m_IsDodging = true;
		m_DodgeClock = 0.0f;
		m_DodgeHold = holdTime;
		m_DodgeTarget = target;
		m_TimeSinceDodge = 0.0f;
	}

	CarControls Bot::Dodge(const BotView& view, float time)
	{
		m_DodgeClock += time;
		CarControls controls = { .Throttle = 1.0f };
		if (m_DodgeClock <= m_DodgeHold)
		{
			controls.Jump = true;
			return controls;
		}
		if (m_DodgeClock <= m_DodgeHold + 0.03f)
			return controls;
		const glm::vec3 local = glm::inverse(view.Place.Rotation) * (m_DodgeTarget - view.Place.Position);
		const glm::vec2 way = glm::normalize(glm::vec2(local.x, -local.z) + glm::vec2(0.0f, 0.001f));
		controls.Yaw = way.x;
		controls.Pitch = -way.y;
		controls.Jump = m_DodgeClock < m_DodgeHold + 0.08f;
		if (m_DodgeClock > m_DodgeHold + 0.65f || (view.Car.IsOnGround && m_DodgeClock > 0.3f))
			m_IsDodging = false;
		return controls;
	}

}
