// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

// Fire, water, snow, explosions and the flame of a rocket.
class Particles : public Engine::Layer
{
	public:
		Particles() : Layer("Particles") {}

		void OnAttach() override;
		void OnUpdate(Engine::Timestep timestep) override;
		void OnImGuiRender() override;

	private:
		Engine::Scene m_Scene;
		Engine::Scene m_Explosion;
		Engine::SceneRenderer m_Renderer;
		Engine::Random m_Random = Engine::Random(1);
		float m_TimeToExplosion = 1.0f;
};
