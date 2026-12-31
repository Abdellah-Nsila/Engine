// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Room.h"

namespace Wickling
{

	// The buttons are true while somebody holds them.
	struct HeroControls
	{
			float Move = 0.0f; // -1 is left, 1 is right
			float Look = 0.0f; // 1 is up. Decides where a strike goes.
			bool Jump = false;
			bool Strike = false;
			bool Dash = false;
			bool Heal = false; // Holding it heals, and a short press throws a flare.
			bool Cast = false; // Throws a flare at once.
	};

	struct Box
	{
			glm::vec2 Center = { 0.0f, 0.0f };
			glm::vec2 Size = { 0.0f, 0.0f };
	};

	// The small candle. It knows how to move and to fight, but not what is around it: see World.
	struct HeroComponent
	{
			static constexpr glm::vec2 Size = { 0.56f, 1.15f };
			static constexpr int MaxLife = 5;

			// In meters and seconds. A full jump is 3.6 high and 6 wide.
			static constexpr float RunSpeed = 7.4f;
			static constexpr float JumpSpeed = 17.5f;
			static constexpr glm::vec2 WallJumpSpeed = { 8.2f, 15.5f };
			static constexpr float BounceSpeed = 14.0f; // After a strike downwards
			static constexpr float RisingGravity = 42.0f;
			static constexpr float FallingGravity = 50.0f;
			static constexpr float HighestFallSpeed = 19.0f;
			static constexpr float SlideSpeed = 3.2f; // Down a wall
			static constexpr float DashSpeed = 18.0f;
			static constexpr float DashTime = 0.19f;
			static constexpr float StrikeTime = 0.28f;
			static constexpr float HealTime = 0.85f;
			static constexpr float HealCost = 0.33f; // Of the wax
			static constexpr float CastCost = 0.33f;
			static constexpr float CastTime = 0.22f;
			static constexpr float WaxPerHit = 0.11f;

			enum class StrikeKind : uint8_t
			{
				Forward,
				Up,
				Down
			};

			int Life = MaxLife;
			float Wax = 0.0f; // From 0 to 1. Hits fill it, and healing needs it.
			bool HasWind = false; // It can dash.

			glm::vec2 Velocity = { 0.0f, 0.0f };
			int Direction = 1; // -1 is left
			bool IsOnGround = false;
			bool IsOnLedge = false;
			int Wall = 0; // Rock right beside it: -1 on the left, 1 on the right
			bool IsSliding = false;

			StrikeKind Strike = StrikeKind::Forward;
			float TimeSinceStrike = 10.0f;
			float DashLeft = 0.0f; // Seconds until the end of a dash
			float HealProgress = 0.0f; // From 0 to 1
			float CastLeft = 0.0f; // It stands still, also in the air.
			float HurtLeft = 0.0f; // It cannot move.
			float SafeLeft = 0.0f; // Nothing can hurt it.

			// They count up, so that others notice what happened.
			int Jumps = 0;
			int WallJumps = 0;
			int Landings = 0;
			int Dashes = 0;
			int Strikes = 0;
			int Heals = 0;
			int Casts = 0;
			float LandingSpeed = 0.0f;

			void Step(
				const Engine::PhysicsWorld2D& physics, glm::vec2& position, const HeroControls& controls, float time);

			[[nodiscard]] bool IsDead() const { return Life <= 0; }
			// Nothing while it does not strike
			[[nodiscard]] std::optional<Box> GetStrikeBox(const glm::vec2& position) const;
			// False if it is safe at the moment
			bool Hurt(const glm::vec2& position, const glm::vec2& from);
			// A strike downwards hit something. It flies up and can dash again.
			void Bounce();
			// A strike hit something: a little step back
			void Recoil();
			// Forgets how it moved, for example in another room.
			void Stop();

			void VisitFields(Engine::FieldVisitor& fields);

		private:
			void StartJump(const HeroControls& controls);
			void StartDash(const HeroControls& controls);
			void StartStrike(const HeroControls& controls);
			void StartCast(const HeroControls& controls, const HeroControls& last, float time);
			void Heal(const HeroControls& controls, float time);
			void Accelerate(const HeroControls& controls, float time);
			void FindWall(
				const Engine::PhysicsWorld2D& physics, const glm::vec2& position, const HeroControls& controls);
			[[nodiscard]] bool CanAct() const
			{
				return HurtLeft <= 0.0f && CastLeft <= 0.0f && HealProgress <= 0.0f && !IsDead();
			}

			HeroControls m_Last;
			float m_JumpWish = 0.0f; // Pressing jump a little too early still counts.
			float m_DashWish = 0.0f;
			float m_StrikeWish = 0.0f;
			float m_HealHeld = 0.0f; // How long the button is held already
			float m_TimeInAir = 0.0f; // And so does a little too late.
			float m_TimeSinceWall = 10.0f;
			int m_LastWall = 0;
			float m_SteerLock = 0.0f; // After a jump from a wall
			float m_DropLeft = 0.0f; // Ledges let it through.
			float m_TimeSinceDash = 10.0f;
			bool m_CanDash = true; // Once in the air
			bool m_IsRising = false; // As long as the button is held
	};

}
