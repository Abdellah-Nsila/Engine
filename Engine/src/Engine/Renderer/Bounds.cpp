// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Bounds.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_access.hpp>

namespace Engine
{

	void Bounds::Add(const glm::vec3& point)
	{
		Min = glm::min(Min, point);
		Max = glm::max(Max, point);
	}

	void Bounds::Add(const Bounds& other)
	{
		Min = glm::min(Min, other.Min);
		Max = glm::max(Max, other.Max);
	}

	Bounds Bounds::Transform(const glm::mat4& transform) const
	{
		if (IsEmpty())
			return *this;
		// Moving the center and the half size is much faster than moving all 8 corners.
		const glm::vec3 center = transform * glm::vec4(GetCenter(), 1.0f);
		const glm::vec3 halfSize = GetSize() * 0.5f;
		const glm::vec3 newHalfSize = glm::abs(glm::vec3(transform[0])) * halfSize.x +
									  glm::abs(glm::vec3(transform[1])) * halfSize.y +
									  glm::abs(glm::vec3(transform[2])) * halfSize.z;
		return { center - newHalfSize, center + newHalfSize };
	}

	Frustum::Frustum(const glm::mat4& viewProjection, bool hasNearPlane)
	{
		// A point is visible if -w <= x <= w, -w <= y <= w and 0 <= z <= w. Every condition is
		// a plane. Depth is reversed: z = w is near and z = 0 is far.
		const glm::vec4 x = glm::row(viewProjection, 0);
		const glm::vec4 y = glm::row(viewProjection, 1);
		const glm::vec4 z = glm::row(viewProjection, 2);
		const glm::vec4 w = glm::row(viewProjection, 3);
		constexpr glm::vec4 everything = { 0.0f, 0.0f, 0.0f, 1.0f };
		m_Planes = { w + x, w - x, w + y, w - y, z, hasNearPlane ? w - z : everything };
		for (glm::vec4& plane : m_Planes)
		{
			// The far plane of a perspective view is infinitely far away and has no direction.
			const float length = glm::length(glm::vec3(plane));
			plane = length > 1.0e-12f ? plane / length : everything;
		}
	}

	bool Frustum::IsVisible(const Bounds& bounds) const
	{
		return !bounds.IsEmpty() && IsVisible(bounds.GetCenter(), bounds.GetSize() * 0.5f);
	}

	bool Frustum::IsVisible(const glm::vec3& center, const glm::vec3& halfSize) const
	{
		for (const glm::vec4& plane : m_Planes)
		{
			// The corner of the box that is farthest inside
			const float distance = glm::dot(glm::vec3(plane), center) + plane.w;
			if (distance + glm::dot(glm::abs(glm::vec3(plane)), halfSize) < 0.0f)
				return false;
		}
		return true;
	}

	bool Frustum::IsSphereVisible(const glm::vec3& center, float radius) const
	{
		for (const glm::vec4& plane : m_Planes)
		{
			if (glm::dot(glm::vec3(plane), center) + plane.w < -radius)
				return false;
		}
		return true;
	}

}
