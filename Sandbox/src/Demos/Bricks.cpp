// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Bricks.h"

#include <glm/glm.hpp>
#include <imgui.h>

using namespace Engine;

namespace
{

	// Glows for a moment when something hits it.
	struct Brick
	{
			float Glow = 0.0f;

			void OnContactBegin(Entity /*entity*/, const Contact& contact)
			{
				Glow = std::max(Glow, std::min(contact.Speed / 15.0f, 1.0f));
			}

			void OnUpdate(Entity entity, Timestep timestep)
			{
				Glow = std::max(Glow - timestep * 1.5f, 0.0f);
				entity.Get<MeshComponent>().Color =
					glm::mix(glm::vec4(0.55f, 0.16f, 0.08f, 1.0f), glm::vec4(1.0f, 0.75f, 0.3f, 1.0f), Glow);
				// Bricks that were pushed off the ground
				if (entity.GetTransform().Position.y < -20.0f)
					entity.Destroy();
			}
	};

}

void Bricks::OnAttach()
{
	Entity sun = m_Scene.CreateEntity("Sun");
	sun.Add<SunLightComponent>();
	sun.GetTransform().LookAlong({ -0.5f, -0.8f, -0.6f });

	Entity ground = m_Scene.CreateEntity("Ground");
	ground.Add<MeshComponent>({ .Mesh = BasicShapes::Box, .Color = Color::Hex(0x808890) });
	ground.Add<ColliderComponent>({});
	ground.GetTransform() = { .Position = { 0.0f, -0.5f, 0.0f }, .Scale = { 60.0f, 1.0f, 40.0f } };

	Entity camera = m_Scene.CreateEntity("Camera");
	camera.Add<CameraComponent>({ .FieldOfView = glm::radians(45.0f) });
	camera.GetTransform().Position = { 9.0f, 6.0f, 20.0f };
	camera.GetTransform().LookAt({ 0.0f, 3.0f, 0.0f });
	BuildWall();
}

void Bricks::BuildWall()
{
	m_Scene.Each<Brick>([](Entity entity, Brick&) { entity.Destroy(); });
	constexpr glm::vec3 size = { 1.0f, 0.5f, 0.5f };
	for (int row = 0; row < m_Rows; row++)
	{
		for (int column = 0; column < 18; column++)
		{
			Entity brick = m_Scene.CreateEntity("Brick");
			brick.Add<MeshComponent>({ .Mesh = BasicShapes::Box });
			brick.Add<ColliderComponent>({ .Friction = 0.6f });
			brick.Add<RigidBodyComponent>({ .Mass = 2.0f });
			brick.Add<Brick>({});
			const float offset = row % 2 == 0 ? 0.0f : 0.5f;
			brick.GetTransform().Position = { (static_cast<float>(column) - 8.75f + offset) * size.x,
											  (static_cast<float>(row) + 0.5f) * size.y, 0.0f };
			brick.GetTransform().Scale = size;
		}
	}
}

void Bricks::ThrowBall()
{
	Entity ball = m_Scene.CreateEntity("Ball");
	ball.Add<MeshComponent>({ .Mesh = BasicShapes::Sphere, .Color = Color::Hex(0x3060C0) });
	ball.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Sphere });
	ball.Add<RigidBodyComponent>({ .Mass = 60.0f, .IsFast = true });
	ball.GetTransform() = { .Position = { m_Random.Range(-4.0f, 4.0f), 2.0f, 18.0f }, .Scale = glm::vec3(1.4f) };
	ball.Get<RigidBodyComponent>().Velocity = { m_Random.Range(-3.0f, 3.0f), m_Random.Range(3.0f, 6.0f), -26.0f };
}

void Bricks::OnFixedUpdate(Timestep step)
{
	m_TimeToBall -= step;
	if (m_TimeToBall < 0.0f)
	{
		ThrowBall();
		m_TimeToBall = 3.0f;
	}
	m_Scene.FixedUpdate(step);
}

void Bricks::OnUpdate(Timestep timestep)
{
	if (Input::IsKeyPressed(Key::Space))
		m_TimeToBall = 0.0f;
	m_Scene.Update(timestep);
	m_Renderer.Render(m_Scene);
}

void Bricks::OnImGuiRender()
{
	ImGui::SetNextWindowPos({ 10.0f, 420.0f }, ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Bricks", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::Text("%zu entities. Space throws a ball.", m_Scene.GetEntityCount());
		if (ImGui::Button("Build the wall again"))
			BuildWall();
	}
	ImGui::End();
}
