// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "EntityTemplates.h"

#include <Engine.h>

#include <string>

namespace Editor
{

	// What a panel can ask the rest of the editor to do.
	class EditorActions
	{
		public:
			virtual ~EditorActions() = default;

			// Asks first if the current scene has changes that are not saved.
			virtual void OpenScene(const std::string& name) = 0;
			// Without a parent, the new entity appears in the middle of the viewport.
			virtual void AddEntity(const EntityTemplate& entityTemplate, Engine::Entity parent) = 0;
			virtual void AddAsset(Engine::AssetHandle asset, Engine::Entity parent) = 0;
			// Plays a sound file once, or stops it.
			virtual void ToggleSound(Engine::AssetHandle sound) = 0;
			[[nodiscard]] virtual bool IsSoundPlaying(Engine::AssetHandle sound) const = 0;
			virtual void FocusSelection() = 0;
			// True if the viewport shows the scene from the side, as a 2D game does.
			[[nodiscard]] virtual bool IsFlatView() const = 0;
	};

}
