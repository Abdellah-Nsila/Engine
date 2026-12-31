// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/Texture.h"

#include <cstdint>
#include <string>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	enum class AlphaMode : uint8_t
	{
		Opaque, // Ignores alpha
		Mask, // Cuts out every pixel below AlphaCutoff: leaves, fences
		Blend // Transparent: glass, smoke. Slower, so use it only where needed.
	};

	// How a surface looks. The values are the same as in Blender and glTF. An image is
	// multiplied with the value above it. You can change a material at any time.
	struct Material
	{
			std::string Name = "Material";

			glm::vec4 BaseColor = { 1.0f, 1.0f, 1.0f, 1.0f }; // Linear. See Engine/Renderer/Color.h.
			Ref<Texture> BaseColorImage = {}; // sRGB

			float Metallic = 0.0f; // 1 for metal and 0 for everything else
			float Roughness = 0.5f; // 0 is a mirror, 1 is chalk
			// Green is the roughness and blue is metallic. Red is 0 where little light from the
			// surroundings arrives, such as in corners.
			Ref<Texture> SurfaceImage = {};
			float OcclusionStrength = 1.0f;

			Ref<Texture> NormalImage = {}; // Small bumps
			float NormalStrength = 1.0f;

			// Light that the surface sends out. Values above 1 glow.
			glm::vec3 Emissive = { 0.0f, 0.0f, 0.0f };
			Ref<Texture> EmissiveImage = {}; // sRGB

			// A thin layer of clear paint above everything else, as on cars.
			float Clearcoat = 0.0f;
			float ClearcoatRoughness = 0.05f;

			AlphaMode Alpha = AlphaMode::Opaque;
			float AlphaCutoff = 0.5f;
			bool IsDoubleSided = false; // Visible from both sides
			bool IsUnlit = false; // Shows the base color and ignores all lights

			// Repeats and moves all images.
			glm::vec2 UVScale = { 1.0f, 1.0f };
			glm::vec2 UVOffset = { 0.0f, 0.0f };

			bool operator==(const Material&) const = default;
	};

}
