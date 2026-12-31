// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Hero.h"
#include "MoveBox.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace Engine;

namespace Wickling
{

	static constexpr float Patience = 0.11f; // Seconds that a button may be early or late
	static constexpr float StrikePause = 0.36f; // Between the starts of two strikes
	static constexpr float DashPause = 0.42f;
	static constexpr float LongestTap = 0.2f; // Longer than this is holding.

	static float Approach(float value, float target, float step)
	{
		return value < target ? std::min(value + step, target) : std::max(value - step, target);
	}

	void HeroComponent::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Life", Life);
		fields.Visit("Wax", Wax);
		fields.Visit("HasWind", HasWind);
	}

	void HeroComponent::Stop()
	{
		HeroComponent hero;
		hero.Life = Life;
		hero.Wax = Wax;
		hero.HasWind = HasWind;
		hero.Direction = Direction;
		*this = hero;
	}

	void HeroComponent::Step(
		const PhysicsWorld2D& physics, glm::vec2& position, const HeroControls& controls, float time)
	{
		const auto wish = [&](float& seconds, bool isDown, bool wasDown)
		{ seconds = isDown && !wasDown ? Patience : std::max(seconds - time, 0.0f); };
		wish(m_JumpWish, controls.Jump, m_Last.Jump);
		wish(m_DashWish, controls.Dash, m_Last.Dash);
		wish(m_StrikeWish, controls.Strike, m_Last.Strike);
		const HeroControls last = std::exchange(m_Last, controls);
		for (float* seconds : { &CastLeft, &HurtLeft, &SafeLeft, &m_SteerLock, &m_DropLeft })
			*seconds = std::max(*seconds - time, 0.0f);
		for (float* seconds : { &TimeSinceStrike, &m_TimeInAir, &m_TimeSinceWall, &m_TimeSinceDash })
			*seconds += time;

		FindWall(physics, position, controls);
		StartCast(controls, last, time);
		Heal(controls, time);
		if (CanAct())
		{
			if (m_DashWish > 0.0f)
				StartDash(controls);
			if (m_JumpWish > 0.0f && DashLeft <= 0.0f)
				StartJump(controls);
			if (m_StrikeWish > 0.0f && DashLeft <= 0.0f)
				StartStrike(controls);
		}
		Accelerate(controls, time);

		const float speedBefore = -Velocity.y;
		const bool wasOnGround = IsOnGround;
		const Touch touch = MoveBox(physics, position, Size, Velocity, time, m_DropLeft <= 0.0f);
		IsOnGround = touch.Ground;
		IsOnLedge = touch.Ledge;
		if (IsOnGround)
		{
			if (!wasOnGround)
			{
				Landings++;
				LandingSpeed = speedBefore;
			}
			m_TimeInAir = 0.0f;
			m_CanDash = true;
			m_IsRising = false;
		}
		if (touch.Ceiling)
			m_IsRising = false;
	}

	void HeroComponent::FindWall(const PhysicsWorld2D& physics, const glm::vec2& position, const HeroControls& controls)
	{
		// Only its middle counts, so an edge at its feet or its head is not a wall.
		static constexpr glm::vec2 middle = { Size.x, Size.y * 0.5f };
		const auto isWall = [&](int side)
		{ return IsRockNear(physics, position, middle, { static_cast<float>(side), 0.0f }, 0.07f); };
		const int first = controls.Move < 0.0f || (controls.Move == 0.0f && Direction < 0) ? -1 : 1;
		Wall = IsOnGround ? 0 : isWall(first) ? first : isWall(-first) ? -first : 0;
		if (Wall != 0)
		{
			m_LastWall = Wall;
			m_TimeSinceWall = 0.0f;
		}
		IsSliding = Wall != 0 && controls.Move * static_cast<float>(Wall) > 0.3f && Velocity.y < 0.0f &&
					DashLeft <= 0.0f && CanAct();
		if (IsSliding)
			m_CanDash = true;
	}

	void HeroComponent::StartJump(const HeroControls& controls)
	{
		if (IsOnGround && IsOnLedge && controls.Look < -0.5f)
		{
			m_DropLeft = 0.16f;
			m_JumpWish = 0.0f;
			return;
		}
		if (IsOnGround || (m_TimeInAir < Patience && !m_IsRising && Velocity.y <= 0.0f))
		{
			Velocity.y = JumpSpeed;
			Jumps++;
		}
		else if (m_TimeSinceWall < Patience)
		{
			Direction = -m_LastWall;
			Velocity = { static_cast<float>(Direction) * WallJumpSpeed.x, WallJumpSpeed.y };
			m_SteerLock = 0.14f;
			m_TimeSinceWall = 10.0f;
			WallJumps++;
		}
		else
			return;
		m_IsRising = true;
		m_JumpWish = 0.0f;
		m_TimeInAir = 10.0f;
		IsOnGround = false;
	}

	void HeroComponent::StartDash(const HeroControls& controls)
	{
		if (!HasWind || !m_CanDash || m_TimeSinceDash < DashPause)
			return;
		if (IsSliding)
			Direction = -Wall;
		else if (std::abs(controls.Move) > 0.3f)
			Direction = controls.Move < 0.0f ? -1 : 1;
		DashLeft = DashTime;
		m_TimeSinceDash = 0.0f;
		m_CanDash = false;
		m_DashWish = 0.0f;
		m_IsRising = false;
		m_SteerLock = 0.0f;
		Dashes++;
	}

	void HeroComponent::StartStrike(const HeroControls& controls)
	{
		if (TimeSinceStrike < StrikePause)
			return;
		Strike = controls.Look > 0.5f					? StrikeKind::Up
				 : controls.Look < -0.5f && !IsOnGround ? StrikeKind::Down
														: StrikeKind::Forward;
		if (IsSliding)
			Direction = -Wall;
		TimeSinceStrike = 0.0f;
		m_StrikeWish = 0.0f;
		Strikes++;
	}

	void HeroComponent::StartCast(const HeroControls& controls, const HeroControls& last, float time)
	{
		const bool isTapped = !controls.Heal && last.Heal && m_HealHeld < LongestTap;
		m_HealHeld = controls.Heal ? m_HealHeld + time : 0.0f;
		if (!isTapped && !(controls.Cast && !last.Cast))
			return;
		HealProgress = 0.0f;
		if (!CanAct() || DashLeft > 0.0f || Wax < CastCost)
			return;
		if (IsSliding)
			Direction = -Wall;
		Wax -= CastCost;
		CastLeft = CastTime;
		m_IsRising = false;
		Casts++;
	}

	void HeroComponent::Heal(const HeroControls& controls, float time)
	{
		if (!controls.Heal || !IsOnGround || HurtLeft > 0.0f || CastLeft > 0.0f || Life >= MaxLife || IsDead() ||
			DashLeft > 0.0f || Wax < HealCost)
		{
			HealProgress = 0.0f;
			return;
		}
		HealProgress += time / HealTime;
		if (HealProgress < 1.0f)
			return;
		HealProgress = 0.0f;
		Wax -= HealCost;
		Life++;
		Heals++;
	}

	void HeroComponent::Accelerate(const HeroControls& controls, float time)
	{
		if (DashLeft > 0.0f)
		{
			DashLeft = std::max(DashLeft - time, 0.0f);
			Velocity = { static_cast<float>(Direction) * (DashLeft > 0.0f ? DashSpeed : RunSpeed), 0.0f };
			return;
		}
		if (CastLeft > 0.0f)
		{
			Velocity = { static_cast<float>(-Direction) * 1.2f, 0.0f };
			return;
		}
		if (HurtLeft <= 0.0f && m_SteerLock <= 0.0f)
		{
			const float move = CanAct() ? std::clamp(controls.Move, -1.0f, 1.0f) : 0.0f;
			Velocity.x = Approach(Velocity.x, move * RunSpeed, (IsOnGround ? 95.0f : 62.0f) * time);
			// It does not turn around in the middle of a strike.
			if (std::abs(move) > 0.1f && TimeSinceStrike > StrikeTime * 0.6f)
				Direction = move < 0.0f ? -1 : 1;
		}
		if (m_IsRising && !controls.Jump)
		{
			if (Velocity.y > 0.0f)
				Velocity.y *= 0.45f;
			m_IsRising = false;
		}
		Velocity.y -= (Velocity.y > 0.0f ? RisingGravity : FallingGravity) * time;
		Velocity.y = std::max(Velocity.y, IsSliding ? -SlideSpeed : -HighestFallSpeed);
	}

	std::optional<Box> HeroComponent::GetStrikeBox(const glm::vec2& position) const
	{
		if (TimeSinceStrike < 0.03f || TimeSinceStrike > 0.15f)
			return {};
		switch (Strike)
		{
			case StrikeKind::Up: return Box{ position + glm::vec2(0.0f, 1.15f), { 1.5f, 1.4f } };
			case StrikeKind::Down: return Box{ position + glm::vec2(0.0f, -1.10f), { 1.4f, 1.3f } };
			case StrikeKind::Forward: break;
		}
		return Box{ position + glm::vec2(static_cast<float>(Direction) * 0.95f, 0.0f), { 1.7f, 1.15f } };
	}

	bool HeroComponent::Hurt(const glm::vec2& position, const glm::vec2& from)
	{
		if (SafeLeft > 0.0f || IsDead())
			return false;
		Life--;
		HurtLeft = 0.24f;
		SafeLeft = 1.3f;
		DashLeft = 0.0f;
		CastLeft = 0.0f;
		HealProgress = 0.0f;
		TimeSinceStrike = 10.0f;
		m_IsRising = false;
		Velocity = { position.x < from.x ? -7.0f : 7.0f, 9.0f };
		return true;
	}

	void HeroComponent::Bounce()
	{
		Velocity.y = BounceSpeed;
		m_CanDash = true;
		m_IsRising = false;
	}

	void HeroComponent::Recoil()
	{
		Velocity.x = static_cast<float>(-Direction) * 4.5f;
	}

}
