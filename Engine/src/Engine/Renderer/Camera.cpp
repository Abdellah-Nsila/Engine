#include "enginepch.h"
#include "Engine/Renderer/Camera.h"
#include "Engine/Renderer/Projection.h"

#include <glm/glm.hpp>

namespace Engine
{

	void Camera::LookAt(const glm::vec3& target, const glm::vec3& up)
	{
		const glm::vec3 offset = target - Position;
		const float distance = glm::length(offset);
		if (distance < 1.0e-6f)
			return;
		const glm::vec3 direction = offset / distance;
		// Straight up or down: any other direction can be "up" in the image.
		const bool isParallel = std::abs(glm::dot(direction, glm::normalize(up))) > 0.9999f;
		Rotation = glm::quatLookAt(direction, isParallel ? glm::vec3(0.0f, 0.0f, -1.0f) : up);
	}

	glm::mat4 Camera::GetView() const
	{
		glm::mat4 view = glm::mat4_cast(glm::conjugate(Rotation));
		view[3] = view * glm::vec4(-Position, 1.0f);
		return view;
	}

	glm::mat4 Camera::GetProjection(float aspectRatio) const
	{
		return PerspectiveProjection(FieldOfView, aspectRatio, NearPlane);
	}

	glm::mat4 Camera::GetViewProjection(float aspectRatio) const
	{
		return GetProjection(aspectRatio) * GetView();
	}

	Ray Camera::ScreenToRay(const glm::vec2& position, const glm::vec2& screenSize) const
	{
		const glm::vec2 fromCenter = (position / screenSize * 2.0f - 1.0f) * glm::vec2(1.0f, -1.0f);
		const float up = std::tan(FieldOfView * 0.5f);
		const float right = up * screenSize.x / screenSize.y;
		const glm::vec3 direction = { fromCenter.x * right, fromCenter.y * up, -1.0f };
		return { Position, glm::normalize(Rotation * direction) };
	}

	std::optional<glm::vec2> Camera::WorldToScreen(const glm::vec3& position, const glm::vec2& screenSize) const
	{
		const glm::vec4 clip = GetViewProjection(screenSize.x / screenSize.y) * glm::vec4(position, 1.0f);
		if (clip.w <= 0.0f)
			return std::nullopt;
		const glm::vec2 fromCenter = glm::vec2(clip) / clip.w;
		return (fromCenter * glm::vec2(0.5f, -0.5f) + 0.5f) * screenSize;
	}

}
