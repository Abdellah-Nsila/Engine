// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Renderer/Bounds.h"

#include <optional>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace Engine
{

	// The eye in a 3D world, where +Y is up. Without rotation it looks along -Z.
	class Camera
	{
		public:
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::quat Rotation = glm::identity<glm::quat>();
			float FieldOfView = glm::radians(60.0f); // From bottom to top, in radians
			// Things closer than this are cut off. There is no limit for far things.
			float NearPlane = 0.1f;

			void LookAt(const glm::vec3& target, const glm::vec3& up = { 0.0f, 1.0f, 0.0f });

			[[nodiscard]] glm::vec3 GetForward() const { return Rotation * glm::vec3(0.0f, 0.0f, -1.0f); }
			[[nodiscard]] glm::vec3 GetRight() const { return Rotation * glm::vec3(1.0f, 0.0f, 0.0f); }
			[[nodiscard]] glm::vec3 GetUp() const { return Rotation * glm::vec3(0.0f, 1.0f, 0.0f); }

			[[nodiscard]] glm::mat4 GetView() const;
			// The aspect ratio is width divided by height of the image that you draw into.
			[[nodiscard]] glm::mat4 GetProjection(float aspectRatio) const;
			[[nodiscard]] glm::mat4 GetViewProjection(float aspectRatio) const;

			// The line from the eye through a position in the window, such as the mouse. The
			// position counts from the top left corner, in the same unit as the size.
			[[nodiscard]] Ray ScreenToRay(const glm::vec2& position, const glm::vec2& screenSize) const;
			// Empty if the point is behind the camera.
			[[nodiscard]] std::optional<glm::vec2> WorldToScreen(
				const glm::vec3& position, const glm::vec2& screenSize) const;
	};

}
