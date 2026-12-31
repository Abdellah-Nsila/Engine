// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/SunShadow.h"
#include "Engine/Core/Assert.h"

#include <glm/glm.hpp>

namespace Engine
{

	ShadowCascades CalculateShadowCascades(
		const Camera& camera, float aspectRatio, const glm::vec3& sunDirection, uint32_t count, float distance,
		uint32_t imageSize)
	{
		ENGINE_CORE_ASSERT(count <= ShadowCascades::MaxCount && imageSize > 0);
		distance = std::max(distance, camera.NearPlane * 2.0f);
		ShadowCascades result;
		result.Count = count;
		result.ToSun = -glm::normalize(sunDirection);
		const glm::vec3 helper =
			std::abs(result.ToSun.y) > 0.99f ? glm::vec3(0.0f, 0.0f, -1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
		result.Right = glm::normalize(glm::cross(helper, result.ToSun));
		result.Down = glm::cross(result.Right, result.ToSun);

		const float up = std::tan(camera.FieldOfView * 0.5f);
		const float cornerSquared = up * up * (1.0f + aspectRatio * aspectRatio);
		const float first = std::min(std::max(camera.NearPlane, 1.0f), distance * 0.5f);
		const glm::vec3 forward = camera.GetForward();

		float start = camera.NearPlane;
		for (uint32_t i = 0; i < count; i++)
		{
			// Between equal parts and parts that grow by the same factor
			const float progress = static_cast<float>(i + 1) / static_cast<float>(count);
			const float end = glm::mix(distance * progress, first * std::pow(distance / first, progress), 0.8f);

			// A sphere around this part of the view keeps its size when the camera turns.
			const float center = std::min((start + end) * 0.5f * (1.0f + cornerSquared), end);
			float radius = std::sqrt((end - center) * (end - center) + end * end * cornerSquared);
			radius = std::ceil(radius * 16.0f) / 16.0f;
			start = end;

			ShadowCascade& cascade = result.Items[i];
			cascade.Scale = 0.5f / radius;
			cascade.PixelSize = 2.0f * radius / static_cast<float>(imageSize);

			// Whole pixels, counted from the center of the world
			const auto snap = [&](const glm::vec3& axis)
			{
				const double pixel = cascade.PixelSize;
				const double cameraPosition = glm::dot(glm::dvec3(axis), glm::dvec3(camera.Position));
				const double position = cameraPosition + double(glm::dot(axis, forward * center));
				return static_cast<float>(std::round(position / pixel) * pixel - cameraPosition);
			};
			const glm::vec3 position = { snap(result.Right), snap(result.Down),
										 glm::dot(result.ToSun, forward * center) };
			cascade.Offset = 0.5f - position * cascade.Scale;

			// The same as a matrix, where X and Y go from -1 to 1 and Y points up
			const glm::vec4 rowX = glm::vec4(result.Right * cascade.Scale * 2.0f, cascade.Offset.x * 2.0f - 1.0f);
			const glm::vec4 rowY = glm::vec4(result.Down * cascade.Scale * -2.0f, 1.0f - cascade.Offset.y * 2.0f);
			const glm::vec4 rowZ = glm::vec4(result.ToSun * cascade.Scale, cascade.Offset.z);
			cascade.ViewProjection = glm::transpose(glm::mat4(rowX, rowY, rowZ, glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)));
		}
		return result;
	}

}
