// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Hero.h"

#include <Engine/Core/Random.h>

namespace Wickling
{

	// Something that flies through the room and hurts: the globs of creatures, and the flare of the hero.
	struct ShotComponent
	{
			static constexpr float GlobGravity = 16.0f;

			bool IsFlare = false; // It flies straight, through creatures, and hurts only those.
			glm::vec2 Velocity = { 0.0f, 0.0f };
			float Age = 0.0f;

			[[nodiscard]] glm::vec2 GetSize() const { return IsFlare ? glm::vec2(1.3f, 0.9f) : glm::vec2(0.24f); }
	};

	// A glob that a creature wants to spit
	struct Spit
	{
			glm::vec2 Position = { 0.0f, 0.0f };
			glm::vec2 Velocity = { 0.0f, 0.0f };
	};

	// Everything that lives in the caves. It decides alone where to go, and World decides who hurts whom.
	struct CreatureComponent
	{
			enum class Kind : uint8_t
			{
				Creeper, // Walks along the ground, and turns around at edges and walls
				Moth, // Hangs around until it sees the hero, then follows it
				Spitter, // Stands still and spits
				Queen // The fight at the end
			};

			enum class Mood : uint8_t
			{
				Calm, // The queen sleeps.
				Follow,
				Aim, // Shows for a moment what comes next
				Attack, // The queen dives down.
				Sweep, // She flies across the room.
				Rain, // She drops globs.
				Dazed,
				Wake,
				Dying
			};

			static constexpr int QueenLife = 26;

			Kind Type = Kind::Creeper;
			Mood State = Mood::Calm;
			Mood Next = Mood::Attack; // After aiming
			int Life = 2;
			int Direction = -1; // 1 looks to the right.
			glm::vec2 Velocity = { 0.0f, 0.0f };
			glm::vec2 Home = { 0.0f, 0.0f };
			glm::vec2 Target = { 0.0f, 0.0f };
			float Time = 0.0f; // Since the mood began
			float Age = 0.0f;
			float TimeSinceHit = 10.0f;
			float PushLeft = 0.0f; // It was hit, and flies back.
			int Count = 0; // Globs of this rain, or attacks of the queen
			// Every strike and every flare hurts it once.
			int LastStrike = 0;
			int LastFlare = 0;

			[[nodiscard]] static CreatureComponent Create(Kind kind, const glm::vec2& position);
			[[nodiscard]] glm::vec2 GetSize() const;
			[[nodiscard]] bool IsAlive() const { return Life > 0; }
			// Whether touching it hurts
			[[nodiscard]] bool IsDangerous() const { return IsAlive() && State != Mood::Wake; }

			void Step(
				const Engine::PhysicsWorld2D& physics, glm::vec2& position, const glm::vec2& hero, float time,
				Engine::Random& random, std::vector<Spit>& spits);
			// The direction is the one of the hit.
			void Hit(int damage, const glm::vec2& direction);
			void SetMood(Mood mood);

		private:
			void StepCreeper(const Engine::PhysicsWorld2D& physics, glm::vec2& position, float time);
			void StepMoth(
				const Engine::PhysicsWorld2D& physics, glm::vec2& position, const glm::vec2& hero, float time);
			void StepSpitter(
				const Engine::PhysicsWorld2D& physics, const glm::vec2& position, const glm::vec2& hero,
				std::vector<Spit>& spits);
			void StepQueen(
				const Engine::PhysicsWorld2D& physics, glm::vec2& position, const glm::vec2& hero, float time,
				Engine::Random& random, std::vector<Spit>& spits);
			// Flies with a soft start and end.
			void FlyTo(const glm::vec2& position, const glm::vec2& target, float speed, float time);
			[[nodiscard]] bool IsAngry() const { return Life * 2 <= QueenLife; }
	};

	// Whether no rock is between two points
	[[nodiscard]] bool CanSee(const Engine::PhysicsWorld2D& physics, const glm::vec2& from, const glm::vec2& to);

}
