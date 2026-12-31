// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace Engine
{

	class Entity;
	class Scene;

	// Scene files. They are YAML, so people can read, compare and repair them. Components that this
	// program does not know stay in the file when it is saved again.
	namespace SceneSerializer
	{

		inline constexpr std::string_view FileExtension = ".scene";

		// False, with a message in the log, if the file cannot be written.
		bool Save(const Scene& scene, const std::filesystem::path& path);
		// Null, with a message in the log, if the file is missing or damaged.
		[[nodiscard]] Scope<Scene> Load(const std::filesystem::path& path);

		// The same without a file. The name is for messages.
		[[nodiscard]] std::string ToText(const Scene& scene);
		[[nodiscard]] Scope<Scene> FromText(const std::string& text, std::string_view name);

		// Adds components from the custom properties of an object in Blender. They are JSON:
		// { "PointLight.Range": 5.0, "Enemy": true }
		void ReadProperties(const std::string& json, Entity entity);

	}

}
