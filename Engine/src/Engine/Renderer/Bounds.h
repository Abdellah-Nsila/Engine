// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <array>
#include <limits>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	// A box around something. Its sides are parallel to the axes.
	struct Bounds
	{
			glm::vec3 Min = glm::vec3(std::numeric_limits<float>::infinity());
			glm::vec3 Max = glm::vec3(-std::numeric_limits<float>::infinity());

			[[nodiscard]] bool IsEmpty() const { return Min.x > Max.x; }
			[[nodiscard]] glm::vec3 GetCenter() const { return (Min + Max) * 0.5f; }
			[[nodiscard]] glm::vec3 GetSize() const { return Max - Min; }

			// Makes the box larger, so it also contains the point or the other box.
			void Add(const glm::vec3& point);
			void Add(const Bounds& other);

			// The box around the moved and turned box.
			[[nodiscard]] Bounds Transform(const glm::mat4& transform) const;
	};

	struct Ray
	{
			glm::vec3 Origin = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Direction = { 0.0f, 0.0f, -1.0f }; // Length 1
	};

	// The part of the world that a camera or a light sees. Objects outside need no drawing.
	class Frustum
	{
		public:
			// Without the near plane, everything in front of the view counts as visible too.
			// Shadows need this, because an object outside of the view can throw a shadow into it.
			explicit Frustum(const glm::mat4& viewProjection, bool hasNearPlane = true);

			// Never false for something visible, but sometimes true for things close to a corner.
			[[nodiscard]] bool IsVisible(const Bounds& bounds) const;
			[[nodiscard]] bool IsVisible(const glm::vec3& center, const glm::vec3& halfSize) const;
			[[nodiscard]] bool IsSphereVisible(const glm::vec3& center, float radius) const;

		private:
			// The normals have length 1 and point inside.
			std::array<glm::vec4, 6> m_Planes;
	};

}
