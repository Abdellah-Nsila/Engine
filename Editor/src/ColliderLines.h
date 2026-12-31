// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <unordered_map>
#include <vector>

// Shows the shapes that physics uses. Without these lines, nobody could see an invisible wall.
namespace Editor
{

	class ColliderLines
	{
		public:
			// The colliders of an entity. The lines are where physics has the shape, which can be
			// different from the scaled mesh: a sphere never becomes an egg.
			void Add(Engine::DebugLines& lines, Engine::Entity entity);
			// With everything below the entity. This is the shape of its rigid body.
			void AddTree(Engine::DebugLines& lines, Engine::Entity entity);

		private:
			// Pairs of points
			struct Edges
			{
					Engine::Ref<Engine::Mesh> Mesh;
					std::vector<glm::vec3> Points;
			};

			void AddMesh(
				Engine::DebugLines& lines, Engine::AssetHandle asset, bool isHull, const glm::mat4& place,
				const glm::vec3& color);

			// Finding the edges is slow, so they are kept.
			std::unordered_map<Engine::AssetHandle, Edges> m_Hulls;
			std::unordered_map<Engine::AssetHandle, Edges> m_Meshes;
	};

	// The box around the colliders of an entity, in its own coordinates. Empty if it has none.
	[[nodiscard]] Engine::Bounds GetColliderBounds(Engine::Entity entity);

	// Adds a component as people expect it. A collider gets the shape of what the entity shows, and
	// a rigid body gets a collider if there is none, or it would fall through everything.
	void AddComponent(Engine::Entity entity, const Engine::ComponentType& type);

}
