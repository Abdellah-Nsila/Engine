// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Projection.h"
#include "Engine/Core/Assert.h"

namespace Engine
{

	glm::mat4 PerspectiveProjection(float verticalFieldOfView, float aspectRatio, float nearPlane)
	{
		ENGINE_CORE_ASSERT(aspectRatio > 0.0f && nearPlane > 0.0f);
		const float scale = 1.0f / std::tan(verticalFieldOfView * 0.5f);
		glm::mat4 result(0.0f);
		result[0][0] = scale / aspectRatio;
		result[1][1] = scale;
		result[2][3] = -1.0f; // w = distance from the camera
		result[3][2] = nearPlane; // depth = near / distance
		return result;
	}

	glm::mat4 OrthographicProjection(float left, float right, float bottom, float top, float nearPlane, float farPlane)
	{
		ENGINE_CORE_ASSERT(left != right && bottom != top && nearPlane != farPlane);
		glm::mat4 result(1.0f);
		result[0][0] = 2.0f / (right - left);
		result[1][1] = 2.0f / (top - bottom);
		result[2][2] = 1.0f / (farPlane - nearPlane);
		result[3][0] = -(right + left) / (right - left);
		result[3][1] = -(top + bottom) / (top - bottom);
		result[3][2] = farPlane / (farPlane - nearPlane);
		return result;
	}

}
