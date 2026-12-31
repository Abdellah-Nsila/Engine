// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Creature.h"

namespace Wickling
{

	// What stays when somebody saves and plays on another day
	struct Progress
	{
			std::string Room = "hearth"; // Where the hero wakes up
			bool HasWind = false;
			bool IsQueenDead = false;
			bool IsFinished = false; // The great light burns.
			float Seconds = 0.0f;
			int Deaths = 0;
			std::vector<std::string> Visited = {};

			void VisitFields(Engine::FieldVisitor& fields);
			bool operator==(const Progress&) const = default;
	};

	// Something that happened. The view, the sounds and the display want to know.
	struct WorldEvent
	{
			enum class Kind : uint8_t
			{
				RoomEntered, // The scene is a new one. Strength is 1 for the first visit.
				Jump,
				WallJump,
				Land, // Strength is the speed.
				Dash,
				Strike,
				Hit, // A creature. Strength is what is left of its life.
				Clang, // The pin hit thorns or rock.
				Kill,
				Hurt,
				Thorns,
				Heal,
				Cast,
				FlareBurst,
				Spit,
				GlobBurst,
				WindFound,
				Rest,
				Death,
				QueenWakes,
				QueenAttacks,
				QueenLands,
				QueenDies,
				GatesMove,
				BeaconLit
			};

			Kind Type = Kind::Jump;
			glm::vec2 Position = { 0.0f, 0.0f };
			float Strength = 0.0f;
			glm::vec2 Direction = { 0.0f, 0.0f };
	};

	// The rules: rooms, fights, thorns, lanterns. It knows no pictures and no sounds.
	class World
	{
		public:
			enum class State : uint8_t
			{
				Playing,
				Leaving, // Walks out of the room
				Arriving,
				Stumbling, // Fell into thorns, and returns to safe ground
				Finding, // Holds up what it has found
				Dying,
				Finished // The great light burns.
			};

			static constexpr float FadeTime = 0.35f;

			explicit World(Progress progress);

			void SetControls(const HeroControls& controls) { m_Controls = controls; }
			// One fixed step, with the physics
			void Update(float time);
			// The same, but nothing moves. A short stop makes a hit feel heavy.
			void Hold(float time);
			[[nodiscard]] std::vector<WorldEvent> TakeEvents() { return std::exchange(m_Events, {}); }

			[[nodiscard]] Engine::Scene& GetScene() const { return *m_Scene; }
			[[nodiscard]] const Room& GetRoom() const { return *m_Room; }
			[[nodiscard]] Engine::Entity GetHeroEntity() const { return m_Hero; }
			[[nodiscard]] HeroComponent& GetHero() const { return m_Hero.Get<HeroComponent>(); }
			[[nodiscard]] glm::vec2 GetHeroPosition() const { return m_Hero.GetTransform().Position; }
			[[nodiscard]] const std::vector<Engine::Entity>& GetCreatures() const { return m_Creatures; }
			[[nodiscard]] const std::vector<Engine::Entity>& GetShots() const { return m_Shots; }
			// No entity if the queen is not here or has gone
			[[nodiscard]] Engine::Entity GetQueen() const;
			[[nodiscard]] const Progress& GetProgress() const { return m_Progress; }
			[[nodiscard]] State GetState() const { return m_State; }
			[[nodiscard]] float GetStateTime() const { return m_StateTime; }
			// How dark the screen is, from 0 to 1
			[[nodiscard]] float GetDarkness() const;
			[[nodiscard]] bool AreGatesClosed() const { return m_AreGatesClosed; }
			// What the hero could use here: 'L' for the lantern, 'B' for the great light, 0 for nothing
			[[nodiscard]] char GetUsable() const;

			// For tests, and to start somewhere else
			void EnterRoom(std::string_view name, std::optional<Side> side);
			void PlaceHero(const glm::vec2& feet);

		private:
			void SetState(State state);
			void Report(
				WorldEvent::Kind kind, const glm::vec2& position, float strength = 0.0f,
				const glm::vec2& direction = {});
			// Moves an entity to a place. The physics does it, so the picture is smooth.
			static void MoveTo(Engine::Entity entity, const glm::vec2& position, float time);
			Engine::Entity CreateMover(std::string name, const glm::vec2& position);

			void UpdateHero(float time);
			void ReportHero(const HeroComponent& before, const glm::vec2& position);
			void UpdateCreatures(float time);
			void UpdateShots(float time);
			void UpdateStrike();
			void UpdateDangers();
			void UpdateThings();
			void UpdateQueen();
			void HurtHero(const glm::vec2& from);
			void HitCreature(Engine::Entity entity, int damage, const glm::vec2& direction);
			void SetGates(bool areClosed);
			void WakeUp();

			Progress m_Progress;
			std::optional<Room> m_Room;
			Engine::Scope<Engine::Scene> m_Scene;
			Engine::Entity m_Hero;
			std::vector<Engine::Entity> m_Creatures;
			std::vector<Engine::Entity> m_Shots;
			std::vector<Engine::Entity> m_Gates;
			std::vector<WorldEvent> m_Events;
			HeroControls m_Controls;
			State m_State = State::Arriving;
			float m_StateTime = 0.0f;
			Side m_Exit = Side::Right;
			std::optional<Side> m_Entrance; // Walks in from here
			glm::vec2 m_SafePlace = { 0.0f, 0.0f }; // The center of the hero
			int m_LastBounce = 0; // The strike that already hit thorns or rock
			bool m_WasLookingUp = false;
			bool m_AreGatesClosed = false;
			Engine::Random m_Random;
	};

}
