// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

namespace Engine
{

	// Looks at a flat world, where +X is right and +Y is up.
	class Camera2D
	{
		public:
			glm::vec2 Position = { 0.0f, 0.0f }; // The center of the view
			float Height = 10.0f; // The part of the world that fits between bottom and top
			float Rotation = 0.0f; // In radians, counter-clockwise

			// The aspect ratio is width divided by height of the image that you draw into.
			[[nodiscard]] glm::mat4 GetViewProjection(float aspectRatio) const;

			// Converts a position in the window, such as the mouse, to the world. Both
			// parameters have the same unit, and the position counts from the top left corner.
			[[nodiscard]] glm::vec2 ScreenToWorld(const glm::vec2& position, const glm::vec2& screenSize) const;
			[[nodiscard]] glm::vec2 WorldToScreen(const glm::vec2& position, const glm::vec2& screenSize) const;
	};

}
