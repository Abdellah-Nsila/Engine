// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstdint>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

// The engine calculates with linear light. Color pickers, web colors and image files use
// sRGB values, which are spaced for the eye. These functions convert between them.
namespace Engine::Color
{

	[[nodiscard]] glm::vec3 SrgbToLinear(const glm::vec3& color);
	[[nodiscard]] glm::vec3 LinearToSrgb(const glm::vec3& color);

	// Hex(0xFF8000) is the orange that a web page shows for #FF8000.
	[[nodiscard]] glm::vec4 Hex(uint32_t rgb, float alpha = 1.0f);

	inline constexpr glm::vec4 White = { 1.0f, 1.0f, 1.0f, 1.0f };
	inline constexpr glm::vec4 Black = { 0.0f, 0.0f, 0.0f, 1.0f };
	inline constexpr glm::vec4 Transparent = { 0.0f, 0.0f, 0.0f, 0.0f };

}
