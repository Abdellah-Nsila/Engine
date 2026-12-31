// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Windmills.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <imgui.h>

#include <array>

using namespace Engine;

namespace
{

	// Turns an entity. In Blender, the sails of the windmill have the custom property "Spin.Speed".
	struct Spin
	{
			float Speed = 1.0f; // Radians per second
			glm::vec3 Axis = { 0.0f, 1.0f, 0.0f };

			void OnUpdate(Entity entity, Timestep timestep)
			{
				glm::quat& rotation = entity.GetTransform().Rotation;
				rotation = glm::normalize(rotation * glm::angleAxis(Speed * timestep, glm::normalize(Axis)));
			}

			void VisitFields(FieldVisitor& fields)
			{
				fields.Visit("Speed", Speed);
				fields.Visit("Axis", Axis);
			}
	};

}

void Windmills::OnAttach()
{
	ComponentRegistry::Register<Spin>("Spin");
	m_Model = AssetManager::GetHandle("sandbox/Windmill.glb");

	Entity sun = m_Scene.CreateEntity("Sun");
	sun.Add<SunLightComponent>({ .Color = { 1.0f, 0.9f, 0.75f } });
	sun.GetTransform().LookAlong({ -0.6f, -0.5f, -0.4f });
	m_Scene.Settings.Sky.Clouds = 0.5f;

	Entity ground = m_Scene.CreateEntity("Ground");
	ground.Add<MeshComponent>({ .Mesh = BasicShapes::Plane, .Color = Color::Hex(0x7A9A50) });
	ground.GetTransform().Scale = { 200.0f, 1.0f, 200.0f };

	m_Scene.CreateEntity("Camera").Add<CameraComponent>({ .FieldOfView = glm::radians(45.0f) });
	if (m_Boxes > 0)
		AddBoxes();
}

void Windmills::AddWindmills(const Scene& model)
{
	Random random(3);
	for (int i = 0; i < 7; i++)
	{
		const float angle = static_cast<float>(i) / 7.0f * glm::two_pi<float>();
		Entity windmill = m_Scene.Instantiate(model);
		windmill.GetTransform().Position =
			glm::vec3(std::sin(angle), 0.0f, std::cos(angle)) * random.Range(6.0f, 12.0f);
		windmill.GetTransform().Rotation = glm::angleAxis(random.Range(-0.5f, 0.5f), glm::vec3(0.0f, 1.0f, 0.0f));
		windmill.GetTransform().Scale = glm::vec3(random.Range(0.7f, 1.2f));
	}
}

void Windmills::AddBoxes()
{
	constexpr std::array colors = { 0xE06040u, 0xE0B040u, 0x60A060u, 0x4080C0u, 0x9060B0u };
	Random random(5);
	const Entity group = m_Scene.CreateEntity("Boxes");
	for (int i = 0; i < m_Boxes; i++)
	{
		Entity box = m_Scene.CreateEntity("Box", group);
		box.Add<MeshComponent>(
			{ .Mesh = BasicShapes::Box, .Color = Color::Hex(colors[random.Next() % colors.size()]) });
		box.Add<Spin>({ .Speed = random.Range(-3.0f, 3.0f) });
		box.GetTransform().Position = { random.Range(-40.0f, 40.0f), random.Range(0.5f, 12.0f),
										random.Range(-60.0f, 0.0f) };
		box.GetTransform().Scale = glm::vec3(random.Range(0.2f, 0.6f));
	}
}

void Windmills::OnUpdate(Timestep timestep)
{
	// The model loads in the background. The scene is already visible meanwhile.
	if (!m_HasWindmills)
	{
		if (const Ref<Scene> model = AssetManager::Get<Scene>(m_Model))
		{
			AddWindmills(*model);
			m_HasWindmills = true;
		}
	}

	m_Time += timestep;
	const float angle = m_Time * 0.05f;
	TransformComponent& camera = m_Scene.FindActiveCamera().GetTransform();
	camera.Position = { std::sin(angle) * 22.0f, 7.0f, std::cos(angle) * 22.0f };
	camera.LookAt({ 0.0f, 3.0f, 0.0f });

	m_Scene.Update(timestep);
	m_Renderer.Render(m_Scene);
}

void Windmills::OnImGuiRender()
{
	ImGui::SetNextWindowPos({ 10.0f, 420.0f }, ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Windmills", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::Text("%zu entities", m_Scene.GetEntityCount());
		if (ImGui::Button("Add 1000 boxes"))
		{
			m_Boxes = 1000;
			AddBoxes();
		}
	}
	ImGui::End();
}
