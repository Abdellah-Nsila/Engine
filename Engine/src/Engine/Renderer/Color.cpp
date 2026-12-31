// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Color.h"

namespace Engine::Color
{

	glm::vec3 SrgbToLinear(const glm::vec3& color)
	{
		const glm::vec3 dark = color / 12.92f;
		const glm::vec3 bright = glm::pow((color + 0.055f) / 1.055f, glm::vec3(2.4f));
		return glm::mix(bright, dark, glm::lessThanEqual(color, glm::vec3(0.04045f)));
	}

	glm::vec3 LinearToSrgb(const glm::vec3& color)
	{
		const glm::vec3 dark = color * 12.92f;
		const glm::vec3 bright = 1.055f * glm::pow(glm::max(color, 0.0f), glm::vec3(1.0f / 2.4f)) - 0.055f;
		return glm::mix(bright, dark, glm::lessThanEqual(color, glm::vec3(0.0031308f)));
	}

	glm::vec4 Hex(uint32_t rgb, float alpha)
	{
		const glm::vec3 color = { rgb >> 16 & 0xFF, rgb >> 8 & 0xFF, rgb & 0xFF };
		return { SrgbToLinear(color / 255.0f), alpha };
	}

}
