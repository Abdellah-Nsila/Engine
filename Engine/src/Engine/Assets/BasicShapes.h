// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetHandle.h"

namespace Engine::BasicShapes
{

	// Meshes that are always there. All of them fit into a cube with sides of 1 meter, except for
	// the capsule, which is 2 meters high.
	inline constexpr AssetHandle Box = AssetHandle::FromName("engine/Box");
	inline constexpr AssetHandle Sphere = AssetHandle::FromName("engine/Sphere");
	inline constexpr AssetHandle Plane = AssetHandle::FromName("engine/Plane");
	inline constexpr AssetHandle Cylinder = AssetHandle::FromName("engine/Cylinder");
	inline constexpr AssetHandle Cone = AssetHandle::FromName("engine/Cone");
	inline constexpr AssetHandle Capsule = AssetHandle::FromName("engine/Capsule");

}
