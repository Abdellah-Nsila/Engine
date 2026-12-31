// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

// Balls fly into a wall of bricks.
class Bricks : public Engine::Layer
{
	public:
		explicit Bricks(int rows = 14) : Layer("Bricks"), m_Rows(rows) {}

		void OnAttach() override;
		void OnFixedUpdate(Engine::Timestep step) override;
		void OnUpdate(Engine::Timestep timestep) override;
		void OnImGuiRender() override;

	private:
		void BuildWall();
		void ThrowBall();

		int m_Rows;
		Engine::Scene m_Scene;
		Engine::SceneRenderer m_Renderer;
		Engine::Random m_Random = Engine::Random(1);
		float m_TimeToBall = 1.0f;
};
