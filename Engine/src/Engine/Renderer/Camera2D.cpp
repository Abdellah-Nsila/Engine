// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Camera2D.h"
#include "Engine/Renderer/Projection.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/rotate_vector.hpp>

namespace Engine
{

	glm::mat4 Camera2D::GetViewProjection(float aspectRatio) const
	{
		const float top = Height * 0.5f;
		const float right = top * aspectRatio;
		glm::mat4 view = glm::rotate(glm::mat4(1.0f), -Rotation, { 0.0f, 0.0f, 1.0f });
		view = glm::translate(view, { -Position, 0.0f });
		return OrthographicProjection(-right, right, -top, top, -1.0f, 1.0f) * view;
	}

	glm::vec2 Camera2D::ScreenToWorld(const glm::vec2& position, const glm::vec2& screenSize) const
	{
		const glm::vec2 fromCenter = (position - screenSize * 0.5f) * glm::vec2(1.0f, -1.0f);
		return Position + glm::rotate(fromCenter * (Height / screenSize.y), Rotation);
	}

	glm::vec2 Camera2D::WorldToScreen(const glm::vec2& position, const glm::vec2& screenSize) const
	{
		const glm::vec2 fromCenter = glm::rotate(position - Position, -Rotation) * (screenSize.y / Height);
		return fromCenter * glm::vec2(1.0f, -1.0f) + screenSize * 0.5f;
	}

}
