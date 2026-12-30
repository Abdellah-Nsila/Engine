#pragma once

#include <Engine.h>

// Finds out what is where in a scene.
namespace Editor
{

	// The box around the mesh, the sprite and the text of an entity, in its own coordinates. It is
	// empty if the entity shows nothing.
	[[nodiscard]] Engine::Bounds GetLocalBounds(Engine::Entity entity);
	// The box around an entity and everything below it, in the world. If all of them show nothing,
	// it is only the position.
	[[nodiscard]] Engine::Bounds GetWorldBounds(Engine::Entity entity);

	struct Hit
	{
			Engine::Entity Entity; // None if the line hits nothing
			glm::vec3 Position = {};
			float Distance = 0.0f;
	};

	// The first thing on a line. Meshes are tested triangle by triangle.
	[[nodiscard]] Hit FindHit(Engine::Scene& scene, const Engine::Ray& ray);
	// The same for a flat scene: the topmost sprite or text at a position.
	[[nodiscard]] Hit FindHit(Engine::Scene& scene, const glm::vec2& position);

	// Models have many parts, but people usually mean the whole model. The first click selects the
	// thing at the top of the tree, and every further click goes one level down.
	[[nodiscard]] Engine::Entity GetClickedEntity(Engine::Entity hit, Engine::Entity selected);

}
