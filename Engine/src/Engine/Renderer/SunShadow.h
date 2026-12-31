// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Renderer/Camera.h"

#include <array>
#include <cstdint>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace Engine
{

	// One square image that the sun "sees". Everything is relative to the camera. A position in
	// the image is (right, down, to the sun) * Scale + Offset, from 0 to 1.
	struct ShadowCascade
	{
			glm::vec3 Offset = { 0.0f, 0.0f, 0.0f };
			float Scale = 1.0f;
			float PixelSize = 1.0f; // In meters
			glm::mat4 ViewProjection = glm::mat4(1.0f);
	};

	// Shadows near the camera need small pixels, and far away large ones are enough. So each
	// cascade covers a larger area than the one before with the same number of pixels.
	struct ShadowCascades
	{
			static constexpr uint32_t MaxCount = 4;

			glm::vec3 Right = { 1.0f, 0.0f, 0.0f };
			glm::vec3 Down = { 0.0f, 0.0f, 1.0f };
			glm::vec3 ToSun = { 0.0f, 1.0f, 0.0f };
			std::array<ShadowCascade, MaxCount> Items = {};
			uint32_t Count = 0;
	};

	// The images only move by whole pixels when the camera moves. Without this, the edges of
	// shadows would flicker.
	[[nodiscard]] ShadowCascades CalculateShadowCascades(
		const Camera& camera, float aspectRatio, const glm::vec3& sunDirection, uint32_t count, float distance,
		uint32_t imageSize);

}
