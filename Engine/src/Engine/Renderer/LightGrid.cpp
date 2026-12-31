// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/LightGrid.h"
#include "Engine/Debug/Profile.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

namespace Engine
{

	void LightGrid::Clear()
	{
		m_Lights.clear();
		m_Spheres.clear();
		m_Cells.clear();
		m_Numbers.clear();
	}

	void LightGrid::Add(const PointLight& light)
	{
		if (light.Range <= 0.0f)
			return;
		m_Lights.push_back(
			{
				.PositionAndRange = glm::vec4(light.Position, light.Range),
				.Color = glm::vec4(light.Color * light.Intensity * glm::pi<float>(), 0.0f),
				.Direction = { 0.0f, 0.0f, 0.0f, 1.0f },
			});
		m_Spheres.emplace_back(light.Position, light.Range);
	}

	void LightGrid::Add(const SpotLight& light)
	{
		if (light.Range <= 0.0f || light.OuterAngle <= 0.0f || glm::length(light.Direction) < 1.0e-6f)
			return;
		const glm::vec3 direction = glm::normalize(light.Direction);
		const float outer = std::cos(std::min(light.OuterAngle, glm::radians(89.0f)));
		const float inner = std::cos(std::min(light.InnerAngle, light.OuterAngle));
		const float scale = 1.0f / std::max(inner - outer, 1.0e-4f);
		m_Lights.push_back(
			{
				.PositionAndRange = glm::vec4(light.Position, light.Range),
				.Color = glm::vec4(light.Color * light.Intensity * glm::pi<float>(), scale),
				.Direction = glm::vec4(direction, -outer * scale),
			});

		// The smallest sphere around the cone
		const bool isWide = outer < glm::one_over_root_two<float>();
		const float center = isWide ? light.Range * outer : light.Range * 0.5f / outer;
		const float radius = isWide ? light.Range * std::sqrt(1.0f - outer * outer) : center;
		m_Spheres.emplace_back(light.Position + direction * center, radius);
	}

	float LightGrid::GetSliceScale()
	{
		return static_cast<float>(Slices - 2) / std::log2(LastSliceStart);
	}

	void LightGrid::Build(const Camera& camera, float aspectRatio)
	{
		ENGINE_PROFILE_FUNCTION();
		m_Cells.clear();
		m_Numbers.clear();
		if (m_Lights.empty())
			return;

		FindAreas(camera, aspectRatio);

		// Count the lights of each cell first. Then every cell knows where its list starts.
		m_Cells.resize(size_t(Columns) * Rows * Slices, glm::uvec2(0));
		const auto forEachCell = [this](const Area& area, const auto& function)
		{
			for (uint32_t row = area.Top; row <= area.Bottom; row++)
			{
				glm::uvec2* cells = &m_Cells[size_t(area.Slice * Rows + row) * Columns];
				for (uint32_t column = area.Left; column <= area.Right; column++)
					function(cells[column]);
			}
		};
		for (const Area& area : m_Areas)
			forEachCell(area, [](glm::uvec2& cell) { cell.y++; });

		uint32_t next = 0;
		for (glm::uvec2& cell : m_Cells)
		{
			cell.x = next;
			next += std::exchange(cell.y, 0u);
		}
		m_Numbers.resize(next);
		for (const Area& area : m_Areas)
			forEachCell(area, [&](glm::uvec2& cell) { m_Numbers[cell.x + cell.y++] = area.Light; });

		for (Light& light : m_Lights)
			light.PositionAndRange -= glm::vec4(camera.Position, 0.0f);
	}

	void LightGrid::FindAreas(const Camera& camera, float aspectRatio)
	{
		m_Areas.clear();
		const glm::vec3 right = camera.GetRight();
		const glm::vec3 up = camera.GetUp();
		const glm::vec3 forward = camera.GetForward();
		const float height = std::tan(camera.FieldOfView * 0.5f);
		const float width = height * aspectRatio;
		const float scale = GetSliceScale();

		const auto getSlice = [&](float distance)
		{ return static_cast<uint32_t>(std::clamp(std::log2(distance) * scale + 1.0f, 0.0f, float(Slices - 1))); };
		// From the left edge (0) to the right edge (count) of the image
		const auto toCell = [](float position, float size, uint32_t count)
		{ return (position / size * 0.5f + 0.5f) * static_cast<float>(count); };

		for (uint32_t i = 0; i < m_Spheres.size(); i++)
		{
			const glm::vec3 offset = glm::vec3(m_Spheres[i]) - camera.Position;
			const float radius = m_Spheres[i].w;
			const float distance = glm::dot(offset, forward);
			if (distance + radius <= camera.NearPlane)
				continue;

			const float x = glm::dot(offset, right);
			const float y = -glm::dot(offset, up); // Downwards
			const uint32_t last = getSlice(distance + radius);
			for (uint32_t slice = getSlice(std::max(distance - radius, camera.NearPlane)); slice <= last; slice++)
			{
				// Slightly deeper than in the shader, which rounds in its own way
				const float start =
					slice == 0 ? camera.NearPlane : std::exp2(static_cast<float>(slice - 1) / scale) * 0.999f;
				const float end = slice == Slices - 1 ? std::numeric_limits<float>::infinity()
													  : std::exp2(static_cast<float>(slice) / scale) * 1.001f;

				// The part of the sphere inside of this slice fits into a smaller circle.
				const float outside = std::max({ start - distance, distance - end, 0.0f });
				const float circleSquared = radius * radius - outside * outside;
				if (circleSquared <= 0.0f)
					continue;
				const float circle = std::sqrt(circleSquared);

				// Things look larger at the start of the slice and are closer to the center at its end.
				const auto low = [&](float value) { return value / (value < 0.0f ? start : end); };
				const auto high = [&](float value) { return value / (value > 0.0f ? start : end); };
				const float firstColumn = toCell(low(x - circle), width, Columns);
				const float lastColumn = toCell(high(x + circle), width, Columns);
				const float firstRow = toCell(low(y - circle), height, Rows);
				const float lastRow = toCell(high(y + circle), height, Rows);
				if (lastColumn < 0.0f || firstColumn >= float(Columns) || lastRow < 0.0f || firstRow >= float(Rows))
					continue;
				m_Areas.push_back(
					{
						.Light = i,
						.Slice = slice,
						.Left = static_cast<uint32_t>(std::max(firstColumn, 0.0f)),
						.Right = static_cast<uint32_t>(std::min(lastColumn, float(Columns - 1))),
						.Top = static_cast<uint32_t>(std::max(firstRow, 0.0f)),
						.Bottom = static_cast<uint32_t>(std::min(lastRow, float(Rows - 1))),
					});
			}
		}
	}

}
