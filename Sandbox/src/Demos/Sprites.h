// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <vector>

// Many turning coins that bounce around, shapes and text.
class Sprites : public Engine::Layer
{
	public:
		explicit Sprites(int count = 10'000);

		void OnAttach() override;
		void OnFixedUpdate(Engine::Timestep step) override;
		void OnUpdate(Engine::Timestep timestep) override;
		void OnImGuiRender() override;

	private:
		struct Coin
		{
				glm::vec2 Position;
				glm::vec2 OldPosition;
				glm::vec2 Velocity;
				float Size;
				float StartTime; // So that the coins do not turn together
		};

		void SetCount(size_t count);
		void DrawInterface();

		int m_Count;
		Engine::Random m_Random;
		std::vector<Coin> m_Coins;
		Engine::SpriteSheet m_CoinSheet;
		Engine::SpriteAnimation m_Turning = { .PictureCount = 8, .PicturesPerSecond = 12.0f };
		Engine::Renderer2D m_Renderer;
		Engine::Camera2D m_Camera;
		glm::vec2 m_HalfArea = { 16.0f, 9.0f };
		float m_Time = 0.0f;
};
