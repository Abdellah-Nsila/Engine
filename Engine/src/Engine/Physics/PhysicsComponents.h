// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetHandle.h"

#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace Engine
{

	class FieldVisitor;

	enum class BodyType : uint8_t
	{
		Static, // Never moves: walls and floors
		Kinematic, // Moves only as the game says, and pushes others: lifts and doors
		Dynamic // Falls, bounces, and gets pushed
	};

	// The scene moves entities with these components in every fixed update. Change the transform to
	// put a thing somewhere else, and the velocity to push it. Everything is in meters, kilograms
	// and seconds, and angles are in radians.

	// Makes an entity move. Its shape comes from the colliders of the entity and of everything
	// below it. A collider without a rigid body never moves.
	struct RigidBodyComponent
	{
			BodyType Type = BodyType::Dynamic;
			float Mass = 1.0f;
			float GravityFactor = 1.0f;
			float LinearDamping = 0.0f; // Slows it down all the time, like air
			float AngularDamping = 0.05f;
			bool LocksRotation = false;
			// Checks the whole way between two updates, so it cannot fly through thin walls.
			bool IsFast = false;
			// The center of mass is at the position of the entity, not in the middle of the colliders.
			bool IsCentered = false;

			glm::vec3 Velocity = { 0.0f, 0.0f, 0.0f };
			glm::vec3 AngularVelocity = { 0.0f, 0.0f, 0.0f };

			void VisitFields(FieldVisitor& fields);
			bool operator==(const RigidBodyComponent&) const = default;
	};

	// The shape of an entity for physics. The scale of the entity makes it larger too.
	struct ColliderComponent
	{
			enum class ShapeType : uint8_t
			{
				Box,
				Sphere,
				Capsule, // A cylinder with round ends. It stands along Y.
				Cylinder,
				Hull, // The mesh without its holes. Good for stones and furniture.
				Mesh // Every triangle of the mesh. Only for things that are not dynamic.
			};

			ShapeType Shape = ShapeType::Box;
			glm::vec3 Center = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Size = { 1.0f, 1.0f, 1.0f }; // Only for Box
			float Radius = 0.5f; // For Sphere, Capsule and Cylinder
			float Height = 1.0f; // For Capsule and Cylinder, with the round ends
			AssetHandle Mesh = {}; // For Hull and Mesh. Without one, it is the mesh that the entity shows.

			float Friction = 0.5f;
			float Bounciness = 0.0f; // 1 bounces back with the same speed.
			// Only notices others and does not stop them. See Contact.
			bool IsTrigger = false;
			// 0 to 15. PhysicsWorld::SetCollision decides which groups touch each other.
			int Group = 0;

			void VisitFields(FieldVisitor& fields);
			bool operator==(const ColliderComponent&) const = default;
	};

	// The same for flat games. These two worlds do not touch each other.
	struct RigidBody2DComponent
	{
			BodyType Type = BodyType::Dynamic;
			float Mass = 1.0f;
			float GravityFactor = 1.0f;
			float LinearDamping = 0.0f;
			float AngularDamping = 0.05f;
			bool LocksRotation = false;
			bool IsFast = false;

			glm::vec2 Velocity = { 0.0f, 0.0f };
			float AngularVelocity = 0.0f; // Counter-clockwise

			void VisitFields(FieldVisitor& fields);
			bool operator==(const RigidBody2DComponent&) const = default;
	};

	struct Collider2DComponent
	{
			enum class ShapeType : uint8_t
			{
				Box,
				Circle,
				Capsule // Stands along Y.
			};

			ShapeType Shape = ShapeType::Box;
			glm::vec2 Center = { 0.0f, 0.0f };
			glm::vec2 Size = { 1.0f, 1.0f }; // For Box and Capsule
			float Radius = 0.5f; // Only for Circle

			float Friction = 0.5f;
			float Bounciness = 0.0f;
			bool IsTrigger = false;
			int Group = 0;

			void VisitFields(FieldVisitor& fields);
			bool operator==(const Collider2DComponent&) const = default;
	};

}
