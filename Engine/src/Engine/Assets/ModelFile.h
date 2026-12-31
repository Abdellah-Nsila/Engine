// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Renderer/Image.h"
#include "Engine/Renderer/Material.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Scene/Components.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace Engine
{

	// The content of a 3D model from Blender (.glb or .gltf) in normal memory. AssetManager uses
	// it to create the meshes, the materials and a scene with all objects.
	struct ModelFile
	{
			static constexpr int None = -1;

			struct Picture
			{
					std::string Name;
					Image Pixels;
					bool IsColor = false; // The others contain data, such as normals.
			};

			struct Surface
			{
					Material Values; // Without images
					// Numbers of pictures, or None
					int BaseColorImage = None;
					int SurfaceImage = None;
					int NormalImage = None;
					int EmissiveImage = None;
			};

			struct Shape
			{
					std::string Name;
					MeshData Data;
					std::vector<int> Surfaces; // For each material of the mesh. Can be None.
			};

			struct Object
			{
					std::string Name;
					int Parent = None; // Parents come before their children.
					TransformComponent Transform;
					int Shape = None;
					std::optional<CameraComponent> Camera;
					std::optional<SunLightComponent> SunLight;
					std::optional<PointLightComponent> PointLight;
					std::optional<SpotLightComponent> SpotLight;
					std::string Properties; // The custom properties from Blender, as JSON
			};

			std::vector<Picture> Pictures;
			std::vector<Surface> Surfaces;
			std::vector<Shape> Shapes;
			std::vector<Object> Objects;

			// Works on any thread. Returns nothing, with a message in the log, if the file is
			// missing or damaged. Features that the engine does not have are left out.
			[[nodiscard]] static std::optional<ModelFile> Read(const std::filesystem::path& path);
	};

}
