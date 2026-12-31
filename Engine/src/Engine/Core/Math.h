// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace Engine
{

	// The rotation of something that looks into a direction, such as a camera: its -Z axis points
	// there and its +Y axis points up, as far as possible. The vectors can have any length.
	[[nodiscard]] glm::quat LookRotation(const glm::vec3& direction, const glm::vec3& up = { 0.0f, 1.0f, 0.0f });

	// Splits a matrix into its parts. A matrix can also contain a shear, which gets lost here. It
	// appears when a parent has different scales for its axes and its child is turned.
	void DecomposeTransform(const glm::mat4& matrix, glm::vec3& position, glm::quat& rotation, glm::vec3& scale);

}
