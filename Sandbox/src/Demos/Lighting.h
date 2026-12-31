// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

// A courtyard with textures, glass, a fence, lamps and spotlights, from noon to night.
class Lighting : public Engine::Layer
{
	public:
		// The height of the sun above the horizon in degrees. Lamps switch on in the evening.
		explicit Lighting(float sunHeight = 40.0f) : Layer("Lighting"), m_SunHeight(sunHeight) {}

		void OnAttach() override;
		void OnUpdate(Engine::Timestep timestep) override;
		void OnImGuiRender() override;

		// Draws one image. Also used by a test. Null draws to the window.
		void Render(const Engine::Framebuffer* target);

		// 0 is low, 1 is medium, 2 is high
		void SetQuality(int quality);

	private:
		// A mesh that never moves
		struct Object
		{
				Engine::Ref<Engine::Mesh> Mesh;
				Engine::Ref<Engine::Material> Material;
				glm::mat4 Transform;
		};

		void Place(
			const Engine::Ref<Engine::Mesh>& mesh, const Engine::Ref<Engine::Material>& material,
			const glm::vec3& position, const glm::vec3& scale = glm::vec3(1.0f), float turn = 0.0f);
		void CreateMaterials();
		void BuildCourtyard();
		void AddLights();
		void DrawHelpers();

		Engine::Renderer3D m_Renderer;
		Engine::View3D m_View;
		Engine::Camera m_Camera;
		Engine::DebugLines m_Lines;
		std::vector<Object> m_Objects;

		Engine::Ref<Engine::Mesh> m_Box;
		Engine::Ref<Engine::Mesh> m_Sphere;
		Engine::Ref<Engine::Mesh> m_Column;
		Engine::Ref<Engine::Material> m_Tiles;
		Engine::Ref<Engine::Material> m_Stone;
		Engine::Ref<Engine::Material> m_Gold;
		Engine::Ref<Engine::Material> m_Paint;
		Engine::Ref<Engine::Material> m_Glass;
		Engine::Ref<Engine::Material> m_Fence;
		std::vector<Engine::Ref<Engine::Material>> m_Lamps; // One for each color

		float m_Time = 0.0f;
		float m_SunHeight;
		int m_LampCount = 48;
		int m_Quality = 1;
		bool m_IsCameraMoving = true;
		bool m_ShowsHelpers = false;
};
