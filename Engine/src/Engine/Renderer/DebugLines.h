// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Renderer/Bounds.h"

#include <cstdint>
#include <span>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace Engine
{

	// Lines that show what a program calculates: boxes, directions, the shapes of physics.
	// Collect them, then give them to Renderer3D::DrawLines. The part behind other things is
	// drawn weakly.
	class DebugLines
	{
		public:
			struct Vertex
			{
					glm::vec3 Position;
					uint32_t Color; // One byte each for red, green and blue
			};

			// Linear colors. See Engine/Renderer/Color.h.
			void AddLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color);
			void AddArrow(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color);
			void AddBox(const Bounds& bounds, const glm::vec3& color);
			// A box that is moved and turned. Its corners are at -1 and 1 before the transform.
			void AddBox(const glm::mat4& transform, const glm::vec3& color);
			// Around the axis, with any length
			void AddCircle(const glm::vec3& center, const glm::vec3& axis, float radius, const glm::vec3& color);
			void AddSphere(const glm::vec3& center, float radius, const glm::vec3& color);
			// From the center of one round end to the center of the other one
			void AddCapsule(const glm::vec3& from, const glm::vec3& to, float radius, const glm::vec3& color);
			// X is red, Y is green and Z is blue.
			void AddAxes(const glm::mat4& transform, float length = 1.0f);

			void Clear() { m_Vertices.clear(); }
			[[nodiscard]] std::span<const Vertex> GetVertices() const { return m_Vertices; }

		private:
			std::vector<Vertex> m_Vertices;
	};

}
