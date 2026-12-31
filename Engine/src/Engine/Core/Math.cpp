// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Math.h"

namespace Engine
{

	glm::quat LookRotation(const glm::vec3& direction, const glm::vec3& up)
	{
		const float length = glm::length(direction);
		if (length < 1.0e-12f)
			return glm::identity<glm::quat>();
		const glm::vec3 forward = direction / length;
		const glm::vec3 side = glm::cross(forward, up);
		if (glm::dot(side, side) > 1.0e-4f * glm::dot(up, up))
			return glm::quatLookAt(forward, glm::normalize(up));
		// "Up" points along the view, so any other direction can be up in the image.
		if (std::abs(forward.z) < 0.7f)
			return glm::quatLookAt(forward, { 0.0f, 0.0f, -1.0f });
		return glm::quatLookAt(forward, { 0.0f, 1.0f, 0.0f });
	}

	// Any direction at a right angle to this one, with a length of 1.
	static glm::vec3 GetPerpendicular(const glm::vec3& direction)
	{
		const glm::vec3 other =
			std::abs(direction.x) < 0.7f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
		return glm::normalize(glm::cross(direction, other));
	}

	void DecomposeTransform(const glm::mat4& matrix, glm::vec3& position, glm::quat& rotation, glm::vec3& scale)
	{
		constexpr float smallest = 1.0e-18f;
		position = matrix[3];
		glm::mat3 axes = matrix;
		for (int i = 0; i < 3; i++)
		{
			scale[i] = glm::length(axes[i]);
			axes[i] = scale[i] > smallest ? axes[i] / scale[i] : glm::vec3(0.0f);
		}
		if (glm::all(glm::lessThanEqual(scale, glm::vec3(smallest))))
		{
			rotation = glm::identity<glm::quat>();
			return;
		}
		// A flat object has axes without a length. The other ones tell where they point.
		for (int i = 0; i < 3; i++)
		{
			if (scale[i] > smallest)
				continue;
			const glm::vec3& next = axes[(i + 1) % 3];
			const glm::vec3& last = axes[(i + 2) % 3];
			const glm::vec3 axis = glm::cross(next, last);
			axes[i] = glm::length(axis) > 1.0e-3f ? glm::normalize(axis)
												  : GetPerpendicular(next == glm::vec3(0.0f) ? last : next);
		}
		// No rotation can mirror something, so one scale must be negative then.
		if (glm::determinant(axes) < 0.0f)
		{
			axes[0] = -axes[0];
			scale.x = -scale.x;
		}
		// A shear or rounding can leave the axes at a wrong angle. X keeps its direction.
		const glm::vec3 side = glm::cross(axes[0], axes[1]);
		axes[2] = glm::length(side) > 1.0e-3f ? glm::normalize(side) : GetPerpendicular(axes[0]);
		axes[1] = glm::cross(axes[2], axes[0]);
		rotation = glm::normalize(glm::quat_cast(axes));
	}

}
