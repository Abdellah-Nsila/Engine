// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

// Spheres that show how metal and roughness change the look of a surface, and other shapes.
class Materials : public Engine::Layer
{
	public:
		Materials() : Layer("Materials") {}

		void OnAttach() override;
		void OnUpdate(Engine::Timestep timestep) override;
		void OnImGuiRender() override;

		// Draws one image. Also used by a test. Null draws to the window.
		void Render(const Engine::Framebuffer* target);

	private:
		Engine::Renderer3D m_Renderer;
		Engine::Camera m_Camera;
		Engine::View3D m_View;
		Engine::Ref<Engine::Mesh> m_Sphere;
		Engine::Ref<Engine::Mesh> m_Ground;
		std::vector<Engine::Ref<Engine::Material>> m_Metals;
		std::vector<Engine::Ref<Engine::Material>> m_Plastics;
		std::vector<Engine::Ref<Engine::Material>> m_Paints;
		Engine::Ref<Engine::Material> m_GroundMaterial;
		float m_Angle = 0.0f;
};
