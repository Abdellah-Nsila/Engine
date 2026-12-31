// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <glm/mat4x4.hpp>

namespace Engine
{

	// Projection matrices for the depth that the engine uses: 1 at the near plane and 0 far
	// away. The usual direction wastes almost all precision close to the camera, so distant
	// surfaces flicker. The functions of GLM use that direction; do not mix them with ours.
	// The camera looks along -Z, +Y is up, and angles are in radians.

	// Has no far plane: everything up to the horizon is visible.
	[[nodiscard]] glm::mat4 PerspectiveProjection(float verticalFieldOfView, float aspectRatio, float nearPlane);

	[[nodiscard]] glm::mat4 OrthographicProjection(
		float left, float right, float bottom, float top, float nearPlane, float farPlane);

}
