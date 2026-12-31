// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Scene/ParticleEmitterComponent.h"
#include "Engine/Debug/Profile.h"
#include "Engine/Scene/FieldVisitor.h"
#include "Engine/Scene/Scene.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/matrix.hpp>

namespace Engine
{

	// More than this is a mistake, and would stop the game.
	static constexpr size_t MaxParticles = 20000;
	// Nothing in a game moves this fast. The entity was put to another place.
	static constexpr float JumpSpeed = 200.0f;

	bool ParticleEmitterComponent::IsFinished() const
	{
		const bool isEmpty = Cloud.Particles.empty() && Cloud.Waiting <= 0;
		const bool hasMore = IsEmitting && (Rate > 0.0f || (Burst > 0 && !Cloud.WasEmitting));
		return isEmpty && !hasMore;
	}

	void ParticleEmitterComponent::VisitFields(FieldVisitor& fields)
	{
		constexpr float turn = glm::pi<float>();
		fields.Visit("Image", Image, AssetType::Texture);
		fields.Visit("IsEmitting", IsEmitting);
		fields.Visit("Rate", Rate, { .Min = 0.0f, .Max = 5000.0f, .Step = 1.0f });
		fields.Visit("Burst", Burst, { .Min = 0.0f, .Max = 5000.0f, .Step = 1.0f });
		fields.Visit("Lifetime", Lifetime, { .Min = 0.01f, .Max = 60.0f, .Step = 0.02f });
		fields.Visit("Speed", Speed, { .Step = 0.05f });
		fields.Visit("Spread", Spread, { .Min = 0.0f, .Max = turn, .Step = 1.0f, .IsAngle = true });
		fields.Visit("Radius", Radius, { .Min = 0.0f, .Step = 0.02f });
		fields.Visit("Variation", Variation, { .Min = 0.0f, .Max = 1.0f, .Step = 0.01f });
		fields.Visit("Gravity", Gravity, { .Step = 0.02f });
		fields.Visit("Drag", Drag, { .Min = 0.0f, .Step = 0.02f });
		fields.Visit("StartSize", StartSize, { .Min = 0.0f, .Step = 0.01f });
		fields.Visit("EndSize", EndSize, { .Min = 0.0f, .Step = 0.01f });
		fields.Visit("StartColor", StartColor, { .IsColor = true });
		fields.Visit("EndColor", EndColor, { .IsColor = true });
		fields.Visit("Brightness", Brightness, { .Min = 0.0f, .Step = 0.05f });
		fields.Visit("FadeIn", FadeIn, { .Min = 0.0f, .Max = 1.0f, .Step = 0.01f });
		fields.Visit("Spin", Spin, { .Step = 5.0f, .IsAngle = true });
		fields.Visit("Stretch", Stretch, { .Min = 0.0f, .Max = 1.0f, .Step = 0.005f });
		fields.Visit("IsAdditive", IsAdditive);
		fields.Visit("IsAttached", IsAttached);
		fields.Visit("IsRemovedAtEnd", IsRemovedAtEnd);
		fields.Visit("Layer", Layer);
	}

	// A random direction near another one with length 1, all equally likely.
	static glm::vec3 GetDirection(Random& numbers, const glm::vec3& middle, float spread, bool isFlat)
	{
		if (isFlat)
		{
			const float angle = (numbers.Float() * 2.0f - 1.0f) * spread;
			const float cosine = std::cos(angle);
			const float sine = std::sin(angle);
			return { middle.x * cosine - middle.y * sine, middle.x * sine + middle.y * cosine, 0.0f };
		}
		const glm::vec3 other = std::abs(middle.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
		const glm::vec3 right = glm::normalize(glm::cross(other, middle));
		const glm::vec3 forward = glm::cross(middle, right);
		const float height = 1.0f - numbers.Float() * (1.0f - std::cos(spread));
		const float width = std::sqrt(std::max(1.0f - height * height, 0.0f));
		const float angle = numbers.Float() * glm::two_pi<float>();
		return middle * height + (right * std::cos(angle) + forward * std::sin(angle)) * width;
	}

	// Any place in a ball or a disc with radius 1, all equally likely.
	static glm::vec3 GetOffset(Random& numbers, bool isFlat)
	{
		if (isFlat)
			return glm::vec3(numbers.Direction2D() * std::sqrt(numbers.Float()), 0.0f);
		return numbers.Direction3D() * std::cbrt(numbers.Float());
	}

	static void Move(Particle& particle, const glm::vec3& gravity, float drag, float time)
	{
		particle.Velocity = (particle.Velocity + gravity * time) * std::exp(-drag * time);
		particle.Position += particle.Velocity * time;
		particle.Angle += particle.Spin * time;
		particle.Age += particle.AgingSpeed * time;
	}

	static void UpdateEmitter(Entity entity, ParticleEmitterComponent& emitter, float time, bool isFlat)
	{
		ParticleCloud& cloud = emitter.Cloud;
		const glm::mat4 transform = entity.GetSmoothTransform();
		if (!cloud.HasTransform)
		{
			// Two flames next to each other should not look the same, but every run of the game should.
			cloud.Numbers = Random(entity.GetId().GetValue());
			cloud.LastTransform = transform;
			cloud.HasTransform = true;
		}
		const float way = glm::distance(glm::vec3(transform[3]), glm::vec3(cloud.LastTransform[3]));
		if (way > JumpSpeed * time)
			cloud.LastTransform = transform;

		glm::vec3 gravity = entity.GetScene().Settings.Gravity * emitter.Gravity;
		if (emitter.IsAttached)
		{
			const glm::mat3 axes(transform);
			gravity = std::abs(glm::determinant(axes)) > 1.0e-12f ? glm::inverse(axes) * gravity : glm::vec3(0.0f);
		}
		if (isFlat)
			gravity.z = 0.0f;

		// The order stays the same, because young ones cover the old ones.
		size_t count = 0;
		for (Particle& particle : cloud.Particles)
		{
			Move(particle, gravity, emitter.Drag, time);
			if (particle.Age < 1.0f)
				cloud.Particles[count++] = particle;
		}
		cloud.Particles.resize(count);

		const auto add = [&](float age)
		{
			if (cloud.Particles.size() >= MaxParticles)
				return;
			Random& numbers = cloud.Numbers;
			const auto vary = [&] { return 1.0f + (numbers.Float() * 2.0f - 1.0f) * emitter.Variation * 0.99f; };
			glm::vec3 origin(0.0f);
			glm::vec3 up(0.0f, 1.0f, 0.0f);
			float scale = 1.0f;
			if (!emitter.IsAttached)
			{
				// Where the entity was at that moment, or fast ones would leave heaps behind.
				const float part = time > 0.0f ? age / time : 0.0f;
				origin = glm::mix(glm::vec3(transform[3]), glm::vec3(cloud.LastTransform[3]), part);
				const glm::vec3 axis = glm::mix(glm::vec3(transform[1]), glm::vec3(cloud.LastTransform[1]), part);
				scale = glm::length(axis);
				up = scale > 1.0e-6f ? axis / scale : up;
			}
			if (isFlat)
			{
				const float length = glm::length(glm::vec2(up));
				up = length > 1.0e-6f ? glm::vec3(glm::vec2(up) / length, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
			}

			Particle particle = {
				.Position = origin + GetOffset(numbers, isFlat) * emitter.Radius * scale,
				.Velocity = GetDirection(numbers, up, emitter.Spread, isFlat) * emitter.Speed * vary() * scale,
				.Age = 0.0f,
				.AgingSpeed = 1.0f / (std::max(emitter.Lifetime, 0.001f) * vary()),
				.Size = vary() * scale,
				.Angle = emitter.Spin != 0.0f ? numbers.Float() * glm::two_pi<float>() : 0.0f,
				.Spin = emitter.Spin * (numbers.Float() * 2.0f - 1.0f),
			};
			Move(particle, gravity, emitter.Drag, age);
			if (particle.Age < 1.0f)
				cloud.Particles.push_back(particle);
		};

		if (emitter.IsEmitting && emitter.Rate > 0.0f)
		{
			const float before = cloud.Due;
			cloud.Due += emitter.Rate * time;
			const int newCount = static_cast<int>(std::min(cloud.Due, static_cast<float>(MaxParticles)));
			for (int i = 0; i < newCount; i++)
				add(std::clamp(time - (static_cast<float>(i + 1) - before) / emitter.Rate, 0.0f, time));
			cloud.Due -= std::floor(cloud.Due);
		}
		if (emitter.IsEmitting && !cloud.WasEmitting)
			cloud.Waiting += emitter.Burst;
		cloud.WasEmitting = emitter.IsEmitting;
		for (; cloud.Waiting > 0; cloud.Waiting--)
			add(0.0f);
		cloud.Waiting = 0;
		cloud.LastTransform = transform;
	}

	// An effect may consist of several emitters, and is over with the last one.
	static bool IsAllFinished(Entity entity)
	{
		const auto* emitter = entity.TryGet<ParticleEmitterComponent>();
		if (emitter && !emitter->IsFinished())
			return false;
		for (const Entity child : entity.GetChildren())
			if (!IsAllFinished(child))
				return false;
		return true;
	}

	void UpdateParticles(Scene& scene, Timestep timestep)
	{
		ENGINE_PROFILE_FUNCTION();
		const bool isFlat = scene.IsFlat();
		scene.Each<ParticleEmitterComponent>([&](Entity entity, ParticleEmitterComponent& emitter)
											 { UpdateEmitter(entity, emitter, timestep, isFlat); });
		scene.Each<ParticleEmitterComponent>(
			[&](Entity entity, const ParticleEmitterComponent& emitter)
			{
				if (emitter.IsRemovedAtEnd && IsAllFinished(entity))
					entity.Destroy();
			});
	}

	void UpdateParticles(Entity emitter, Timestep timestep, bool isFlat)
	{
		if (auto* component = emitter.TryGet<ParticleEmitterComponent>())
			UpdateEmitter(emitter, *component, timestep, isFlat);
	}

}
