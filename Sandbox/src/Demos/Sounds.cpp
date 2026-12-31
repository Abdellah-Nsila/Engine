// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Sounds.h"

#include <glm/glm.hpp>
#include <imgui.h>

#include <array>
#include <cmath>

using namespace Engine;

namespace
{

	// These notes sound good together in any order.
	constexpr std::array Notes = { 0, 2, 4, 7, 9, 12, 14, 16 };
	constexpr float BarDistance = 1.1f;

	float GetBarPosition(size_t number)
	{
		return (static_cast<float>(number) - static_cast<float>(Notes.size() - 1) * 0.5f) * BarDistance;
	}

	// Plays its note and glows when something hits it.
	struct Bar
	{
			int Note = 0; // Half tones above the sound in the file
			float Glow = 0.0f;

			void OnContactBegin(Entity entity, const Contact& contact)
			{
				const float strength = std::min(contact.Speed / 9.0f, 1.0f);
				if (strength < 0.1f)
					return;
				Audio::Play(
					"sandbox/sounds/Bar.wav", { .Volume = strength,
												.Pitch = std::pow(2.0f, static_cast<float>(Note) / 12.0f),
												.Position = entity.GetTransform().Position });
				Glow = strength;
			}

			void OnUpdate(Entity entity, Timestep timestep)
			{
				Glow = std::max(Glow - timestep * 2.0f, 0.0f);
				entity.Get<MeshComponent>().Color = glm::mix(Color::Hex(0x8A4B22), Color::Hex(0xFFC860), Glow);
			}
	};

	struct Ball
	{
			void OnUpdate(Entity entity, Timestep)
			{
				if (entity.GetTransform().Position.y < -10.0f)
					entity.Destroy();
			}
	};

	// Drives in a circle. Its sound comes from a component, so it follows by itself.
	struct Machine
	{
			float Angle = 0.0f;

			void OnUpdate(Entity entity, Timestep timestep)
			{
				Angle += timestep * 0.6f;
				entity.GetTransform().Position = { std::sin(Angle) * 7.0f, 0.4f, 6.0f - std::cos(Angle) * 7.0f };
				entity.GetTransform().Rotation = glm::angleAxis(-Angle, glm::vec3(0.0f, 1.0f, 0.0f));
				entity.Get<SoundSourceComponent>().Pitch = 1.0f + 0.2f * std::sin(Angle * 3.0f);
			}
	};

}

void Sounds::OnAttach()
{
	Entity sun = m_Scene.CreateEntity("Sun");
	sun.Add<SunLightComponent>();
	sun.GetTransform().LookAlong({ -0.5f, -0.9f, -0.5f });

	Entity camera = m_Scene.CreateEntity("Camera");
	camera.Add<CameraComponent>({ .FieldOfView = glm::radians(50.0f) });
	camera.GetTransform().Position = { 0.0f, 4.0f, 10.0f };
	camera.GetTransform().LookAt({ 0.0f, 1.2f, 0.0f });

	Entity ground = m_Scene.CreateEntity("Ground");
	ground.Add<MeshComponent>({ .Mesh = BasicShapes::Plane, .Color = Color::Hex(0x5C6470) });
	ground.GetTransform().Scale = glm::vec3(60.0f);

	for (size_t i = 0; i < Notes.size(); i++)
	{
		Entity bar = m_Scene.CreateEntity("Bar");
		bar.Add<MeshComponent>({ .Mesh = BasicShapes::Box });
		bar.Add<ColliderComponent>({ .Bounciness = 0.7f });
		bar.Add<Bar>({ .Note = Notes[i] });
		// Low notes are long, as on a real instrument. All of them lean to the front a little.
		bar.GetTransform() = { .Position = { GetBarPosition(i), 1.0f, 0.0f },
							   .Rotation = glm::angleAxis(0.12f, glm::vec3(1.0f, 0.0f, 0.0f)),
							   .Scale = { 0.9f, 0.18f, 3.2f - 0.2f * static_cast<float>(i) } };
	}

	Entity machine = m_Scene.CreateEntity("Machine");
	machine.Add<MeshComponent>({ .Mesh = BasicShapes::Box, .Color = Color::Hex(0x2F7D6B) });
	machine.Add<SoundSourceComponent>(
		{ .Sound = AssetManager::GetHandle("sandbox/sounds/Machine.wav"), .Volume = 0.5f, .Range = 3.0f });
	machine.Add<Machine>({});
	machine.GetTransform().Scale = { 1.6f, 0.8f, 0.8f };

	Entity music = m_Scene.CreateEntity("Music");
	music.Add<SoundSourceComponent>({ .Sound = AssetManager::GetHandle("sandbox/sounds/Music.ogg"),
									  .Volume = 0.35f,
									  .IsEverywhere = true,
									  .Group = SoundGroup::Music });
	// The first ball must not wait for its file.
	(void)AssetManager::Get<Sound>(AssetManager::GetHandle("sandbox/sounds/Bar.wav"));
}

void Sounds::OnDetach()
{
	Audio::Reset();
}

void Sounds::DropBall()
{
	Entity ball = m_Scene.CreateEntity("Ball");
	ball.Add<MeshComponent>({ .Mesh = BasicShapes::Sphere, .Color = Color::Hex(0xE8E8F0) });
	ball.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Sphere, .Bounciness = 0.7f });
	ball.Add<RigidBodyComponent>({});
	ball.Add<Ball>({});
	const auto bar = static_cast<size_t>(m_Random.Range(0, static_cast<int>(Notes.size()) - 1));
	ball.GetTransform() = { .Position = { GetBarPosition(bar), 5.0f, -0.6f }, .Scale = glm::vec3(0.4f) };
}

void Sounds::OnFixedUpdate(Timestep step)
{
	m_TimeToBall -= step;
	if (m_TimeToBall < 0.0f)
	{
		DropBall();
		m_TimeToBall += 0.6f; // One beat of the music
	}
	m_Scene.FixedUpdate(step);
}

void Sounds::OnUpdate(Timestep timestep)
{
	m_Scene.Update(timestep);
	m_Renderer.Render(m_Scene);
}

void Sounds::OnImGuiRender()
{
	ImGui::SetNextWindowPos({ 10.0f, 10.0f }, ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Sounds", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		const auto addVolume = [](const char* name, SoundGroup group)
		{
			float volume = Audio::GetVolume(group);
			if (ImGui::SliderFloat(name, &volume, 0.0f, 1.0f))
				Audio::SetVolume(group, volume);
		};
		addVolume("Effects", SoundGroup::Effects);
		addVolume("Music", SoundGroup::Music);
		bool isPaused = Audio::IsPaused(SoundGroup::Music);
		if (ImGui::Checkbox("Pause the music", &isPaused))
			Audio::SetPaused(SoundGroup::Music, isPaused);
		ImGui::Text("%d sounds are playing.", Audio::GetPlayingCount());
	}
	ImGui::End();
}
