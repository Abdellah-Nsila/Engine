// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

// A scene with models from Blender and a component of our own. With a large number of
// entities it shows how fast scenes are.
class Windmills : public Engine::Layer
{
	public:
		explicit Windmills(int boxes = 0) : Layer("Windmills"), m_Boxes(boxes) {}

		void OnAttach() override;
		void OnUpdate(Engine::Timestep timestep) override;
		void OnImGuiRender() override;

	private:
		void AddWindmills(const Engine::Scene& model);
		void AddBoxes();

		Engine::Scene m_Scene;
		Engine::SceneRenderer m_Renderer;
		Engine::AssetHandle m_Model;
		bool m_HasWindmills = false;
		float m_Time = 0.0f;
		int m_Boxes;
};
