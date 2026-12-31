// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/Core/Timestep.h"
#include "Engine/Renderer/Bounds.h"
#include "Engine/Scene/Scene.h"

#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace Engine
{

	class Mesh;

	// Two things that touch. Components hear about it with these functions, which run after the
	// fixed update that moved the things:
	//
	//   void OnContactBegin(Entity entity, const Contact& contact);
	//   void OnContactEnd(Entity entity, const Contact& contact);
	//
	// They belong on the entity with the rigid body. A trigger, or a collider without a body,
	// hears about it itself.
	struct Contact
	{
			// The other thing. When a contact ends because it was destroyed, this is no entity.
			Entity Other = {};
			// Only when a contact begins, and not for triggers
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Normal = { 0.0f, 0.0f, 0.0f }; // From the other thing to this one
			float Speed = 0.0f; // How fast they came together, in meters per second
			// One of them is a trigger, so nothing was stopped.
			bool IsTrigger = false;
	};

	// What a search has found
	struct CastHit
	{
			Entity Other = {};
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Normal = { 0.0f, 0.0f, 0.0f }; // Away from the other thing
			float Distance = 0.0f;
	};

	// What a search should find. It never finds triggers.
	struct QueryOptions
	{
			Entity Ignored = {}; // With everything else that belongs to the same rigid body
			uint32_t Groups = 0xFFFF; // One bit per group: 1 << 3 is group 3.
	};

	// The 3D physics of a scene. Scene::GetPhysics returns it. For most things, the components are
	// enough: see RigidBodyComponent and ColliderComponent.
	//
	// Searches see everything at the place it had when the last fixed update began or ended.
	class PhysicsWorld
	{
		public:
			explicit PhysicsWorld(Scene& scene);
			~PhysicsWorld();

			PhysicsWorld(const PhysicsWorld&) = delete;
			PhysicsWorld& operator=(const PhysicsWorld&) = delete;

			// Things in these two groups go through each other, or not. At the start, all groups collide.
			void SetCollision(int groupA, int groupB, bool collides);
			// Between these two groups, the colliders do not decide how much they rub and bounce.
			void SetSurface(int groupA, int groupB, float friction, float bounciness);

			// The first thing on a line. A thing around the start of the line does not count.
			[[nodiscard]] std::optional<CastHit> CastRay(
				const Ray& ray, float distance, const QueryOptions& options = {}) const;

			// Hits a body at a place in the world, which can also turn it. The unit is kg * m/s.
			void AddImpulse(Entity entity, const glm::vec3& impulse, const glm::vec3& position);
			// How fast one point of a body moves
			[[nodiscard]] glm::vec3 GetVelocityAt(Entity entity, const glm::vec3& position) const;

			// The scene calls these.
			void ReadScene(Timestep step); // Takes over everything that the game has changed.
			void Update(Timestep step);

		private:
			struct Data;
			Scope<Data> m_Data;
	};

	// The shape of a mesh without its holes, which is what a collider with ShapeType::Hull uses. The
	// result is a list of edges, with two points for each. It is empty if the mesh is too flat.
	[[nodiscard]] std::vector<glm::vec3> GetHullEdges(const Mesh& mesh);

	// The physics of flat games. Scene::GetPhysics2D returns it.
	class PhysicsWorld2D
	{
		public:
			explicit PhysicsWorld2D(Scene& scene);
			~PhysicsWorld2D();

			PhysicsWorld2D(const PhysicsWorld2D&) = delete;
			PhysicsWorld2D& operator=(const PhysicsWorld2D&) = delete;

			void SetCollision(int groupA, int groupB, bool collides);

			// The direction has the length 1.
			[[nodiscard]] std::optional<CastHit> CastRay(
				const glm::vec2& origin, const glm::vec2& direction, float distance,
				const QueryOptions& options = {}) const;
			// The same for a box that moves along the line. The distance is the one of its center. It
			// is 0, and there is no normal, if something is in the box from the start.
			[[nodiscard]] std::optional<CastHit> CastBox(
				const glm::vec2& center, const glm::vec2& size, const glm::vec2& direction, float distance,
				const QueryOptions& options = {}) const;
			// Everything that touches a box, each entity once
			[[nodiscard]] std::vector<Entity> FindInBox(
				const glm::vec2& center, const glm::vec2& size, const QueryOptions& options = {}) const;

			void AddImpulse(Entity entity, const glm::vec2& impulse, const glm::vec2& position);

			void ReadScene(Timestep step);
			void Update(Timestep step);

		private:
			struct Data;
			Scope<Data> m_Data;
	};

}
