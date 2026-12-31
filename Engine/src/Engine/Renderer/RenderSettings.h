// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstdint>

namespace Engine
{

	// How light turns into the colors of the final image.
	enum class ToneMapping : uint8_t
	{
		None, // Cuts off everything that is brighter than 1
		Film, // Strong contrast, and very bright colors become white
		Neutral // Keeps the colors of the materials
	};

	// Quality against speed. Start with Low, Medium or High and change single values.
	struct RenderSettings
	{
			// The shadow of the sun. More cascades keep it sharp over a larger distance.
			uint32_t ShadowCascades = 3; // 0 to 4. 0 turns the shadow off.
			uint32_t ShadowSize = 2048; // Pixels along one side of each cascade
			float ShadowDistance = 100.0f;
			uint32_t ShadowSoftness = 2; // 1 has hard edges, 3 has the softest ones.

			// The size of the scene compared with the target. 0.5 has a quarter of the pixels.
			float RenderScale = 1.0f;
			bool HasBloom = true; // Bright things glow.
			bool HasSmoothEdges = true; // Hides the stairs along edges (FXAA).

			// Keeps images sharp on surfaces that are seen at a flat angle. 1 turns it off.
			float Anisotropy = 8.0f;

			[[nodiscard]] static RenderSettings Low();
			[[nodiscard]] static RenderSettings Medium() { return {}; }
			[[nodiscard]] static RenderSettings High();

			bool operator==(const RenderSettings&) const = default;
	};

}
