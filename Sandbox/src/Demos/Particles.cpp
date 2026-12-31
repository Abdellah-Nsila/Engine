// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Particles.h"

#include <glm/glm.hpp>
#include <imgui.h>

#include <cmath>

using namespace Engine;

namespace
{

	// Flies in a circle. Its flame stays behind in the air.
	struct Rocket
	{
			float Angle = 0.0f;

			void OnUpdate(Entity entity, Timestep timestep)
			{
				Angle += timestep * 2.2f;
				TransformComponent& place = entity.GetTransform();
				const glm::vec3 last = place.Position;
				place.Position = { std::sin(Angle) * 5.0f, 5.0f + std::sin(Angle * 2.0f),
								   -4.0f + std::cos(Angle) * 4.0f };
				if (place.Position != last)
					place.LookAt(place.Position * 2.0f - last);
			}
	};

	void AddFire(Scene& scene, const glm::vec3& position)
	{
		Entity fire = scene.CreateEntity("Fire");
		fire.GetTransform().Position = position;
		fire.Add<ParticleEmitterComponent>({ .Rate = 90.0f,
											 .Lifetime = 0.9f,
											 .Speed = 1.6f,
											 .Spread = glm::radians(10.0f),
											 .Radius = 0.3f,
											 .StartSize = 0.9f,
											 .EndSize = 0.1f,
											 .StartColor = Color::Hex(0xFF9A3C, 0.5f),
											 .EndColor = Color::Hex(0xE02A08, 0.0f),
											 .Brightness = 2.5f,
											 .FadeIn = 0.15f,
											 .IsAdditive = true });
		scene.CreateEntity("Sparks", fire)
			.Add<ParticleEmitterComponent>({ .Rate = 18.0f,
											 .Lifetime = 1.6f,
											 .Speed = 2.6f,
											 .Spread = glm::radians(28.0f),
											 .Radius = 0.3f,
											 .Gravity = -0.05f,
											 .StartSize = 0.05f,
											 .EndSize = 0.02f,
											 .StartColor = Color::Hex(0xFFB347),
											 .EndColor = Color::Hex(0xFF5010, 0.0f),
											 .Brightness = 8.0f,
											 .Stretch = 0.03f,
											 .IsAdditive = true });
		Entity smoke = scene.CreateEntity("Smoke", fire);
		smoke.GetTransform().Position.y = 1.0f;
		smoke.Add<ParticleEmitterComponent>({ .Rate = 10.0f,
											  .Lifetime = 3.0f,
											  .Speed = 1.1f,
											  .Spread = glm::radians(12.0f),
											  .Radius = 0.2f,
											  .StartSize = 0.6f,
											  .EndSize = 2.4f,
											  .StartColor = Color::Hex(0x30302E, 0.45f),
											  .EndColor = Color::Hex(0x585858, 0.0f),
											  .FadeIn = 0.2f });
		Entity light = scene.CreateEntity("Light", fire);
		light.GetTransform().Position.y = 0.8f;
		light.Add<PointLightComponent>({ .Color = Color::Hex(0xFF8A3C), .Intensity = 3.0f, .Range = 7.0f });
	}

	void AddFountain(Scene& scene, const glm::vec3& position)
	{
		Entity fountain = scene.CreateEntity("Fountain");
		fountain.GetTransform().Position = position;
		fountain.Add<ParticleEmitterComponent>({ .Rate = 500.0f,
												 .Lifetime = 1.35f,
												 .Speed = 6.5f,
												 .Spread = glm::radians(9.0f),
												 .Radius = 0.05f,
												 .Variation = 0.12f,
												 .Gravity = 1.0f,
												 .StartSize = 0.08f,
												 .EndSize = 0.22f,
												 .StartColor = Color::Hex(0xBFE4FF, 0.7f),
												 .EndColor = Color::Hex(0x7FC4F0, 0.1f),
												 .Stretch = 0.02f });
	}

	void AddSnow(Scene& scene)
	{
		Entity snow = scene.CreateEntity("Snow");
		snow.GetTransform().Position = { 0.0f, 4.0f, -4.0f };
		snow.Add<ParticleEmitterComponent>({ .Rate = 60.0f,
											 .Lifetime = 7.0f,
											 .Speed = 0.3f,
											 .Spread = glm::radians(180.0f),
											 .Radius = 9.0f,
											 .StartSize = 0.07f,
											 .EndSize = 0.07f,
											 .EndColor = { 1.0f, 1.0f, 1.0f, 0.0f },
											 .FadeIn = 0.2f });
	}

	void AddRocket(Scene& scene)
	{
		Entity rocket = scene.CreateEntity("Rocket");
		rocket.Add<MeshComponent>({ .Mesh = BasicShapes::Capsule, .Color = Color::Hex(0xC8D0DC) });
		rocket.GetTransform().Scale = { 0.3f, 0.3f, 0.8f };
		rocket.Add<Rocket>({});
		Entity flame = scene.CreateEntity("Flame", rocket);
		// Its up axis points to the back.
		flame.GetTransform() = { .Position = { 0.0f, 0.0f, 0.5f },
								 .Rotation = glm::angleAxis(glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f)),
								 .Scale = glm::vec3(1.0f / 0.3f, 1.0f / 0.8f, 1.0f / 0.3f) };
		flame.Add<ParticleEmitterComponent>({ .Rate = 350.0f,
											  .Lifetime = 0.45f,
											  .Speed = 2.0f,
											  .Spread = glm::radians(8.0f),
											  .Radius = 0.04f,
											  .StartSize = 0.42f,
											  .EndSize = 0.05f,
											  .StartColor = Color::Hex(0x6FB8FF, 0.6f),
											  .EndColor = Color::Hex(0x7A3CFF, 0.0f),
											  .Brightness = 4.0f,
											  .IsAdditive = true });
	}

	// Used again and again, so it is a scene of its own. It removes itself.
	void CreateExplosion(Scene& scene)
	{
		Entity flash = scene.CreateEntity("Explosion");
		flash.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											  .Burst = 40,
											  .Lifetime = 0.5f,
											  .Speed = 3.0f,
											  .Spread = glm::radians(180.0f),
											  .Radius = 0.3f,
											  .Drag = 3.0f,
											  .StartSize = 1.4f,
											  .EndSize = 0.4f,
											  .StartColor = Color::Hex(0xFFD080, 0.8f),
											  .EndColor = Color::Hex(0xFF3000, 0.0f),
											  .Brightness = 4.0f,
											  .IsAdditive = true,
											  .IsRemovedAtEnd = true });
		scene.CreateEntity("Sparks", flash)
			.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											 .Burst = 120,
											 .Lifetime = 1.3f,
											 .Speed = 7.0f,
											 .Spread = glm::radians(180.0f),
											 .Variation = 0.6f,
											 .Gravity = 0.8f,
											 .Drag = 0.8f,
											 .StartSize = 0.07f,
											 .EndSize = 0.03f,
											 .StartColor = Color::Hex(0xFFC060),
											 .EndColor = Color::Hex(0xFF4010, 0.0f),
											 .Brightness = 8.0f,
											 .Stretch = 0.04f,
											 .IsAdditive = true });
		scene.CreateEntity("Smoke", flash)
			.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											 .Burst = 24,
											 .Lifetime = 2.2f,
											 .Speed = 2.2f,
											 .Spread = glm::radians(180.0f),
											 .Radius = 0.3f,
											 .Gravity = -0.04f,
											 .Drag = 2.0f,
											 .StartSize = 0.8f,
											 .EndSize = 2.6f,
											 .StartColor = Color::Hex(0x282624, 0.6f),
											 .EndColor = Color::Hex(0x505050, 0.0f),
											 .FadeIn = 0.1f });
	}

}

void Particles::OnAttach()
{
	m_Scene.Settings.SkyBrightness = 0.12f;
	Entity sun = m_Scene.CreateEntity("Sun");
	sun.Add<SunLightComponent>({ .Color = Color::Hex(0x9FB4E8), .Intensity = 0.25f });
	sun.GetTransform().LookAlong({ -0.5f, -0.9f, -0.5f });

	Entity camera = m_Scene.CreateEntity("Camera");
	camera.Add<CameraComponent>({ .FieldOfView = glm::radians(50.0f) });
	camera.GetTransform().Position = { 0.0f, 3.2f, 9.0f };
	camera.GetTransform().LookAt({ 0.0f, 2.6f, -2.0f });

	Entity ground = m_Scene.CreateEntity("Ground");
	ground.Add<MeshComponent>({ .Mesh = BasicShapes::Plane, .Color = Color::Hex(0x6A7078) });
	ground.GetTransform().Scale = glm::vec3(60.0f);

	AddFire(m_Scene, { -4.5f, 0.1f, -1.0f });
	AddFountain(m_Scene, { 4.5f, 0.1f, -1.0f });
	AddSnow(m_Scene);
	AddRocket(m_Scene);
	CreateExplosion(m_Explosion);
}

void Particles::OnUpdate(Timestep timestep)
{
	m_TimeToExplosion -= timestep;
	if (m_TimeToExplosion < 0.0f)
	{
		Entity explosion = m_Scene.Instantiate(m_Explosion);
		explosion.GetTransform().Position = { m_Random.Range(-1.5f, 1.5f), m_Random.Range(1.5f, 2.5f), -2.0f };
		m_TimeToExplosion += 2.5f;
	}
	m_Scene.Update(timestep);
	m_Renderer.Render(m_Scene);
}

void Particles::OnImGuiRender()
{
	size_t count = 0;
	m_Scene.Each<ParticleEmitterComponent>([&](const ParticleEmitterComponent& emitter)
										   { count += emitter.Cloud.Particles.size(); });
	ImGui::SetNextWindowPos({ 10.0f, 10.0f }, ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Particles", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		ImGui::Text("%zu particles are flying.", count);
	ImGui::End();
}
