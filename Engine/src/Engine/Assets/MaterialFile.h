// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetHandle.h"
#include "Engine/Renderer/Material.h"

#include <string_view>

namespace Engine
{

	class FieldVisitor;

	// What a .material file contains: the values of a material and the handles of its images.
	struct MaterialFile
	{
			static constexpr std::string_view Extension = ".material";

			Material Values = {}; // Without images
			AssetHandle BaseColorImage = {};
			AssetHandle SurfaceImage = {};
			AssetHandle NormalImage = {};
			AssetHandle EmissiveImage = {};

			void VisitFields(FieldVisitor& fields);
			bool operator==(const MaterialFile&) const = default;
	};

}
