// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "World.h"

namespace Wickling
{

	// Shows one room: rock, plants, the hero, creatures and effects. It adds pictures to the scene of the
	// world and only reads the rules. Every room gets a new one.
	class WorldView
	{
		public:
			struct Options
			{
					float Brightness = 1.0f;
					bool HasCameraShake = true;
					bool HasHints = true;
					// Turns "{jump}" in the hints of a room into the key for it
					std::function<std::string(std::string_view)> FillIn = {};
			};

			WorldView(const World& world, Options options);
			// The player can change them while the room is visible.
			void SetOptions(Options options);

			void Handle(const WorldEvent& event);
			// Once per frame, before the scene is updated
			void Update(float time, const HeroControls& controls);
			// After the scene is updated
			void UpdateCamera(float time);

			// All pictures of the game. The first one starts to load them.
			static void Preload();
			[[nodiscard]] static Engine::AssetHandle GetPicture(std::string_view name);

		private:
			// A picture that repeats from left to right, and moves slower or faster than the room
			struct Backdrop
			{
					std::vector<Engine::Entity> Parts;
					float Follow; // 1 moves with the camera, 0 with the room
					float Width;
					float Y;
					float Drift; // Meters per second, for fog
			};

			struct Remains
			{
					Engine::Entity Picture;
					glm::vec2 Velocity;
					float Age = 0.0f;
			};

			struct Hint
			{
					Engine::Entity Text;
					Engine::Entity Shadow;
					std::string Words; // With "{jump}"
					glm::vec2 Position;
					float Strength = 0.0f;
			};

			Engine::Entity AddPicture(
				std::string_view name, const glm::vec2& position, float height, int layer,
				const glm::vec4& color = Engine::Color::White, Engine::Entity parent = {});
			void AddBackdrop(
				std::string_view name, float follow, float height, float y, int layer, const glm::vec4& color,
				float drift = 0.0f);
			void CreateBackground();
			void CreateRock();
			void CreatePlants();
			void CreateThings();
			void CreateHints();
			[[nodiscard]] std::string FillIn(std::string text) const;
			void CreateHero();

			struct Spray
			{
					int Count = 12;
					float Speed = 5.0f;
					float Size = 0.16f;
					float Life = 0.4f;
					glm::vec4 Color = Engine::Color::White;
					float Brightness = 1.0f;
					glm::vec2 Direction = { 0.0f, 1.0f };
					float Spread = 3.1f;
					float Gravity = 0.0f;
					float Stretch = 0.0f;
					float Radius = 0.1f;
			};
			void AddSpray(const glm::vec2& position, const Spray& spray);
			// Light that appears and goes
			void AddFlash(const glm::vec2& position, float size, const glm::vec4& color, float life);
			void Shake(float strength) { m_Shake = std::max(m_Shake, strength); }

			void UpdateHero(float time);
			void UpdateCreatures();
			void UpdateShots();
			void UpdateThings(float time);
			void UpdateHints(float time);

			const World& m_World;
			Engine::Scene& m_Scene;
			Options m_Options;
			glm::vec4 m_Color;
			Engine::Random m_Random;
			float m_Time = 0.0f;

			Engine::Entity m_Camera;
			glm::vec2 m_CameraPlace = { 0.0f, 0.0f };
			bool m_HasCameraPlace = false;
			float m_Look = 0.0f; // Of the player
			float m_LookTime = 0.0f;
			float m_Shake = 0.0f;
			std::vector<Backdrop> m_Backdrops;
			Engine::Entity m_Light; // Behind everything
			Engine::Entity m_Dust;

			Engine::Entity m_Hero;
			Engine::Entity m_HeroGlow;
			Engine::Entity m_Slash;
			Engine::Entity m_DashTrail;
			Engine::Entity m_SlideDust;
			Engine::Entity m_HealGlow;
			float m_RunPhase = 0.0f;
			float m_TimeSinceLanding = 10.0f;

			std::vector<Engine::Entity> m_Lanterns;
			std::vector<Engine::Entity> m_LanternGlows;
			Engine::Entity m_Wind;
			std::vector<Engine::Entity> m_Gates;
			std::vector<Engine::Entity> m_Fires; // Of the great light
			std::vector<Remains> m_Remains;
			std::vector<Hint> m_Hints;
			struct Flash
			{
					Engine::Entity Picture;
					float Life;
					float Age;
					float Size;
					glm::vec4 Color;
			};
			std::vector<Flash> m_Flashes;
	};

}
