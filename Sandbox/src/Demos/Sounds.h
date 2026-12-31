// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

// Balls fall on wooden bars and play a tune, while a noisy machine drives around the camera.
class Sounds : public Engine::Layer
{
	public:
		Sounds() : Layer("Sounds") {}

		void OnAttach() override;
		void OnDetach() override;
		void OnFixedUpdate(Engine::Timestep step) override;
		void OnUpdate(Engine::Timestep timestep) override;
		void OnImGuiRender() override;

	private:
		void DropBall();

		Engine::Scene m_Scene;
		Engine::SceneRenderer m_Renderer;
		Engine::Random m_Random = Engine::Random(1);
		float m_TimeToBall = 0.5f;
};
