// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Creature.h"
#include "MoveBox.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

using namespace Engine;

namespace Wickling
{

	static constexpr float CreeperSpeed = 2.1f;
	static constexpr float MothSpeed = 4.6f;
	static constexpr float MothSight = 8.0f;
	static constexpr float SpitterSight = 11.0f;
	static constexpr float SpitPause = 2.3f;
	static constexpr float DiveSpeed = 19.0f;
	static constexpr float SweepSpeed = 15.0f;

	bool CanSee(const PhysicsWorld2D& physics, const glm::vec2& from, const glm::vec2& to)
	{
		const float distance = glm::distance(from, to);
		if (distance < 0.01f)
			return true;
		return !physics.CastRay(from, (to - from) / distance, distance, { .Groups = GetMask(Group::Rock) });
	}

	CreatureComponent CreatureComponent::Create(Kind kind, const glm::vec2& position)
	{
		CreatureComponent creature;
		creature.Type = kind;
		creature.Home = position;
		creature.Life = kind == Kind::Queen ? QueenLife : kind == Kind::Spitter ? 3 : 2;
		return creature;
	}

	glm::vec2 CreatureComponent::GetSize() const
	{
		switch (Type)
		{
			case Kind::Creeper: return { 1.0f, 0.6f };
			case Kind::Moth: return { 0.7f, 0.6f };
			case Kind::Spitter: return { 0.85f, 0.95f };
			case Kind::Queen: break;
		}
		return { 1.5f, 2.4f };
	}

	void CreatureComponent::SetMood(Mood mood)
	{
		State = mood;
		Time = 0.0f;
		Count = 0;
	}

	void CreatureComponent::Hit(int damage, const glm::vec2& direction)
	{
		Life = std::max(Life - damage, 0);
		TimeSinceHit = 0.0f;
		if (Type == Kind::Queen)
		{
			if (!IsAlive())
				SetMood(Mood::Dying);
			return;
		}
		PushLeft = 0.16f;
		if (Type == Kind::Moth)
			Velocity = direction * 9.0f;
		else if (Type == Kind::Creeper)
			Velocity.x = direction.x * 6.0f;
	}

	void CreatureComponent::Step(
		const PhysicsWorld2D& physics, glm::vec2& position, const glm::vec2& hero, float time, Random& random,
		std::vector<Spit>& spits)
	{
		Age += time;
		Time += time;
		TimeSinceHit += time;
		PushLeft = std::max(PushLeft - time, 0.0f);
		switch (Type)
		{
			case Kind::Creeper: StepCreeper(physics, position, time); break;
			case Kind::Moth: StepMoth(physics, position, hero, time); break;
			case Kind::Spitter: StepSpitter(physics, position, hero, spits); break;
			case Kind::Queen: StepQueen(physics, position, hero, time, random, spits); break;
		}
	}

	void CreatureComponent::StepCreeper(const PhysicsWorld2D& physics, glm::vec2& position, float time)
	{
		const glm::vec2 size = GetSize();
		if (PushLeft <= 0.0f)
			Velocity.x = static_cast<float>(Direction) * CreeperSpeed;
		Velocity.y -= 40.0f * time;
		// Its front foot must stay on something.
		const float side = Velocity.x < 0.0f ? -1.0f : 1.0f;
		const glm::vec2 foot = position + glm::vec2(side * size.x * 0.5f, -size.y * 0.5f + 0.1f);
		const bool hasGround =
			physics.CastRay(foot, { 0.0f, -1.0f }, 0.4f, { .Groups = GetMask(Group::Rock, Group::Ledge) }).has_value();
		if (!hasGround && std::abs(Velocity.y) < 1.0f)
		{
			Velocity.x = 0.0f;
			if (PushLeft <= 0.0f)
				Direction = -Direction;
		}
		const Touch touch = MoveBox(physics, position, size, Velocity, time);
		if (touch.Wall != 0 && PushLeft <= 0.0f)
			Direction = -touch.Wall;
	}

	void CreatureComponent::FlyTo(const glm::vec2& position, const glm::vec2& target, float speed, float time)
	{
		const glm::vec2 way = target - position;
		const float distance = glm::length(way);
		const glm::vec2 wanted = distance > 0.01f ? way / distance * std::min(speed, distance * 3.0f) : glm::vec2(0.0f);
		Velocity = glm::mix(Velocity, wanted, 1.0f - std::exp(-4.0f * time));
	}

	void CreatureComponent::StepMoth(
		const PhysicsWorld2D& physics, glm::vec2& position, const glm::vec2& hero, float time)
	{
		const float distance = glm::distance(position, hero);
		if (State == Mood::Calm && distance < MothSight && CanSee(physics, position, hero))
			SetMood(Mood::Follow);
		else if (State == Mood::Follow && distance > MothSight * 1.7f)
			SetMood(Mood::Calm);
		if (PushLeft <= 0.0f)
		{
			// It waits a moment when it sees the hero, so nobody is surprised.
			const bool isFollowing = State == Mood::Follow && Time > 0.35f;
			const glm::vec2 sway(std::sin(Age * 1.3f) * 0.9f, std::sin(Age * 2.9f) * 0.45f);
			FlyTo(
				position, isFollowing ? hero + glm::vec2(0.0f, 0.25f) : Home + sway, isFollowing ? MothSpeed : 1.6f,
				time);
			if (std::abs(Velocity.x) > 0.3f)
				Direction = Velocity.x < 0.0f ? -1 : 1;
		}
		MoveBox(physics, position, GetSize(), Velocity, time, false);
	}

	void CreatureComponent::StepSpitter(
		const PhysicsWorld2D& physics, const glm::vec2& position, const glm::vec2& hero, std::vector<Spit>& spits)
	{
		const glm::vec2 mouth = position + glm::vec2(0.0f, 0.55f);
		const glm::vec2 way = hero - mouth;
		Direction = way.x < 0.0f ? -1 : 1;
		if (State != Mood::Aim)
		{
			if (Time > SpitPause && glm::length(way) < SpitterSight && CanSee(physics, mouth, hero))
				SetMood(Mood::Aim);
			return;
		}
		if (Time < 0.45f)
			return;
		// A curve that ends where the hero is now
		const float flight = std::clamp(std::abs(way.x) / 7.0f, 0.55f, 1.2f);
		const glm::vec2 velocity(way.x / flight, way.y / flight + 0.5f * ShotComponent::GlobGravity * flight);
		spits.push_back({ mouth, velocity });
		SetMood(Mood::Calm);
	}

	void CreatureComponent::StepQueen(
		const PhysicsWorld2D& physics, glm::vec2& position, const glm::vec2& hero, float time, Random& random,
		std::vector<Spit>& spits)
	{
		const float haste = IsAngry() ? 1.35f : 1.0f;
		const float ground = Home.y - 6.0f; // Her center when she sits on the floor of her court
		switch (State)
		{
			case Mood::Calm: Velocity = { 0.0f, 0.0f }; return;
			case Mood::Wake:
				Velocity = { 0.0f, std::sin(Age * 5.0f) * 0.4f };
				if (Time > 1.7f)
					SetMood(Mood::Follow);
				break;
			case Mood::Follow:
			{
				const float side = std::sin(Age * 1.1f) * 4.5f;
				const glm::vec2 place(
					std::clamp(hero.x + side, Home.x - 11.0f, Home.x + 11.0f), Home.y + std::sin(Age * 2.2f) * 0.6f);
				FlyTo(position, place, 9.0f * haste, time);
				if (Time * haste < 1.5f)
					break;
				// Never the same thing twice
				const std::array<Mood, 3> attacks = { Mood::Attack, Mood::Sweep, Mood::Rain };
				Mood next = attacks[static_cast<size_t>(random.Range(0, 2))];
				if (next == Next)
					next = next == Mood::Attack ? Mood::Sweep : next == Mood::Sweep ? Mood::Rain : Mood::Attack;
				Next = next;
				SetMood(Mood::Aim);
				Target = { hero.x < Home.x ? Home.x + 11.5f : Home.x - 11.5f, ground + 0.5f };
				break;
			}
			case Mood::Aim:
				if (Next == Mood::Sweep)
				{
					FlyTo(position, Target, 16.0f * haste, time);
					Direction = Target.x > Home.x ? -1 : 1;
					if (glm::distance(position, Target) < 0.6f && Time > 0.8f / haste)
						SetMood(Mood::Sweep);
				}
				else
				{
					FlyTo(position, position + glm::vec2(0.0f, 1.0f), 2.0f, time);
					if (Time * haste > 0.6f)
					{
						SetMood(Next);
						const glm::vec2 way = glm::vec2(hero.x, ground) - position;
						Velocity = State == Mood::Attack ? glm::normalize(way) * DiveSpeed * haste : glm::vec2(0.0f);
					}
				}
				break;
			case Mood::Attack: break; // Straight on, until something stops her
			case Mood::Sweep:
				Velocity = { static_cast<float>(Direction) * SweepSpeed * haste * std::min(Time * 4.0f, 1.0f), 0.0f };
				if ((position.x - Home.x) * static_cast<float>(Direction) > 11.0f)
					SetMood(Mood::Follow);
				break;
			case Mood::Rain:
			{
				FlyTo(position, { Home.x + std::sin(Time * 2.0f) * 6.0f, Home.y }, 8.0f, time);
				const int amount = IsAngry() ? 12 : 8;
				if (Time > static_cast<float>(Count) * 0.16f && Count < amount)
				{
					Count++;
					spits.push_back(
						{ position - glm::vec2(0.0f, 0.8f), { random.Range(-8.0f, 8.0f), random.Range(1.0f, 6.0f) } });
				}
				if (Time > static_cast<float>(amount) * 0.16f + 0.4f)
					SetMood(Mood::Follow);
				break;
			}
			case Mood::Dazed:
				Velocity = { 0.0f, 0.0f };
				if (Time * haste > 1.2f)
					SetMood(Mood::Follow);
				break;
			case Mood::Dying: Velocity = { 0.0f, position.y > ground ? -1.2f : 0.0f }; break;
		}
		const Touch touch = MoveBox(physics, position, GetSize(), Velocity, time, false);
		if (State == Mood::Attack && (touch.Ground || touch.Wall != 0 || Time > 1.5f))
			SetMood(Mood::Dazed);
	}

}
