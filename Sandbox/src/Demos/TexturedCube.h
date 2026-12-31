// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

// A spinning cube, drawn directly with the graphics interface. Games use the renderers
// that are built on top of it.
class TexturedCube : public Engine::Layer
{
	public:
		TexturedCube() : Layer("Textured cube") {}

		void OnAttach() override;
		void OnUpdate(Engine::Timestep timestep) override;

		// Draws the cube into an image of the given size and returns it.
		const Engine::Ref<Engine::Texture>& Render(uint32_t width, uint32_t height, float angle);

	private:
		Engine::Ref<Engine::Buffer> m_Vertices;
		Engine::Ref<Engine::Buffer> m_Indices;
		Engine::Ref<Engine::Pipeline> m_Pipeline;
		Engine::Ref<Engine::Framebuffer> m_Target;
		Engine::BindGroup m_Material;
		float m_Angle = 0.0f;
};
