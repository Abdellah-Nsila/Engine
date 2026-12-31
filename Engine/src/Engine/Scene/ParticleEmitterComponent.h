// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetHandle.h"
#include "Engine/Core/Random.h"
#include "Engine/Core/Timestep.h"

#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	class Entity;
	class FieldVisitor;
	class Scene;

	struct Particle
	{
			glm::vec3 Position; // In the world, or relative to the emitter if they are attached
			glm::vec3 Velocity;
			float Age; // The part of its life that is over, from 0 to 1
			float AgingSpeed;
			float Size; // Compared to the usual one
			float Angle;
			float Spin;
	};

	// What an emitter has in the air. A copy of a component starts with nothing.
	struct ParticleCloud
	{
			std::vector<Particle> Particles; // The oldest first
			glm::mat4 LastTransform = glm::mat4(1.0f);
			Random Numbers;
			float Due = 0.0f; // The part of the next particle that has already passed
			int Waiting = 0;
			bool HasTransform = false;
			bool WasEmitting = false;

			ParticleCloud() = default;
			ParticleCloud(const ParticleCloud& /*other*/) {}
			ParticleCloud& operator=(const ParticleCloud& /*other*/) { return *this; }
			ParticleCloud(ParticleCloud&& other) noexcept = default;
			ParticleCloud& operator=(ParticleCloud&& other) noexcept = default;
			~ParticleCloud() = default;

			// It is not a part of the values of a component.
			bool operator==(const ParticleCloud& /*other*/) const { return true; }
	};

	// Many small pictures that fly around: fire, smoke, dust, sparks. They start at the entity and
	// fly in the direction of its up axis:
	//
	//   flame.Add<ParticleEmitterComponent>({ .Rate = 200.0f, .Lifetime = 0.3f, .IsAdditive = true });
	//   flame.Get<ParticleEmitterComponent>().IsEmitting = isBoosting;
	//
	// The scale of the entity makes everything larger or smaller. For something that happens
	// once, such as an explosion, use Burst and IsRemovedAtEnd in a prefab, and Instantiate it.
	struct ParticleEmitterComponent
	{
			AssetHandle Image = {}; // Without one, soft round dots
			bool IsEmitting = true;
			float Rate = 40.0f; // New ones per second
			int Burst = 0; // New ones at once when it starts to emit
			float Lifetime = 1.5f; // In seconds
			float Speed = 2.0f;
			float Spread = glm::radians(15.0f); // Up to this angle from the up axis. 180 degrees is everywhere.
			float Radius = 0.0f; // They start up to this far away from the entity.
			float Variation = 0.3f; // How different they are in lifetime, speed and size, from 0 to 1
			float Gravity = 0.0f; // With 1, they fall like everything else. Smoke rises with a negative one.
			float Drag = 0.0f; // How fast the air stops them. With 1, a third of the speed is left after a second.
			float StartSize = 0.3f;
			float EndSize = 0.1f;
			glm::vec4 StartColor = { 1.0f, 1.0f, 1.0f, 1.0f };
			glm::vec4 EndColor = { 1.0f, 1.0f, 1.0f, 0.0f };
			float Brightness = 1.0f; // Above 1, they glow.
			float FadeIn = 0.0f; // The part of their life in which they appear, from 0 to 1
			float Spin = 0.0f; // Radians per second, in both directions
			float Stretch = 0.0f; // Longer by the way they fly in this many seconds, for sparks
			bool IsAdditive = false; // Adds light, for fire and glow
			bool IsAttached = false; // They move with the entity.
			bool IsRemovedAtEnd = false; // Destroys the entity when it and all below it are finished
			int Layer = 0;

			ParticleCloud Cloud = {}; // The scene takes care of it.

			// More of them with the next update, no matter whether it emits
			void Emit(int count) { Cloud.Waiting += count; }
			// Nothing is in the air, and nothing more will come.
			[[nodiscard]] bool IsFinished() const;

			void VisitFields(FieldVisitor& fields);
	};

	// Moves all particles, and adds new ones. Scene::Update calls this at its end.
	void UpdateParticles(Scene& scene, Timestep timestep);
	// Only those of one emitter, which is never destroyed. For a preview in an editor.
	void UpdateParticles(Entity emitter, Timestep timestep, bool isFlat);

}
