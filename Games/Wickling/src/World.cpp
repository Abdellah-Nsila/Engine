// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "World.h"
#include "MoveBox.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

using namespace Engine;

namespace Wickling
{

	using Kind = WorldEvent::Kind;

	static constexpr float DeathTime = 2.2f;
	static constexpr float FindingTime = 3.5f;
	static constexpr float StumbleTime = 0.45f;
	static constexpr float QueenDeathTime = 2.6f;
	static constexpr float FlareSpeed = 21.0f;
	static constexpr float FlareTime = 0.9f;
	static constexpr int FlareDamage = 3;

	static bool Overlap(const glm::vec2& a, const glm::vec2& sizeA, const glm::vec2& b, const glm::vec2& sizeB)
	{
		return std::abs(a.x - b.x) * 2.0f < sizeA.x + sizeB.x && std::abs(a.y - b.y) * 2.0f < sizeA.y + sizeB.y;
	}

	static glm::vec2 GetPlace(Entity entity)
	{
		return entity.GetTransform().Position;
	}

	void Progress::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Room", Room);
		fields.Visit("HasWind", HasWind);
		fields.Visit("IsQueenDead", IsQueenDead);
		fields.Visit("IsFinished", IsFinished);
		fields.Visit("Seconds", Seconds);
		fields.Visit("Deaths", Deaths);
		fields.Visit("Visited", Visited);
	}

	World::World(Progress progress) : m_Progress(std::move(progress)), m_Random(7)
	{
		EnterRoom(m_Progress.Room, {});
		WakeUp();
	}

	// ---- Rooms ----------------------------------------------------------------------------------

	void World::EnterRoom(std::string_view name, std::optional<Side> side)
	{
		std::optional<Room> room = Room::Load(name);
		if (!room) // People can edit the files.
			room = Room::Parse("empty", "map:\n########\n#......#\n#.@....#\n########\n");
		m_Room = std::move(room);

		HeroComponent hero;
		hero.HasWind = m_Progress.HasWind;
		if (m_Hero)
		{
			hero = GetHero();
			hero.Stop();
		}
		m_Creatures.clear();
		m_Shots.clear();
		m_Gates.clear();
		m_AreGatesClosed = false;
		m_Scene = CreateScope<Scene>(std::string(m_Room->GetName()));
		m_Room->CreateColliders(*m_Scene);

		std::optional<glm::vec2> feet;
		if (side)
			feet = m_Room->GetEntrance(*side);
		if (!feet)
		{
			side.reset();
			const Room::Thing* const lantern = m_Room->Find('L');
			const Room::Thing* const start = lantern ? lantern : m_Room->Find('@');
			feet = start ? start->Position : m_Room->GetEntrance(Side::Left).value_or(glm::vec2(2.0f, 3.0f));
		}
		m_Entrance = side;
		if (side)
			hero.Direction = *side == Side::Left ? 1 : -1;
		const glm::vec2 center = *feet + glm::vec2(0.0f, HeroComponent::Size.y * 0.5f);
		m_Hero = CreateMover("Hero", center);
		m_Hero.Add<HeroComponent>(hero);
		m_LastBounce = 0;
		m_SafePlace = center;

		for (const Room::Thing& thing : m_Room->GetThings())
		{
			using Creature = CreatureComponent::Kind;
			std::optional<Creature> kind;
			switch (thing.Letter)
			{
				case 'c': kind = Creature::Creeper; break;
				case 'm': kind = Creature::Moth; break;
				case 's': kind = Creature::Spitter; break;
				case 'Q':
					if (!m_Progress.IsQueenDead)
						kind = Creature::Queen;
					break;
				default: break;
			}
			if (!kind)
				continue;
			CreatureComponent creature = CreatureComponent::Create(*kind, thing.Position);
			creature.Home.y += creature.GetSize().y * 0.5f;
			Entity entity = CreateMover("Creature", creature.Home);
			entity.Add<CreatureComponent>(creature);
			m_Creatures.push_back(entity);
		}
		m_Scene->FixedUpdate(1.0f / 120.0f); // Creates the bodies. The searches need them.

		const bool isNew = std::ranges::find(m_Progress.Visited, m_Room->GetName()) == m_Progress.Visited.end();
		if (isNew)
			m_Progress.Visited.push_back(m_Room->GetName());
		Report(Kind::RoomEntered, center, isNew ? 1.0f : 0.0f);
		SetState(State::Arriving);
	}

	void World::PlaceHero(const glm::vec2& feet)
	{
		const glm::vec2 center = feet + glm::vec2(0.0f, HeroComponent::Size.y * 0.5f);
		GetHero().Stop();
		m_Hero.GetTransform().Position = glm::vec3(center, 0.0f);
		m_SafePlace = center;
		m_Entrance.reset();
		SetState(State::Playing);
	}

	void World::WakeUp()
	{
		GetHero().Life = HeroComponent::MaxLife;
	}

	Entity World::CreateMover(std::string name, const glm::vec2& position)
	{
		Entity entity = m_Scene->CreateEntity(std::move(name));
		entity.GetTransform().Position = glm::vec3(position, 0.0f);
		entity.Add<RigidBody2DComponent>({ .Type = BodyType::Kinematic, .LocksRotation = true });
		return entity;
	}

	void World::MoveTo(Entity entity, const glm::vec2& position, float time)
	{
		entity.Get<RigidBody2DComponent>().Velocity = (position - GetPlace(entity)) / time;
	}

	void World::Report(Kind kind, const glm::vec2& position, float strength, const glm::vec2& direction)
	{
		m_Events.push_back({ kind, position, strength, direction });
	}

	void World::SetState(State state)
	{
		m_State = state;
		m_StateTime = 0.0f;
	}

	float World::GetDarkness() const
	{
		switch (m_State)
		{
			case State::Leaving: return std::min(m_StateTime / FadeTime, 1.0f);
			case State::Arriving: return 1.0f - std::min(m_StateTime / FadeTime, 1.0f);
			case State::Stumbling: return std::min(m_StateTime / StumbleTime, 1.0f);
			case State::Dying: return glm::smoothstep(DeathTime * 0.6f, DeathTime, m_StateTime);
			default: return 0.0f;
		}
	}

	// ---- One step -------------------------------------------------------------------------------

	void World::Update(float time)
	{
		m_StateTime += time;
		if (m_State != State::Finished)
			m_Progress.Seconds += time;

		if (m_State == State::Leaving && m_StateTime >= FadeTime)
			EnterRoom(std::string(m_Room->GetNeighbor(m_Exit)), m_Exit == Side::Right ? Side::Left : Side::Right);
		else if (m_State == State::Dying && m_StateTime >= DeathTime)
		{
			EnterRoom(m_Progress.Room, {});
			WakeUp();
			GetHero().Wax = 0.0f;
		}
		else if (m_State == State::Stumbling && m_StateTime >= StumbleTime)
		{
			GetHero().Stop();
			GetHero().SafeLeft = 1.2f;
			m_Hero.GetTransform().Position = glm::vec3(m_SafePlace, 0.0f);
			m_Entrance.reset();
			SetState(State::Arriving);
		}
		else if (
			(m_State == State::Arriving && m_StateTime >= FadeTime) ||
			(m_State == State::Finding && m_StateTime >= FindingTime))
			SetState(State::Playing);

		UpdateHero(time);
		UpdateCreatures(time);
		UpdateShots(time);
		if (m_State == State::Playing)
		{
			UpdateStrike();
			UpdateDangers();
			UpdateThings();
		}
		m_WasLookingUp = m_Controls.Look > 0.5f;
		m_Scene->FixedUpdate(time);
	}

	void World::Hold(float time)
	{
		m_Scene->Each<RigidBody2DComponent>([](RigidBody2DComponent& body) { body.Velocity = { 0.0f, 0.0f }; });
		m_Scene->FixedUpdate(time);
	}

	void World::UpdateHero(float time)
	{
		HeroControls controls = m_Controls;
		if (m_State != State::Playing)
			controls = {};
		if (m_State == State::Leaving)
			controls.Move = m_Exit == Side::Right ? 1.0f : -1.0f;
		else if (m_State == State::Arriving && m_Entrance)
			controls.Move = *m_Entrance == Side::Left ? 1.0f : -1.0f;

		HeroComponent& hero = GetHero();
		const HeroComponent before = hero;
		glm::vec2 position = GetHeroPosition();
		if (m_State == State::Stumbling)
			hero.Velocity = { 0.0f, 0.0f };
		else if (m_State != State::Dying)
			hero.Step(m_Scene->GetPhysics2D(), position, controls, time);
		ReportHero(before, position);
		MoveTo(m_Hero, position, time);

		if (m_State != State::Playing)
			return;
		const float width = static_cast<float>(m_Room->GetSize().x);
		if (position.x < 0.3f || position.x > width - 0.3f)
		{
			m_Exit = position.x < 1.0f ? Side::Left : Side::Right;
			if (!m_Room->GetNeighbor(m_Exit).empty())
				SetState(State::Leaving);
		}
		// Safe is where it stands on rock with both feet, and no thorns are near.
		const PhysicsWorld2D& physics = m_Scene->GetPhysics2D();
		const auto hasRock = [&](float side)
		{
			return physics
				.CastRay(position + glm::vec2(side, 0.0f), { 0.0f, -1.0f }, 0.8f, { .Groups = GetMask(Group::Rock) })
				.has_value();
		};
		if (hero.IsOnGround && !hero.IsOnLedge && hero.HurtLeft <= 0.0f && hasRock(-0.7f) && hasRock(0.7f) &&
			physics.FindInBox(position, { 3.0f, 2.0f }, { .Groups = GetMask(Group::Thorns) }).empty())
			m_SafePlace = position;
	}

	void World::ReportHero(const HeroComponent& before, const glm::vec2& position)
	{
		const HeroComponent& hero = GetHero();
		const glm::vec2 feet = position - glm::vec2(0.0f, HeroComponent::Size.y * 0.5f);
		const glm::vec2 ahead(static_cast<float>(hero.Direction), 0.0f);
		if (hero.Jumps != before.Jumps)
			Report(Kind::Jump, feet);
		if (hero.WallJumps != before.WallJumps)
			Report(Kind::WallJump, feet, 0.0f, ahead);
		if (hero.Landings != before.Landings)
			Report(Kind::Land, feet, hero.LandingSpeed);
		if (hero.Dashes != before.Dashes)
			Report(Kind::Dash, position, 0.0f, ahead);
		if (hero.Strikes != before.Strikes)
			Report(Kind::Strike, position, 0.0f, ahead);
		if (hero.Heals != before.Heals)
			Report(Kind::Heal, position);
		if (hero.Casts != before.Casts)
		{
			const glm::vec2 start = position + ahead * 0.7f;
			Entity flare = CreateMover("Flare", start);
			flare.Add<ShotComponent>({ .IsFlare = true, .Velocity = ahead * FlareSpeed });
			m_Shots.push_back(flare);
			Report(Kind::Cast, start, 0.0f, ahead);
		}
	}

	void World::UpdateCreatures(float time)
	{
		const PhysicsWorld2D& physics = m_Scene->GetPhysics2D();
		std::vector<Spit> spits;
		for (Entity& entity : m_Creatures)
		{
			CreatureComponent& creature = entity.Get<CreatureComponent>();
			// Those far away wait. Nobody sees them, and they cannot leave their place.
			glm::vec2 position = GetPlace(entity);
			if (creature.Type != CreatureComponent::Kind::Queen && glm::distance(position, GetHeroPosition()) > 30.0f)
			{
				MoveTo(entity, position, time);
				continue;
			}
			const CreatureComponent::Mood mood = creature.State;
			creature.Step(physics, position, GetHeroPosition(), time, m_Random, spits);
			MoveTo(entity, position, time);
			if (creature.State == mood || creature.Type != CreatureComponent::Kind::Queen)
				continue;
			if (creature.State == CreatureComponent::Mood::Attack || creature.State == CreatureComponent::Mood::Sweep)
				Report(Kind::QueenAttacks, position);
			else if (creature.State == CreatureComponent::Mood::Dazed)
				Report(Kind::QueenLands, position - glm::vec2(0.0f, creature.GetSize().y * 0.5f));
		}
		for (const Spit& spit : spits)
		{
			Entity glob = CreateMover("Glob", spit.Position);
			glob.Add<ShotComponent>({ .Velocity = spit.Velocity });
			m_Shots.push_back(glob);
			Report(Kind::Spit, spit.Position);
		}
		UpdateQueen();
		std::erase_if(
			m_Creatures,
			[&](Entity entity)
			{
				const CreatureComponent& creature = entity.Get<CreatureComponent>();
				const bool isGone = !creature.IsAlive() &&
									(creature.Type != CreatureComponent::Kind::Queen || creature.Time > QueenDeathTime);
				if (isGone)
					entity.Destroy();
				return isGone;
			});
	}

	void World::UpdateShots(float time)
	{
		const PhysicsWorld2D& physics = m_Scene->GetPhysics2D();
		std::erase_if(
			m_Shots,
			[&](Entity entity)
			{
				ShotComponent& shot = entity.Get<ShotComponent>();
				shot.Age += time;
				if (!shot.IsFlare)
					shot.Velocity.y -= ShotComponent::GlobGravity * time;
				glm::vec2 position = GetPlace(entity);
				// A flare is larger than it seems to rock, so it does not get stuck on every edge.
				glm::vec2 velocity = shot.Velocity;
				const Touch touch =
					MoveBox(physics, position, shot.IsFlare ? glm::vec2(0.3f) : shot.GetSize(), velocity, time, false);
				bool isGone = touch.Wall != 0 || touch.Ground || touch.Ceiling ||
							  (shot.IsFlare && shot.Age > FlareTime) || shot.Age > 6.0f;
				if (shot.IsFlare)
				{
					const int number = GetHero().Casts;
					for (const Entity target : m_Creatures)
					{
						CreatureComponent& creature = target.Get<CreatureComponent>();
						if (!creature.IsAlive() || creature.LastFlare == number ||
							!Overlap(position, shot.GetSize(), GetPlace(target), creature.GetSize()))
							continue;
						creature.LastFlare = number;
						HitCreature(target, FlareDamage, glm::normalize(shot.Velocity));
					}
				}
				else if (
					m_State == State::Playing &&
					Overlap(position, shot.GetSize(), GetHeroPosition(), HeroComponent::Size * 0.85f))
				{
					HurtHero(position);
					isGone = true;
				}
				if (isGone)
				{
					Report(shot.IsFlare ? Kind::FlareBurst : Kind::GlobBurst, position);
					entity.Destroy();
				}
				else
					MoveTo(entity, position, time);
				return isGone;
			});
	}

	void World::HitCreature(Entity entity, int damage, const glm::vec2& direction)
	{
		CreatureComponent& creature = entity.Get<CreatureComponent>();
		const glm::vec2 position = GetPlace(entity);
		if (creature.Type == CreatureComponent::Kind::Queen && creature.State == CreatureComponent::Mood::Calm)
			return;
		creature.Hit(damage, direction);
		Report(Kind::Hit, position, static_cast<float>(creature.Life), direction);
		if (creature.IsAlive())
			return;
		if (creature.Type == CreatureComponent::Kind::Queen)
			Report(Kind::QueenDies, position);
		else
			Report(Kind::Kill, position, 0.0f, direction);
	}

	void World::UpdateStrike()
	{
		HeroComponent& hero = GetHero();
		const glm::vec2 position = GetHeroPosition();
		const std::optional<Box> strike = hero.GetStrikeBox(position);
		if (!strike)
			return;
		using StrikeKind = HeroComponent::StrikeKind;
		const glm::vec2 direction = hero.Strike == StrikeKind::Up	  ? glm::vec2(0.0f, 1.0f)
									: hero.Strike == StrikeKind::Down ? glm::vec2(0.0f, -1.0f)
																	  : glm::vec2(hero.Direction, 0.0f);
		const auto react = [&]
		{
			if (hero.Strike == StrikeKind::Down)
				hero.Bounce();
			else if (hero.Strike == StrikeKind::Forward)
				hero.Recoil();
		};
		for (const Entity entity : m_Creatures)
		{
			CreatureComponent& creature = entity.Get<CreatureComponent>();
			if (!creature.IsAlive() || creature.LastStrike == hero.Strikes ||
				!Overlap(strike->Center, strike->Size, GetPlace(entity), creature.GetSize()))
				continue;
			creature.LastStrike = hero.Strikes;
			HitCreature(entity, 1, direction);
			hero.Wax = std::min(hero.Wax + HeroComponent::WaxPerHit, 1.0f);
			react();
		}
		std::erase_if(
			m_Shots,
			[&](Entity entity)
			{
				const ShotComponent& shot = entity.Get<ShotComponent>();
				if (shot.IsFlare || !Overlap(strike->Center, strike->Size, GetPlace(entity), shot.GetSize()))
					return false;
				Report(Kind::GlobBurst, GetPlace(entity));
				entity.Destroy();
				react();
				return true;
			});
		if (m_LastBounce == hero.Strikes)
			return;
		const PhysicsWorld2D& physics = m_Scene->GetPhysics2D();
		if (hero.Strike == StrikeKind::Down &&
			!physics.FindInBox(strike->Center, strike->Size, { .Groups = GetMask(Group::Thorns) }).empty())
		{
			m_LastBounce = hero.Strikes;
			hero.Bounce();
			Report(Kind::Clang, strike->Center, 0.0f, direction);
		}
		else if (
			hero.Strike == StrikeKind::Forward &&
			physics.CastRay(position, direction, 1.5f, { .Groups = GetMask(Group::Rock) }))
		{
			m_LastBounce = hero.Strikes;
			const float distance =
				physics.CastRay(position, direction, 1.5f, { .Groups = GetMask(Group::Rock) })->Distance;
			Report(Kind::Clang, position + direction * distance, 0.0f, direction);
		}
	}

	void World::HurtHero(const glm::vec2& from)
	{
		HeroComponent& hero = GetHero();
		const glm::vec2 position = GetHeroPosition();
		if (!hero.Hurt(position, from))
			return;
		Report(Kind::Hurt, position, static_cast<float>(hero.Life));
		if (!hero.IsDead())
			return;
		m_Progress.Deaths++;
		Report(Kind::Death, position);
		SetState(State::Dying);
	}

	void World::UpdateDangers()
	{
		const glm::vec2 position = GetHeroPosition();
		const PhysicsWorld2D& physics = m_Scene->GetPhysics2D();
		if (!physics.FindInBox(position, HeroComponent::Size * 0.9f, { .Groups = GetMask(Group::Thorns) }).empty())
		{
			// Thorns hurt even somebody who was hurt a moment ago, or the way over them would be free.
			GetHero().SafeLeft = 0.0f;
			HurtHero(position);
			Report(Kind::Thorns, position);
			if (m_State == State::Playing)
				SetState(State::Stumbling);
			return;
		}
		// A little smaller than they look: whoever thinks that it was close is right.
		for (const Entity entity : m_Creatures)
		{
			const CreatureComponent& creature = entity.Get<CreatureComponent>();
			if (creature.IsDangerous() &&
				Overlap(position, HeroComponent::Size * 0.8f, GetPlace(entity), creature.GetSize() * 0.85f))
				HurtHero(GetPlace(entity));
			if (m_State != State::Playing)
				return;
		}
	}

	// ---- Things in the room ---------------------------------------------------------------------

	char World::GetUsable() const
	{
		if (m_State != State::Playing || !GetHero().IsOnGround)
			return 0;
		const glm::vec2 position = GetHeroPosition();
		for (const char letter : { 'L', 'B' })
		{
			const Room::Thing* const thing = m_Room->Find(letter);
			if (thing && std::abs(position.x - thing->Position.x) < 1.6f &&
				std::abs(position.y - thing->Position.y) < 1.5f)
				return letter == 'B' && (!m_Progress.IsQueenDead || m_Progress.IsFinished) ? '\0' : letter;
		}
		return 0;
	}

	void World::UpdateThings()
	{
		HeroComponent& hero = GetHero();
		const glm::vec2 position = GetHeroPosition();
		const Room::Thing* const wind = m_Room->Find('W');
		if (wind && !hero.HasWind && glm::distance(position, wind->Position + glm::vec2(0.0f, 0.9f)) < 1.0f)
		{
			hero.HasWind = m_Progress.HasWind = true;
			Report(Kind::WindFound, wind->Position);
			SetState(State::Finding);
			return;
		}
		if (m_Controls.Look <= 0.5f || m_WasLookingUp)
			return;
		const char usable = GetUsable();
		if (usable == 'L')
		{
			hero.Life = HeroComponent::MaxLife;
			m_Progress.Room = m_Room->GetName();
			Report(Kind::Rest, m_Room->Find('L')->Position);
		}
		else if (usable == 'B')
		{
			m_Progress.IsFinished = true;
			Report(Kind::BeaconLit, m_Room->Find('B')->Position);
			SetState(State::Finished);
		}
	}

	Entity World::GetQueen() const
	{
		for (const Entity entity : m_Creatures)
			if (entity.Get<CreatureComponent>().Type == CreatureComponent::Kind::Queen)
				return entity;
		return {};
	}

	void World::UpdateQueen()
	{
		const Entity entity = GetQueen();
		if (!entity)
			return;
		CreatureComponent& queen = entity.Get<CreatureComponent>();
		if (queen.State == CreatureComponent::Mood::Calm && m_State == State::Playing &&
			std::abs(GetHeroPosition().x - queen.Home.x) < 8.0f)
		{
			queen.SetMood(CreatureComponent::Mood::Wake);
			SetGates(true);
			Report(Kind::QueenWakes, GetPlace(entity));
		}
		if (!queen.IsAlive() && !m_Progress.IsQueenDead)
			m_Progress.IsQueenDead = true;
		if (!queen.IsAlive() && queen.Time > QueenDeathTime)
			SetGates(false);
	}

	void World::SetGates(bool areClosed)
	{
		if (m_AreGatesClosed == areClosed)
			return;
		m_AreGatesClosed = areClosed;
		for (Entity gate : m_Gates)
			gate.Destroy();
		m_Gates.clear();
		for (const Room::Thing& thing : m_Room->GetThings())
		{
			if (thing.Letter != 'G')
				continue;
			Report(Kind::GatesMove, thing.Position);
			if (!areClosed)
				continue;
			Entity gate = m_Scene->CreateEntity("Gate");
			gate.GetTransform().Position = glm::vec3(thing.Position + glm::vec2(0.0f, 2.0f), 0.0f);
			gate.Add<Collider2DComponent>({ .Size = { 1.0f, 4.0f }, .Group = static_cast<int>(Group::Rock) });
			m_Gates.push_back(gate);
		}
	}

}
