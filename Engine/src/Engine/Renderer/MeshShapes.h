// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Renderer/Mesh.h"

namespace Engine
{

	// Simple shapes around the origin, with UVs, normals and tangents. An image appears once on
	// every side of a box, and once around the round ones. More segments look rounder.

	[[nodiscard]] MeshData CreateBox(const glm::vec3& size = { 1.0f, 1.0f, 1.0f });
	// Flat on the ground and visible from above. X is the width and Y the depth of the plane.
	[[nodiscard]] MeshData CreatePlane(const glm::vec2& size = { 1.0f, 1.0f }, uint32_t divisions = 1);
	[[nodiscard]] MeshData CreateSphere(float radius = 0.5f, uint32_t segments = 32);
	// These stand upright.
	[[nodiscard]] MeshData CreateCylinder(float radius = 0.5f, float height = 1.0f, uint32_t segments = 32);
	[[nodiscard]] MeshData CreateCone(float radius = 0.5f, float height = 1.0f, uint32_t segments = 32);
	// The height includes the round ends.
	[[nodiscard]] MeshData CreateCapsule(float radius = 0.5f, float height = 2.0f, uint32_t segments = 32);

}
