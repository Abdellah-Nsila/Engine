// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/DebugLines.h"
#include "Engine/Renderer/Color.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/packing.hpp>

namespace Engine
{

	namespace
	{

		uint32_t PackColor(const glm::vec3& color)
		{
			return glm::packUnorm4x8(glm::vec4(Color::LinearToSrgb(color), 1.0f));
		}

		// Two directions at a right angle to the axis and to each other
		std::array<glm::vec3, 2> GetSides(const glm::vec3& axis)
		{
			const glm::vec3 helper =
				std::abs(axis.y) > 0.9f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
			const glm::vec3 right = glm::normalize(glm::cross(helper, axis));
			return { right, glm::cross(axis, right) };
		}

	}

	void DebugLines::AddLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color)
	{
		const uint32_t packed = PackColor(color);
		m_Vertices.push_back({ from, packed });
		m_Vertices.push_back({ to, packed });
	}

	void DebugLines::AddArrow(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color)
	{
		AddLine(from, to, color);
		const float length = glm::distance(from, to);
		if (length < 1.0e-6f)
			return;
		const glm::vec3 direction = (to - from) / length;
		const glm::vec3 base = to - direction * length * 0.15f;
		for (const glm::vec3& side : GetSides(direction))
		{
			AddLine(to, base + side * length * 0.06f, color);
			AddLine(to, base - side * length * 0.06f, color);
		}
	}

	void DebugLines::AddBox(const Bounds& bounds, const glm::vec3& color)
	{
		if (bounds.IsEmpty())
			return;
		const glm::vec3 halfSize = bounds.GetSize() * 0.5f;
		glm::mat4 transform(1.0f);
		for (int axis = 0; axis < 3; axis++)
			transform[axis][axis] = halfSize[axis];
		transform[3] = glm::vec4(bounds.GetCenter(), 1.0f);
		AddBox(transform, color);
	}

	void DebugLines::AddBox(const glm::mat4& transform, const glm::vec3& color)
	{
		// Each bit of the number chooses a side. Lines connect corners that differ in one bit.
		const auto getCorner = [&](uint32_t corner)
		{
			const glm::vec3 position = { corner & 1 ? 1.0f : -1.0f, corner & 2 ? 1.0f : -1.0f,
										 corner & 4 ? 1.0f : -1.0f };
			return glm::vec3(transform * glm::vec4(position, 1.0f));
		};
		for (uint32_t corner = 0; corner < 8; corner++)
		{
			for (uint32_t bit = 1; bit < 8; bit *= 2)
			{
				if (!(corner & bit))
					AddLine(getCorner(corner), getCorner(corner | bit), color);
			}
		}
	}

	void DebugLines::AddCircle(const glm::vec3& center, const glm::vec3& axis, float radius, const glm::vec3& color)
	{
		constexpr int segments = 32;
		const auto [right, forward] = GetSides(glm::normalize(axis));
		glm::vec3 last = center + right * radius;
		for (int i = 1; i <= segments; i++)
		{
			const float angle = glm::two_pi<float>() * static_cast<float>(i) / segments;
			const glm::vec3 next = center + (right * std::cos(angle) + forward * std::sin(angle)) * radius;
			AddLine(last, next, color);
			last = next;
		}
	}

	void DebugLines::AddSphere(const glm::vec3& center, float radius, const glm::vec3& color)
	{
		AddCircle(center, { 1.0f, 0.0f, 0.0f }, radius, color);
		AddCircle(center, { 0.0f, 1.0f, 0.0f }, radius, color);
		AddCircle(center, { 0.0f, 0.0f, 1.0f }, radius, color);
	}

	void DebugLines::AddCapsule(const glm::vec3& from, const glm::vec3& to, float radius, const glm::vec3& color)
	{
		const float length = glm::distance(from, to);
		if (length < 1.0e-6f)
			return AddSphere(from, radius, color);
		constexpr int segments = 16; // Of half a circle
		const glm::vec3 axis = (to - from) / length;
		AddCircle(from, axis, radius, color);
		AddCircle(to, axis, radius, color);
		for (const glm::vec3& side : GetSides(axis))
		{
			AddLine(from + side * radius, to + side * radius, color);
			AddLine(from - side * radius, to - side * radius, color);
			for (int i = 0; i < segments; i++)
			{
				const auto getOffset = [&](int index)
				{
					const float angle = glm::pi<float>() * static_cast<float>(index) / segments;
					return glm::vec2(std::cos(angle), std::sin(angle)) * radius;
				};
				const glm::vec2 a = getOffset(i);
				const glm::vec2 b = getOffset(i + 1);
				AddLine(to + side * a.x + axis * a.y, to + side * b.x + axis * b.y, color);
				AddLine(from + side * a.x - axis * a.y, from + side * b.x - axis * b.y, color);
			}
		}
	}

	void DebugLines::AddAxes(const glm::mat4& transform, float length)
	{
		const glm::vec3 center = transform[3];
		for (int axis = 0; axis < 3; axis++)
		{
			glm::vec3 color(0.02f);
			color[axis] = 1.0f;
			AddArrow(center, center + glm::normalize(glm::vec3(transform[axis])) * length, color);
		}
	}

}
