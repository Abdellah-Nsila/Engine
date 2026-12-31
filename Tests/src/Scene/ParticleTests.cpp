// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/BasicShapes.h"
#include "Engine/Renderer/Color.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/ParticleEmitterComponent.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/SceneRenderer.h"
#include "Engine/Scene/SceneSerializer.h"
#include "TestGraphics.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <functional>

using namespace Engine;

namespace
{

	constexpr float Frame = 1.0f / 60.0f;
	constexpr glm::vec4 Red = { 1.0f, 0.0f, 0.0f, 1.0f };
	constexpr glm::vec4 Green = { 0.0f, 1.0f, 0.0f, 1.0f };

	void Run(Scene& scene, float seconds, float step = Frame)
	{
		const long count = std::lround(seconds / step);
		for (long i = 0; i < count; i++)
			scene.Update(step);
	}

	// Without anything random
	ParticleEmitterComponent CreateExact()
	{
		return { .Rate = 100.0f, .Lifetime = 1.0f, .Speed = 2.0f, .Spread = 0.0f, .Variation = 0.0f };
	}

	const std::vector<Particle>& GetParticles(Entity entity)
	{
		return entity.Get<ParticleEmitterComponent>().Cloud.Particles;
	}

	glm::quat TurnRight(float angle)
	{
		return glm::angleAxis(-angle, glm::vec3(0.0f, 0.0f, 1.0f));
	}

	class ParticleFixture : public Tests::GraphicsFixture
	{
		protected:
			ParticleFixture()
			{
				m_Scene.Settings.ToneMapping = ToneMapping::None;
				m_Scene.Settings.Bloom = 0.0f;
				m_Camera = m_Scene.CreateEntity("Camera");
			}

			void UseFlatCamera(const glm::vec4& background = Color::Black)
			{
				m_Camera.Add<CameraComponent>(
					{ .View = CameraComponent::ViewType::Flat, .Height = 10.0f, .BackgroundColor = background });
			}

			Image Draw()
			{
				const Ref<Framebuffer> target = CreateTarget();
				for (int i = 0; i < 2; i++) // The first image starts to load the files.
				{
					m_Device->BeginFrame();
					CHECK(m_Renderer.Render(m_Scene, target.get()));
					m_Device->EndFrame();
					AssetManager::WaitForAll();
				}
				return ReadImage(*target->GetColor());
			}

			// Relative to the middle of the image
			static glm::ivec3 GetColor(const Image& image, int x, int y)
			{
				const std::span<const uint8_t> pixel = image.GetPixel(
					static_cast<uint32_t>(int(Width) / 2 + x), static_cast<uint32_t>(int(Height) / 2 + y));
				return { pixel[0], pixel[1], pixel[2] };
			}

			static bool IsNear(const glm::ivec3& a, const glm::ivec3& b, int tolerance = 6)
			{
				return glm::all(glm::lessThanEqual(glm::abs(a - b), glm::ivec3(tolerance)));
			}

			Scene m_Scene;
			Entity m_Camera;
			SceneRenderer m_Renderer;
	};

}

TEST_CASE("Particles: there are as many as the rate and the lifetime say")
{
	for (const float step : { 1.0f / 144.0f, 1.0f / 60.0f, 1.0f / 20.0f })
	{
		CAPTURE(step);
		Scene scene;
		Entity entity = scene.CreateEntity();
		ParticleEmitterComponent emitter = CreateExact();
		emitter.Lifetime = 0.5f;
		entity.Add<ParticleEmitterComponent>(emitter);
		Run(scene, 0.25f, step);
		CHECK(std::abs(int(GetParticles(entity).size()) - 25) <= 1);
		Run(scene, 2.0f, step);
		CHECK(std::abs(int(GetParticles(entity).size()) - 50) <= 1);
		// The oldest first, and evenly spread over the whole life
		CHECK(GetParticles(entity).front().Age > 0.95f);
		CHECK(GetParticles(entity)[25].Age == doctest::Approx(0.5f).epsilon(0.06));
		CHECK(GetParticles(entity).back().Age < 0.05f);

		entity.Get<ParticleEmitterComponent>().IsEmitting = false;
		Run(scene, 0.25f, step);
		CHECK(std::abs(int(GetParticles(entity).size()) - 25) <= 1);
		CHECK_FALSE(entity.Get<ParticleEmitterComponent>().IsFinished());
		Run(scene, 0.3f, step);
		CHECK(GetParticles(entity).empty());
		CHECK(entity.Get<ParticleEmitterComponent>().IsFinished());
	}
}

TEST_CASE("Particles: they fly in the direction of the entity, fall, and get slower")
{
	Scene scene;
	const auto add = [&](const std::function<void(ParticleEmitterComponent&)>& change)
	{
		Entity entity = scene.CreateEntity();
		ParticleEmitterComponent emitter = CreateExact();
		emitter.IsEmitting = false;
		emitter.Lifetime = 10.0f;
		change(emitter);
		entity.Add<ParticleEmitterComponent>(emitter);
		return entity;
	};
	const Entity up = add([](auto&) {});
	const Entity falling = add([](auto& emitter) { emitter.Gravity = 1.0f; });
	const Entity slowed = add([](auto& emitter) { emitter.Drag = 1.0f; });
	const Entity turned = add([](auto&) {});
	turned.GetTransform().Rotation = TurnRight(glm::half_pi<float>());
	turned.GetTransform().Scale = glm::vec3(3.0f);
	for (const Entity entity : { up, falling, slowed, turned })
		entity.Get<ParticleEmitterComponent>().Emit(1);
	Run(scene, Frame);
	Run(scene, 1.0f);

	REQUIRE(GetParticles(up).size() == 1);
	CHECK(glm::distance(GetParticles(up)[0].Position, { 0.0f, 2.0f, 0.0f }) < 0.001f);
	CHECK(glm::distance(GetParticles(falling)[0].Position, { 0.0f, 2.0f - 9.81f * 0.5f, 0.0f }) < 0.1f);
	CHECK(GetParticles(slowed)[0].Velocity.y == doctest::Approx(2.0f * std::exp(-1.0f)));
	CHECK(GetParticles(slowed)[0].Position.y == doctest::Approx(2.0f * (1.0f - std::exp(-1.0f))).epsilon(0.02));
	// The scale of the entity makes the effect larger, and with that also faster.
	CHECK(glm::distance(GetParticles(turned)[0].Position, { 6.0f, 0.0f, 0.0f }) < 0.001f);
	CHECK(GetParticles(turned)[0].Size == doctest::Approx(3.0f));
}

TEST_CASE("Particles: the spread is the largest angle from the direction")
{
	Scene scene;
	// The id seeds the random numbers. A new one in every run would leave no particle close to
	// 180 degrees in one run of fifty.
	Entity entity = scene.CreateEntity(UUID(1), "Emitter");
	ParticleEmitterComponent emitter = CreateExact();
	emitter.IsEmitting = false;
	emitter.Radius = 0.5f;
	const auto emit = [&](float spread)
	{
		emitter.Spread = glm::radians(spread);
		entity.Add<ParticleEmitterComponent>(emitter);
		entity.Get<ParticleEmitterComponent>().Emit(2000);
		Run(scene, Frame);
		REQUIRE(GetParticles(entity).size() == 2000);
	};
	const auto getLargestAngle = [&]
	{
		float result = 0.0f;
		for (const Particle& particle : GetParticles(entity))
			result = std::max(result, std::acos(std::clamp(particle.Velocity.y / 2.0f, -1.0f, 1.0f)));
		return glm::degrees(result);
	};
	const auto getMiddle = [&]
	{
		glm::vec3 sum(0.0f);
		for (const Particle& particle : GetParticles(entity))
			sum += particle.Velocity / 2.0f;
		return sum / 2000.0f;
	};

	emit(30.0f);
	CHECK(getLargestAngle() < 30.01f);
	CHECK(getLargestAngle() > 28.0f);
	CHECK(std::abs(getMiddle().x) < 0.03f);
	CHECK(std::abs(getMiddle().z) < 0.03f);
	emit(180.0f);
	CHECK(getLargestAngle() > 175.0f);
	CHECK(glm::length(getMiddle()) < 0.06f);
	float farthest = 0.0f;
	for (const Particle& particle : GetParticles(entity))
		farthest = std::max(farthest, glm::length(particle.Position));
	CHECK(farthest < 0.501f);
	CHECK(farthest > 0.48f);

	// In a 2D scene, everything stays in the picture.
	scene.CreateEntity().Add<CameraComponent>({ .View = CameraComponent::ViewType::Flat });
	entity.GetTransform().Rotation = TurnRight(glm::half_pi<float>());
	emit(30.0f);
	float lowest = 0.0f;
	float highest = 0.0f;
	for (const Particle& particle : GetParticles(entity))
	{
		CHECK(particle.Position.z == 0.0f);
		CHECK(particle.Velocity.z == 0.0f);
		CHECK(glm::length(particle.Velocity) == doctest::Approx(2.0f));
		const float angle = glm::degrees(std::atan2(particle.Velocity.y, particle.Velocity.x));
		lowest = std::min(lowest, angle);
		highest = std::max(highest, angle);
	}
	CHECK(lowest == doctest::Approx(-30.0f).epsilon(0.05));
	CHECK(highest == doctest::Approx(30.0f).epsilon(0.05));
}

TEST_CASE("Particles: a fast emitter leaves an even trail, but none when it jumps")
{
	Scene scene;
	Entity entity = scene.CreateEntity();
	ParticleEmitterComponent emitter = CreateExact();
	emitter.Rate = 600.0f;
	emitter.Speed = 0.0f;
	entity.Add<ParticleEmitterComponent>(emitter);
	Run(scene, Frame);
	for (int i = 0; i < 30; i++)
	{
		entity.GetTransform().Position.x += 20.0f * Frame;
		Run(scene, Frame);
	}
	const auto getPlaces = [&]
	{
		std::vector<float> places;
		for (const Particle& particle : GetParticles(entity))
			places.push_back(particle.Position.x);
		std::ranges::sort(places);
		return places;
	};
	// The ten from before the first move are all at 0.
	const std::vector<float> trail = getPlaces();
	REQUIRE(trail.size() > 300);
	for (size_t i = 11; i < trail.size(); i++)
		CHECK(trail[i] - trail[i - 1] == doctest::Approx(20.0f / 600.0f).epsilon(0.02));

	entity.GetTransform().Position.x = 100.0f;
	Run(scene, Frame);
	const std::vector<float> places = getPlaces();
	CHECK(std::ranges::count_if(places, [](float x) { return x > 10.1f && x < 99.9f; }) == 0);
	CHECK(places.back() == doctest::Approx(100.0f));
}

TEST_CASE("Particles: attached ones move with their entity")
{
	Scene scene;
	Entity entity = scene.CreateEntity();
	ParticleEmitterComponent emitter = CreateExact();
	emitter.IsAttached = true;
	emitter.Gravity = 1.0f;
	emitter.Speed = 0.0f;
	emitter.IsEmitting = false;
	entity.Add<ParticleEmitterComponent>(emitter);
	// Down in the world is to the right for this one.
	entity.GetTransform().Rotation = TurnRight(-glm::half_pi<float>());
	entity.GetTransform().Scale = glm::vec3(2.0f);
	entity.Get<ParticleEmitterComponent>().Emit(1);
	Run(scene, Frame);
	Run(scene, 0.5f);
	entity.GetTransform().Position = { 50.0f, 0.0f, 0.0f };
	Run(scene, Frame);
	const glm::vec3 place = entity.GetWorldTransform() * glm::vec4(GetParticles(entity).at(0).Position, 1.0f);
	CHECK(place.x == doctest::Approx(50.0f));
	CHECK(place.y == doctest::Approx(-9.81f * 0.5f * 0.517f * 0.517f).epsilon(0.08));
}

TEST_CASE("Particles: a burst comes each time that the emitter starts")
{
	Scene scene;
	Entity entity = scene.CreateEntity();
	ParticleEmitterComponent emitter = CreateExact();
	emitter.Rate = 0.0f;
	emitter.Burst = 25;
	emitter.Lifetime = 0.5f;
	CHECK_FALSE(emitter.IsFinished());
	entity.Add<ParticleEmitterComponent>(emitter);
	Run(scene, 0.25f);
	CHECK(GetParticles(entity).size() == 25);
	Run(scene, 0.5f);
	CHECK(entity.Get<ParticleEmitterComponent>().IsFinished());
	entity.Get<ParticleEmitterComponent>().IsEmitting = false;
	Run(scene, Frame);
	CHECK(GetParticles(entity).empty());
	entity.Get<ParticleEmitterComponent>().IsEmitting = true;
	Run(scene, Frame);
	CHECK(GetParticles(entity).size() == 25);
	entity.Get<ParticleEmitterComponent>().Emit(5);
	Run(scene, Frame);
	CHECK(GetParticles(entity).size() == 30);
}

TEST_CASE("Particles: an effect disappears after its last particle")
{
	Scene explosion("Explosion");
	Entity root = explosion.CreateEntity("Explosion");
	ParticleEmitterComponent emitter = CreateExact();
	emitter.Rate = 0.0f;
	emitter.Burst = 10;
	emitter.Lifetime = 0.2f;
	emitter.IsRemovedAtEnd = true;
	root.Add<ParticleEmitterComponent>(emitter);
	emitter.Lifetime = 0.6f;
	emitter.IsRemovedAtEnd = false;
	explosion.CreateEntity("Smoke", root).Add<ParticleEmitterComponent>(emitter);

	Scene scene;
	Entity lamp = scene.CreateEntity("Lamp");
	lamp.Add<ParticleEmitterComponent>(emitter); // Stays, because nobody said that it should go.
	scene.Instantiate(explosion);
	Run(scene, 0.4f);
	CHECK(scene.FindEntity("Explosion"));
	Run(scene, 0.3f);
	CHECK_FALSE(scene.FindEntity("Explosion"));
	CHECK_FALSE(scene.FindEntity("Smoke"));
	CHECK(lamp);

	// An editor shows the effect without removing it.
	root = explosion.FindEntity("Explosion");
	for (int i = 0; i < 60; i++)
		UpdateParticles(root, Frame, false);
	CHECK(root);
	CHECK(root.Get<ParticleEmitterComponent>().IsFinished());
}

TEST_CASE("Particles: copies and files contain the values, but nothing that flies")
{
	Scene scene;
	Entity entity = scene.CreateEntity("Fire");
	entity.Add<ParticleEmitterComponent>({ .Rate = 123.0f, .Spread = 0.5f, .StartColor = Red, .IsAdditive = true });
	Run(scene, 0.5f);
	CHECK(GetParticles(entity).size() > 50);

	const Scope<Scene> copy = scene.Copy();
	CHECK(GetParticles(copy->FindEntity("Fire")).empty());
	CHECK(copy->FindEntity("Fire").Get<ParticleEmitterComponent>().Rate == 123.0f);

	const Scope<Scene> loaded = SceneSerializer::FromText(SceneSerializer::ToText(scene), "Test");
	REQUIRE(loaded);
	const auto& emitter = loaded->FindEntity("Fire").Get<ParticleEmitterComponent>();
	CHECK(emitter.Cloud.Particles.empty());
	CHECK(emitter.Rate == 123.0f);
	CHECK(emitter.Spread == doctest::Approx(0.5f));
	CHECK(emitter.StartColor == Red);
	CHECK(emitter.IsAdditive);
}

TEST_CASE("Particles: a wrong number does not stop the game")
{
	Scene scene;
	Entity entity = scene.CreateEntity();
	entity.Add<ParticleEmitterComponent>({ .Rate = 1.0e9f, .Lifetime = 0.0f, .Speed = 1.0e6f });
	Run(scene, 0.1f);
	entity.Get<ParticleEmitterComponent>().Lifetime = 100.0f;
	entity.Get<ParticleEmitterComponent>().Burst = -5;
	Run(scene, 0.1f);
	CHECK(GetParticles(entity).size() <= 20000);
	entity.GetTransform().Scale = glm::vec3(0.0f);
	entity.Get<ParticleEmitterComponent>().IsAttached = true;
	entity.Get<ParticleEmitterComponent>().Emit(-10);
	Run(scene, 0.1f);
	for (const Particle& particle : GetParticles(entity))
		CHECK(std::isfinite(particle.Position.x));
}

TEST_CASE_FIXTURE(ParticleFixture, "Particles: they face the camera, and things hide them")
{
	m_Camera.Add<CameraComponent>({ .FieldOfView = glm::radians(90.0f) });
	Entity box = m_Scene.CreateEntity("Box"); // Black without light. It fills the background.
	box.Add<MeshComponent>({ .Mesh = BasicShapes::Box });
	box.GetTransform().Scale = glm::vec3(40.0f, 40.0f, 1.0f);
	Entity entity = m_Scene.CreateEntity("Dot");
	ParticleEmitterComponent emitter = CreateExact();
	emitter.IsEmitting = false;
	emitter.Lifetime = 1000.0f;
	emitter.Speed = 0.0f;
	emitter.StartSize = 2.0f;
	emitter.StartColor = Green;
	entity.Add<ParticleEmitterComponent>(emitter);
	entity.Get<ParticleEmitterComponent>().Emit(1);
	m_Scene.Update(Frame);

	// From the front and from the side. The view is 2 x 5 high at a distance of 5.
	const auto look = [&](float angle, float boxDistance)
	{
		const glm::quat rotation = glm::angleAxis(angle, glm::vec3(0.0f, 1.0f, 0.0f));
		m_Camera.GetTransform().Rotation = rotation;
		m_Camera.GetTransform().Position = rotation * glm::vec3(0.0f, 0.0f, 5.0f);
		box.GetTransform().Rotation = rotation;
		box.GetTransform().Position = rotation * glm::vec3(0.0f, 0.0f, boxDistance);
		return Draw();
	};
	for (const float angle : { 0.0f, glm::half_pi<float>(), 2.5f })
	{
		CAPTURE(angle);
		const Image image = look(angle, -3.0f);
		CHECK(IsNear(GetColor(image, 0, 0), { 0, 255, 0 }));
		const int half = GetColor(image, 10, 0).g; // Half of the way to its edge
		CHECK(half > 100);
		CHECK(half < 230);
		CHECK(std::abs(GetColor(image, 0, 10).g - half) < 12);
		CHECK(IsNear(GetColor(image, 21, 0), { 0, 0, 0 }));
		CHECK(IsNear(GetColor(look(angle, 2.0f), 0, 0), { 0, 0, 0 }));
	}
}

TEST_CASE_FIXTURE(ParticleFixture, "Particles: near ones cover those behind them")
{
	m_Camera.Add<CameraComponent>({ .FieldOfView = glm::radians(90.0f) });
	m_Camera.GetTransform().Position.z = 20.0f;
	Entity entity = m_Scene.CreateEntity("Dots");
	ParticleEmitterComponent emitter = CreateExact();
	emitter.Rate = 0.0f;
	emitter.Lifetime = 1.0f;
	emitter.Speed = 4.0f;
	emitter.StartSize = 6.0f;
	emitter.EndSize = 6.0f;
	emitter.StartColor = Red;
	emitter.EndColor = Green;
	entity.Add<ParticleEmitterComponent>(emitter);

	for (const bool isComingCloser : { true, false })
	{
		CAPTURE(isComingCloser);
		// Its up axis points to the camera or away from it.
		const float angle = glm::half_pi<float>() * (isComingCloser ? 1.0f : -1.0f);
		entity.GetTransform().Rotation = glm::angleAxis(angle, glm::vec3(1.0f, 0.0f, 0.0f));
		entity.Add<ParticleEmitterComponent>(emitter);
		entity.Get<ParticleEmitterComponent>().Emit(1);
		Run(m_Scene, 0.8f);
		entity.Get<ParticleEmitterComponent>().Emit(1);
		Run(m_Scene, 0.1f);
		REQUIRE(GetParticles(entity).size() == 2);
		const glm::ivec3 color = GetColor(Draw(), 0, 0);
		// The old one is green and has flown farther.
		if (isComingCloser)
			CHECK(color.g > color.r + 100);
		else
			CHECK(color.r > color.g + 100);
	}
}

TEST_CASE_FIXTURE(ParticleFixture, "Particles: in 2D they add light, stretch, fade in and use pictures")
{
	UseFlatCamera({ 0.2f, 0.0f, 0.0f, 1.0f });
	Entity entity = m_Scene.CreateEntity("Dot");
	entity.GetTransform().Position.z = -7.0f; // Only the order depends on this.
	ParticleEmitterComponent emitter = CreateExact();
	emitter.IsEmitting = false;
	emitter.Lifetime = 1.0f;
	emitter.Speed = 0.0001f;
	emitter.StartSize = 2.0f;
	emitter.EndSize = 2.0f;
	emitter.StartColor = { 0.0f, 0.25f, 0.0f, 1.0f };
	emitter.EndColor = emitter.StartColor;
	emitter.Brightness = 2.0f;
	const auto draw = [&](float seconds)
	{
		entity.Add<ParticleEmitterComponent>(emitter);
		entity.Get<ParticleEmitterComponent>().Emit(1);
		Run(m_Scene, seconds);
		REQUIRE(GetParticles(entity).size() == 1);
		return Draw();
	};
	const auto toPixel = [](const glm::vec3& color)
	{ return glm::ivec3(glm::round(Color::LinearToSrgb(color) * 255.0f)); };

	CHECK(IsNear(GetColor(draw(Frame), 0, 0), toPixel({ 0.0f, 0.5f, 0.0f })));
	emitter.IsAdditive = true;
	CHECK(IsNear(GetColor(draw(Frame), 0, 0), toPixel({ 0.2f, 0.5f, 0.0f })));
	emitter.FadeIn = 0.5f;
	CHECK(IsNear(GetColor(draw(0.25f), 0, 0), toPixel({ 0.2f, 0.25f, 0.0f }), 10));
	CHECK(IsNear(GetColor(draw(0.75f), 0, 0), toPixel({ 0.2f, 0.5f, 0.0f })));
	emitter.FadeIn = 0.0f;

	// 20 pixels are one meter. It flies to the right with 4 meters per second.
	entity.GetTransform().Rotation = TurnRight(glm::half_pi<float>());
	emitter.Speed = 4.0f;
	emitter.Stretch = 0.5f;
	const Image stretched = draw(0.5f); // Its middle is at 2 meters, and it is 4 meters long and 2 high.
	CHECK(GetColor(stretched, 40, 0).g > 170);
	CHECK(GetColor(stretched, 40 + 30, 0).g > 40);
	CHECK(GetColor(stretched, 40, 22).g < 10);
	CHECK(GetColor(stretched, 40 + 42, 0).g < 10);
}
