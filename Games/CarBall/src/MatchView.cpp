// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "MatchView.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <cmath>

using namespace Engine;

namespace CarBall
{

	namespace
	{

		constexpr glm::vec3 Right = { 1.0f, 0.0f, 0.0f };
		constexpr glm::vec3 Up = { 0.0f, 1.0f, 0.0f };

		// A bubble of light that grows and disappears
		struct Shockwave
		{
				float Size = 10.0f;
				float Duration = 0.5f;
				float Age = 0.0f;

				void OnUpdate(Entity entity, Timestep timestep)
				{
					Age += timestep;
					const float part = Age / Duration;
					if (part >= 1.0f)
					{
						entity.Destroy();
						return;
					}
					entity.GetTransform().Scale = glm::vec3(Size * (1.0f - (1.0f - part) * (1.0f - part)) + 0.1f);
					entity.Get<MeshComponent>().Color.a = (1.0f - part) * 0.55f;
				}
		};

		struct Flash
		{
				float Duration = 0.6f;
				float Age = 0.0f;
				float Intensity = 0.0f;

				void OnUpdate(Entity entity, Timestep timestep)
				{
					PointLightComponent& light = entity.Get<PointLightComponent>();
					if (Age == 0.0f)
						Intensity = light.Intensity;
					Age += timestep;
					if (Age >= Duration)
						entity.Destroy();
					else
						light.Intensity = Intensity * (1.0f - Age / Duration) * (1.0f - Age / Duration);
				}
		};

		// A flat ring on the ground
		MeshData CreateRing(float inner, float outer, uint32_t segments)
		{
			MeshData data;
			for (uint32_t i = 0; i <= segments; i++)
			{
				const float angle = static_cast<float>(i) / static_cast<float>(segments) * glm::two_pi<float>();
				const glm::vec3 direction(std::cos(angle), 0.0f, std::sin(angle));
				data.Vertices.push_back({ .Position = direction * inner });
				data.Vertices.push_back({ .Position = direction * outer });
				if (i < segments)
				{
					const uint32_t first = i * 2;
					for (const uint32_t offset : { 0u, 2u, 1u, 1u, 2u, 3u })
						data.Indices.push_back(first + offset);
				}
			}
			return data;
		}

		Entity FindBelow(Entity entity, std::string_view name)
		{
			for (Entity child : entity.GetChildren())
			{
				if (child.GetName() == name)
					return child;
				if (const Entity found = FindBelow(child, name))
					return found;
			}
			return {};
		}

		// Its up axis points to the back.
		TransformComponent PointBack(const glm::vec3& position)
		{
			return { .Position = position, .Rotation = glm::angleAxis(glm::half_pi<float>(), Right) };
		}

	}

	glm::vec4 GetTeamColor(Team team)
	{
		return team == Team::Blue ? Color::Hex(0x1E7BFF) : Color::Hex(0xFF7A14);
	}

	glm::vec4 GetCarColor(Team team, int number)
	{
		static constexpr std::array<uint32_t, 3> blue = { 0x0F62FF, 0x12B4E8, 0x5A3DF0 };
		static constexpr std::array<uint32_t, 3> orange = { 0xFF5A08, 0xFFB000, 0xE0201C };
		return Color::Hex((team == Team::Blue ? blue : orange)[static_cast<size_t>(number) % 3]);
	}

	MatchView::MatchView(Scene& scene, const Match& match) : m_Scene(scene), m_Match(match)
	{
		CreateMaterials();
		CreateLight();
		std::array<int, 2> numbers = { 0, 0 };
		for (const Player& player : match.GetPlayers())
			m_Cars.push_back(CreateCarParts(player, numbers[static_cast<size_t>(player.Side)]++));
		CreateBallParts();
		CreatePads();
		for (size_t i = 0; i < m_Crowd.size(); i++)
			m_Crowd[i] = scene.FindEntity(std::format("Crowd{}", i));
	}

	void MatchView::CreateMaterials()
	{
		const auto load = [](std::string_view name) { return AssetManager::Load<Texture>(name); };
		const AssetHandle bumps = AssetManager::GetDataImage(AssetManager::GetHandle("carball/textures/BallBumps.png"));
		AssetManager::Add(
			"carball/BallPaint", CreateRef<Material>(Material{
									 .Name = "BallPaint",
									 .BaseColorImage = load("carball/textures/Ball.png"),
									 .Metallic = 0.35f,
									 .Roughness = 0.38f,
									 .NormalImage = AssetManager::Load<Texture>(bumps),
									 .Emissive = glm::vec3(2.2f),
									 .EmissiveImage = load("carball/textures/BallGlow.png"),
								 }));
		AssetManager::Add("carball/BallMesh", CreateRef<Mesh>(CreateSphere(BallComponent::Radius, 48), "Ball"));
		AssetManager::Add("carball/RingMesh", CreateRef<Mesh>(CreateRing(0.82f, 1.0f, 48), "Ring"));
		AssetManager::Add(
			"carball/Light", CreateRef<Material>(Material{
								 .Name = "Light",
								 .Alpha = AlphaMode::Blend,
								 .IsDoubleSided = true,
								 .IsUnlit = true,
							 }));
		AssetManager::Add(
			"carball/PadBase", CreateRef<Material>(Material{
								   .Name = "PadBase",
								   .BaseColor = Color::Hex(0x2A2D34),
								   .Metallic = 0.7f,
								   .Roughness = 0.4f,
							   }));
		AssetManager::Add(
			"carball/PadGlow", CreateRef<Material>(Material{
								   .Name = "PadGlow",
								   .BaseColor = Color::Hex(0xFFB020),
								   .Roughness = 0.3f,
								   .Emissive = glm::vec3(Color::Hex(0xFF8A10)) * 4.0f,
							   }));
	}

	void MatchView::CreateLight()
	{
		Entity sun = m_Scene.CreateEntity("Floodlights");
		sun.Add<SunLightComponent>({ .Color = { 1.0f, 0.95f, 0.88f }, .Intensity = 1.35f });
		sun.GetTransform().LookAlong({ -0.45f, -0.8f, -0.3f });
		m_Scene.Settings.Sky.Clouds = 0.35f;
		m_Scene.Settings.Bloom = 0.06f;
	}

	MatchView::CarParts MatchView::CreateCarParts(const Player& player, int number)
	{
		CarParts parts;
		const Ref<Scene> model = AssetManager::Load<Scene>("carball/Car.glb");
		if (!model)
			return parts;
		parts.Model = m_Scene.Instantiate(*model, player.Car);
		if (const Entity paint = FindBelow(parts.Model, "Paint"))
			paint.Get<MeshComponent>().Color = GetCarColor(player.Side, number);
		static constexpr std::array<std::string_view, 4> wheels = { "Wheel FL", "Wheel FR", "Wheel BL", "Wheel BR" };
		for (size_t i = 0; i < 4; i++)
			parts.Wheels[i] = FindBelow(parts.Model, wheels[i]);

		const bool isBlue = player.Side == Team::Blue;
		parts.Flame = m_Scene.CreateEntity("Flame", player.Car);
		parts.Flame.GetTransform() = PointBack({ 0.0f, 0.062f, 0.60f });
		parts.Flame.Add<ParticleEmitterComponent>(
			{ .IsEmitting = false,
			  .Rate = 160.0f,
			  .Lifetime = 0.28f,
			  .Speed = 5.0f,
			  .Spread = glm::radians(7.0f),
			  .Radius = 0.03f,
			  .StartSize = 0.34f,
			  .EndSize = 0.06f,
			  .StartColor = isBlue ? Color::Hex(0x7CC8FF, 0.75f) : Color::Hex(0xFFC060, 0.75f),
			  .EndColor = isBlue ? Color::Hex(0x1040FF, 0.0f) : Color::Hex(0xFF3008, 0.0f),
			  .Brightness = 3.5f,
			  .IsAdditive = true });
		parts.Light = m_Scene.CreateEntity("Flame light", player.Car);
		parts.Light.GetTransform().Position = { 0.0f, 0.15f, 1.0f };
		parts.Light.Add<PointLightComponent>(
			{ .Color = isBlue ? glm::vec3(0.3f, 0.6f, 1.0f) : glm::vec3(1.0f, 0.5f, 0.15f),
			  .Intensity = 0.0f,
			  .Range = 5.0f });
		for (size_t i = 0; i < 2; i++)
		{
			const float side = i == 0 ? -1.0f : 1.0f;
			parts.Trails[i] = m_Scene.CreateEntity("Trail", player.Car);
			parts.Trails[i].GetTransform().Position = { side * 0.34f, 0.0f, 0.5f };
			parts.Trails[i].Add<ParticleEmitterComponent>(
				{ .IsEmitting = false,
				  .Rate = 450.0f, // At full speed, that is one every 5 cm.
				  .Lifetime = 0.45f,
				  .Speed = 0.0f,
				  .Variation = 0.0f,
				  .StartSize = 0.13f,
				  .EndSize = 0.03f,
				  .StartColor = glm::vec4(glm::vec3(GetTeamColor(player.Side)) + 0.15f, 0.28f),
				  .EndColor = glm::vec4(glm::vec3(GetTeamColor(player.Side)), 0.0f),
				  .Brightness = 2.0f,
				  .IsAdditive = true });
			parts.Smoke[i] = m_Scene.CreateEntity("Smoke", player.Car);
			parts.Smoke[i].GetTransform().Position = { side * 0.33f, -0.12f, 0.36f };
			parts.Smoke[i].Add<ParticleEmitterComponent>({ .IsEmitting = false,
														   .Rate = 45.0f,
														   .Lifetime = 0.8f,
														   .Speed = 0.7f,
														   .Spread = glm::radians(50.0f),
														   .StartSize = 0.22f,
														   .EndSize = 0.8f,
														   .StartColor = { 0.75f, 0.78f, 0.8f, 0.22f },
														   .EndColor = { 0.8f, 0.8f, 0.8f, 0.0f },
														   .FadeIn = 0.1f,
														   .Spin = 1.0f });
		}
		parts.JumpCount = player.Car.Get<CarComponent>().JumpCount;
		return parts;
	}

	void MatchView::CreateBallParts()
	{
		m_Match.GetBall().Add<MeshComponent>({ .Mesh = AssetManager::GetHandle("carball/BallMesh"),
											   .Materials = { AssetManager::GetHandle("carball/BallPaint") } });
		m_BallTrail = m_Scene.CreateEntity("Ball trail", m_Match.GetBall());
		m_BallTrail.Add<ParticleEmitterComponent>({ .IsEmitting = false,
													.Rate = 90.0f,
													.Lifetime = 0.55f,
													.Speed = 0.3f,
													.Spread = glm::pi<float>(),
													.Radius = 0.25f,
													.StartSize = 1.1f,
													.EndSize = 0.2f,
													.StartColor = { 1.0f, 1.0f, 1.0f, 0.16f },
													.EndColor = { 1.0f, 1.0f, 1.0f, 0.0f },
													.Brightness = 1.6f,
													.IsAdditive = true });
		m_BallMarker = m_Scene.CreateEntity("Ball marker");
		m_BallMarker.Add<MeshComponent>({ .Mesh = AssetManager::GetHandle("carball/RingMesh"),
										  .Materials = { AssetManager::GetHandle("carball/Light") },
										  .CastsShadow = false });
	}

	void MatchView::CreatePads()
	{
		const AssetHandle base = AssetManager::GetHandle("carball/PadBase");
		const AssetHandle glow = AssetManager::GetHandle("carball/PadGlow");
		const Entity group = m_Scene.CreateEntity("Pads");
		for (size_t i = 0; i < m_Pads.size(); i++)
		{
			const PadState& pad = m_Match.GetPads()[i];
			const float size = pad.IsLarge ? 2.6f : 1.15f;
			Entity plate = m_Scene.CreateEntity("Pad", group);
			plate.GetTransform() = { .Position = { pad.Position.x, 0.015f, pad.Position.y },
									 .Scale = { size, 0.05f, size } };
			plate.Add<MeshComponent>({ .Mesh = BasicShapes::Cylinder, .Materials = { base }, .CastsShadow = false });
			Entity& light = m_Pads[i].Glow;
			light = m_Scene.CreateEntity("Pad glow", group);
			light.Add<MeshComponent>({ .Mesh = pad.IsLarge ? BasicShapes::Sphere : BasicShapes::Cylinder,
									   .Materials = { glow },
									   .CastsShadow = false });
			if (pad.IsLarge)
				light.Add<PointLightComponent>({ .Color = { 1.0f, 0.55f, 0.12f }, .Intensity = 5.0f, .Range = 6.0f });
		}
	}

	void MatchView::Update(float time)
	{
		m_Time += time;
		m_Joy = std::max(m_Joy - time * 0.22f, 0.0f);
		for (size_t i = 0; i < m_Cars.size(); i++)
			if (m_Cars[i].Model)
				UpdateCar(m_Match.GetPlayers()[i], m_Cars[i], time);
		UpdateBall(time);
		UpdatePads(time);
		UpdateCrowd();
	}

	void MatchView::UpdateCar(const Player& player, CarParts& parts, float time)
	{
		const CarComponent& car = player.Car.Get<CarComponent>();
		for (size_t i = 0; i < 4; i++)
		{
			if (!parts.Wheels[i])
				continue;
			const CarComponent::Wheel& wheel = car.Wheels[i];
			TransformComponent& place = parts.Wheels[i].GetTransform();
			// The springs jump to their full length in the air. Nobody wants to see that.
			const float height = 0.208f - std::clamp(wheel.Length, 0.17f, 0.31f);
			place.Position.y = glm::mix(place.Position.y, height, 1.0f - std::exp(-30.0f * time));
			// A frozen car has no steps, but its wheels already turn.
			const float turn = car.IsFrozen && i < 2 ? car.Controls.Steer * 0.5f : wheel.Turn;
			place.Rotation = glm::angleAxis(-turn, Up) * glm::angleAxis(-wheel.Roll, Right);
		}

		const bool isThere = !car.IsDemolished;
		const float speed = glm::length(player.Car.Get<RigidBodyComponent>().Velocity);
		parts.Flame.Get<ParticleEmitterComponent>().IsEmitting = car.IsBoosting && isThere;
		PointLightComponent& light = parts.Light.Get<PointLightComponent>();
		light.Intensity = car.IsBoosting && isThere ? 2.2f + 0.5f * std::sin(m_Time * 70.0f) : 0.0f;
		for (size_t i = 0; i < 2; i++)
		{
			parts.Trails[i].Get<ParticleEmitterComponent>().IsEmitting = car.IsSupersonic && isThere;
			const CarComponent::Wheel& wheel = car.Wheels[i + 2];
			parts.Smoke[i].Get<ParticleEmitterComponent>().IsEmitting =
				isThere && wheel.HasContact && std::abs(wheel.Slip) > 2.5f && speed > 4.0f;
		}

		const glm::vec3 position = player.Car.GetTransform().Position;
		if (car.JumpCount != parts.JumpCount || (car.IsOnGround && !parts.WasOnGround))
			AddDust(position - player.Car.GetTransform().GetUp() * 0.15f, 8);
		parts.JumpCount = car.JumpCount;
		parts.WasOnGround = car.IsOnGround;
	}

	void MatchView::UpdateBall(float time)
	{
		const Entity ball = m_Match.GetBall();
		const glm::vec3 position = ball.GetSmoothTransform()[3];
		const float speed = glm::length(ball.Get<RigidBodyComponent>().Velocity);
		ParticleEmitterComponent& trail = m_BallTrail.Get<ParticleEmitterComponent>();
		trail.IsEmitting = m_Match.HasBall() && speed > 16.0f;
		trail.StartColor =
			glm::mix(trail.StartColor, glm::vec4(glm::vec3(m_BallColor), 0.16f), std::min(time * 8.0f, 1.0f));

		// The marker shows where a ball in the air will be above the ground.
		const float height = position.y - BallComponent::Radius;
		TransformComponent& marker = m_BallMarker.GetTransform();
		marker.Position = { position.x, 0.03f, position.z };
		marker.Scale = glm::vec3(glm::mix(1.0f, 2.2f, std::clamp(height / 15.0f, 0.0f, 1.0f)));
		const float strength = m_Match.HasBall() ? std::clamp(height * 0.4f, 0.0f, 0.6f) : 0.0f;
		m_BallMarker.Get<MeshComponent>().Color = { 1.0f, 1.0f, 1.0f, strength };
	}

	void MatchView::UpdatePads(float time)
	{
		for (size_t i = 0; i < m_Pads.size(); i++)
		{
			const PadState& pad = m_Match.GetPads()[i];
			PadParts& parts = m_Pads[i];
			const float wanted = pad.TimeToReturn > 0.0f ? 0.0f : 1.0f;
			parts.Size += (wanted - parts.Size) * std::min(time * 9.0f, 1.0f);
			const float size = std::max(parts.Size, 0.001f);
			TransformComponent& place = parts.Glow.GetTransform();
			if (pad.IsLarge)
			{
				const float height = 1.0f + 0.08f * std::sin(m_Time * 2.0f + static_cast<float>(i));
				place.Position = { pad.Position.x, height, pad.Position.y };
				place.Scale = glm::vec3(0.8f * size);
				parts.Glow.Get<PointLightComponent>().Intensity = 5.0f * parts.Size;
			}
			else
			{
				place.Position = { pad.Position.x, 0.03f + 0.02f * size, pad.Position.y };
				place.Scale = { 0.75f * size, 0.06f * size, 0.75f * size };
			}
		}
	}

	void MatchView::UpdateCrowd()
	{
		for (size_t i = 0; i < m_Crowd.size(); i++)
		{
			if (!m_Crowd[i])
				continue;
			// Every group jumps at another moment.
			const float phase = m_Time * (7.0f + static_cast<float>(i) * 0.6f) + static_cast<float>(i) * 1.7f;
			const float calm = 0.02f * std::sin(m_Time * 1.7f + static_cast<float>(i) * 2.1f);
			m_Crowd[i].GetTransform().Position.y =
				calm + std::abs(std::sin(phase)) * 0.45f * std::min(m_Joy * 2.0f, 1.0f);
		}
	}

	void MatchView::Handle(const MatchEvent& event)
	{
		using Kind = MatchEvent::Kind;
		switch (event.Type)
		{
			case Kind::Start: m_BallColor = Color::White; break;
			case Kind::Hit:
				m_BallColor = GetTeamColor(event.Side);
				if (event.Strength > 5.0f)
					AddSparks(
						event.Position, static_cast<int>(std::min(event.Strength, 30.0f)),
						3.0f + event.Strength * 0.25f, Color::Hex(0xFFE0A0));
				break;
			case Kind::Bounce:
				if (event.Strength > 8.0f)
					AddDust(event.Position, static_cast<int>(std::min(event.Strength, 24.0f)));
				break;
			case Kind::SmallPad:
			case Kind::LargePad:
				AddSparks(event.Position, event.Type == Kind::LargePad ? 40 : 12, 4.0f, Color::Hex(0xFFB030));
				break;
			case Kind::Bump: AddSparks(event.Position, 14, 5.0f, Color::Hex(0xFFD080)); break;
			case Kind::Demolition: AddExplosion(event.Position, Color::Hex(0xFF8A30), 0.45f); break;
			case Kind::Return: AddSparks(event.Position, 30, 4.0f, GetTeamColor(event.Side)); break;
			case Kind::Shot:
			case Kind::Save: m_Joy = std::max(m_Joy, 0.3f); break;
			case Kind::Goal:
				AddExplosion(event.Position, GetTeamColor(event.Side), 1.0f);
				m_Joy = 1.0f;
				break;
			case Kind::Finished: m_Joy = 1.0f; break;
			case Kind::Countdown:
			case Kind::Overtime: break;
		}
	}

	void MatchView::AddSparks(const glm::vec3& position, int count, float speed, const glm::vec4& color)
	{
		Entity sparks = m_Scene.CreateEntity("Sparks");
		sparks.GetTransform().Position = position;
		sparks.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											   .Burst = count,
											   .Lifetime = 0.45f,
											   .Speed = speed,
											   .Spread = glm::pi<float>(),
											   .Radius = 0.1f,
											   .Variation = 0.6f,
											   .Gravity = 1.0f,
											   .StartSize = 0.07f,
											   .EndSize = 0.02f,
											   .StartColor = color,
											   .EndColor = glm::vec4(glm::vec3(color), 0.0f),
											   .Brightness = 6.0f,
											   .Stretch = 0.03f,
											   .IsAdditive = true,
											   .IsRemovedAtEnd = true });
	}

	void MatchView::AddDust(const glm::vec3& position, int count)
	{
		Entity dust = m_Scene.CreateEntity("Dust");
		dust.GetTransform().Position = position;
		dust.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											 .Burst = count,
											 .Lifetime = 0.7f,
											 .Speed = 1.6f,
											 .Spread = glm::radians(85.0f),
											 .Radius = 0.3f,
											 .Drag = 2.0f,
											 .StartSize = 0.2f,
											 .EndSize = 0.7f,
											 .StartColor = { 0.75f, 0.78f, 0.72f, 0.2f },
											 .EndColor = { 0.8f, 0.8f, 0.75f, 0.0f },
											 .FadeIn = 0.05f,
											 .IsRemovedAtEnd = true });
	}

	void MatchView::AddExplosion(const glm::vec3& position, const glm::vec4& color, float size)
	{
		const auto amount = [&](float count) { return static_cast<int>(count * (0.3f + 0.7f * size)); };
		const glm::vec3 bright = glm::vec3(color);
		Entity center = m_Scene.CreateEntity("Explosion");
		center.GetTransform().Position = position;
		center.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											   .Burst = amount(90.0f),
											   .Lifetime = 1.0f,
											   .Speed = 15.0f * size,
											   .Spread = glm::pi<float>(),
											   .Radius = 0.8f * size,
											   .Variation = 0.6f,
											   .Drag = 3.0f,
											   .StartSize = 3.6f * size,
											   .EndSize = 0.4f * size,
											   .StartColor = glm::vec4(bright + 0.12f, 0.5f),
											   .EndColor = glm::vec4(bright, 0.0f),
											   .Brightness = 2.5f,
											   .IsAdditive = true,
											   .IsRemovedAtEnd = true });
		m_Scene.CreateEntity("Sparks", center)
			.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											 .Burst = amount(160.0f),
											 .Lifetime = 1.5f,
											 .Speed = 26.0f * size,
											 .Spread = glm::pi<float>(),
											 .Variation = 0.7f,
											 .Gravity = 1.0f,
											 .Drag = 0.8f,
											 .StartSize = 0.16f * std::sqrt(size),
											 .EndSize = 0.03f,
											 .StartColor = glm::vec4(bright + 0.3f, 1.0f),
											 .EndColor = glm::vec4(bright, 0.0f),
											 .Brightness = 7.0f,
											 .Stretch = 0.03f,
											 .IsAdditive = true,
											 .IsRemovedAtEnd = true });
		m_Scene.CreateEntity("Smoke", center)
			.Add<ParticleEmitterComponent>({ .Rate = 0.0f,
											 .Burst = amount(26.0f),
											 .Lifetime = 2.2f,
											 .Speed = 6.0f * size,
											 .Spread = glm::pi<float>(),
											 .Radius = 1.0f * size,
											 .Gravity = -0.1f,
											 .Drag = 2.0f,
											 .StartSize = 1.5f * size,
											 .EndSize = 5.0f * size,
											 .StartColor = { 0.12f, 0.12f, 0.14f, 0.35f },
											 .EndColor = { 0.3f, 0.3f, 0.32f, 0.0f },
											 .FadeIn = 0.1f,
											 .Spin = 0.5f,
											 .IsRemovedAtEnd = true,
											 .Layer = -1 });

		Entity wave = m_Scene.CreateEntity("Shockwave");
		wave.GetTransform().Position = position;
		wave.Add<MeshComponent>({ .Mesh = BasicShapes::Sphere,
								  .Materials = { AssetManager::GetHandle("carball/Light") },
								  .Color = glm::vec4(bright, 0.5f),
								  .CastsShadow = false });
		wave.Add<Shockwave>({ .Size = 26.0f * size });
		Entity flash = m_Scene.CreateEntity("Flash");
		flash.GetTransform().Position = position;
		flash.Add<PointLightComponent>({ .Color = bright + 0.1f, .Intensity = 220.0f * size, .Range = 34.0f * size });
		flash.Add<Flash>({ .Duration = 0.9f });
	}

}
