// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <span>

namespace Editor
{

	// Things that people often add to a scene.
	struct EntityTemplate
	{
			const char* Name;
			const char* Icon;
			bool IsVisibleIn3D;
			bool IsVisibleIn2D;
			bool StartsGroup; // A line above it in menus
			void (*AddComponents)(Engine::Entity entity);
	};

	[[nodiscard]] std::span<const EntityTemplate> GetEntityTemplates();

	[[nodiscard]] bool CanBePlaced(Engine::AssetType type);
	// Creates an entity for a model, a mesh, an image, a sound or another scene. The result is no
	// entity if the file cannot be a part of a scene.
	[[nodiscard]] Engine::Entity CreateFromAsset(
		Engine::Scene& scene, Engine::AssetHandle asset, Engine::Entity parent = {});

}
