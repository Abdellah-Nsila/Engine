// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "EditorCamera.h"

#include <glm/glm.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>

using namespace Engine;

namespace Editor
{

	namespace
	{

		constexpr float MaxPitch = glm::radians(89.0f);
		constexpr float RadiansPerPixel = 0.003f;

		// The part of the way to a target after some time. It does not depend on the frame rate.
		float GetApproach(float speed, float seconds)
		{
			return 1.0f - std::exp(-speed * seconds);
		}

		glm::vec2 GetMouseDelta()
		{
			const ImVec2 delta = ImGui::GetIO().MouseDelta;
			return { delta.x, delta.y };
		}

	}

	void EditorCamera::Reset()
	{
		m_View = Camera();
		m_FlatView = Camera2D();
		m_FlatView.Height = 12.0f;
		m_View.Position = { 5.0f, 4.0f, 8.0f };
		const glm::vec3 forward = glm::normalize(-m_View.Position + glm::vec3(0.0f, 0.5f, 0.0f));
		m_Yaw = std::atan2(-forward.x, -forward.z);
		m_Pitch = std::asin(forward.y);
		m_Distance = glm::length(m_View.Position);
		m_View.Rotation =
			glm::angleAxis(m_Yaw, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::angleAxis(m_Pitch, glm::vec3(1.0f, 0.0f, 0.0f));
		m_Velocity = {};
		m_IsMoving = false;
	}

	void EditorCamera::LookLike(const glm::mat4& place, const CameraComponent& camera)
	{
		Reset();
		IsFlat = camera.View == CameraComponent::ViewType::Flat;
		if (IsFlat)
		{
			m_FlatView.Position = place[3];
			m_FlatView.Height = std::max(camera.Height * 1.2f, 0.1f); // A little more than the game shows
			return;
		}
		const glm::vec3 forward = glm::normalize(-glm::vec3(place[2]));
		m_View.Position = place[3];
		m_Yaw = std::atan2(-forward.x, -forward.z);
		m_Pitch = std::clamp(std::asin(std::clamp(forward.y, -1.0f, 1.0f)), -MaxPitch, MaxPitch);
		m_View.Rotation =
			glm::angleAxis(m_Yaw, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::angleAxis(m_Pitch, glm::vec3(1.0f, 0.0f, 0.0f));
		// It turns around the point on the ground that it looks at, if there is one nearby.
		const float toGround = m_View.GetForward().y < -0.01f ? -m_View.Position.y / m_View.GetForward().y : 0.0f;
		m_Distance = toGround > 1.0f && toGround < 50.0f ? toGround : 10.0f;
	}

	void EditorCamera::Focus(const Bounds& bounds)
	{
		const glm::vec3 size = bounds.GetSize();
		// Something without size, such as a lamp, still needs some space around it.
		const float radius = std::max(glm::length(size) * 0.5f, 0.75f);
		m_Distance = radius / std::sin(m_View.FieldOfView * 0.5f) * 1.1f;
		m_TargetPosition = bounds.GetCenter() - m_View.GetForward() * m_Distance;
		m_FlatTargetPosition = bounds.GetCenter();
		m_FlatTargetHeight = std::max(std::max(size.x, size.y) * 1.8f, 2.0f);
		m_Velocity = {};
		m_IsMoving = true;
	}

	Ray EditorCamera::GetRay(const glm::vec2& position, const glm::vec2& viewSize) const
	{
		if (IsFlat)
			return { glm::vec3(m_FlatView.ScreenToWorld(position, viewSize), 1000.0f), { 0.0f, 0.0f, -1.0f } };
		return m_View.ScreenToRay(position, viewSize);
	}

	void EditorCamera::StopFlying()
	{
		if (!m_IsFlying)
			return;
		m_IsFlying = false;
		Engine::Input::SetCursorMode(CursorMode::Normal);
	}

	void EditorCamera::OnMouseReleased(MouseButton button)
	{
		if (button == MouseButton::Right)
			StopFlying();
	}

	void EditorCamera::Turn(const glm::vec2& mouseDelta, const EditorSettings& settings)
	{
		const float speed = RadiansPerPixel * settings.MouseSpeed;
		m_Yaw -= mouseDelta.x * speed;
		m_Pitch -= mouseDelta.y * speed * (settings.IsMouseInverted ? -1.0f : 1.0f);
		m_Pitch = std::clamp(m_Pitch, -MaxPitch, MaxPitch);
		m_View.Rotation =
			glm::angleAxis(m_Yaw, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::angleAxis(m_Pitch, glm::vec3(1.0f, 0.0f, 0.0f));
	}

	void EditorCamera::Update(EditorSettings& settings, const Input& input, float seconds)
	{
		if (m_IsMoving)
		{
			const float part = GetApproach(14.0f, seconds);
			m_View.Position = glm::mix(m_View.Position, m_TargetPosition, part);
			m_FlatView.Position = glm::mix(m_FlatView.Position, m_FlatTargetPosition, part);
			m_FlatView.Height = glm::mix(m_FlatView.Height, m_FlatTargetHeight, part);
			const float rest = IsFlat ? glm::distance(m_FlatView.Position, m_FlatTargetPosition) / m_FlatView.Height
									  : glm::distance(m_View.Position, m_TargetPosition) / m_Distance;
			m_IsMoving = rest > 0.001f;
		}
		if (IsFlat)
		{
			StopFlying();
			Update2D(input);
		}
		else
			Update3D(settings, input, seconds);
	}

	void EditorCamera::Update3D(EditorSettings& settings, const Input& input, float seconds)
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (input.IsHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
		{
			m_IsFlying = true;
			m_IsMoving = false;
			Engine::Input::SetCursorMode(CursorMode::Locked);
		}

		if (m_IsFlying)
		{
			Turn(Engine::Input::GetMouseDelta(), settings);
			// The wheel changes the speed, as in most editors.
			const float scroll = Engine::Input::GetMouseScroll().y;
			if (scroll != 0.0f)
				settings.CameraSpeed = std::clamp(settings.CameraSpeed * std::pow(1.15f, scroll), 0.1f, 500.0f);
		}

		// The camera gets faster and slower smoothly.
		glm::vec3 direction = {};
		if (m_IsFlying)
		{
			const auto getAxis = [](Key positive, Key negative)
			{ return float(Engine::Input::IsKeyDown(positive)) - float(Engine::Input::IsKeyDown(negative)); };
			direction += m_View.GetRight() * getAxis(Key::D, Key::A);
			direction += m_View.GetForward() * getAxis(Key::W, Key::S);
			direction += glm::vec3(0.0f, 1.0f, 0.0f) * getAxis(Key::E, Key::Q);
			if (glm::length(direction) > 1.0f)
				direction = glm::normalize(direction);
			if (Engine::Input::IsKeyDown(Key::LeftShift))
				direction *= 4.0f;
		}
		m_Velocity = glm::mix(m_Velocity, direction * settings.CameraSpeed, GetApproach(12.0f, seconds));
		if (glm::length(m_Velocity) < 0.001f * settings.CameraSpeed)
			m_Velocity = {};
		m_View.Position += m_Velocity * seconds;
		if (m_IsFlying)
			return;

		if (input.IsHovered && (ImGui::IsMouseClicked(ImGuiMouseButton_Middle) ||
								(io.KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left))))
		{
			m_IsDragging = true;
			m_IsMoving = false;
		}
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle) && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
			m_IsDragging = false;
		if (m_IsDragging)
		{
			const glm::vec2 delta = GetMouseDelta();
			if (ImGui::IsMouseDown(ImGuiMouseButton_Middle))
			{
				// The point in the center follows the mouse exactly.
				const float metersPerPixel =
					2.0f * m_Distance * std::tan(m_View.FieldOfView * 0.5f) / std::max(input.ViewSize.y, 1.0f);
				m_View.Position += (m_View.GetUp() * delta.y - m_View.GetRight() * delta.x) * metersPerPixel;
			}
			else
			{
				const glm::vec3 pivot = GetPivot();
				Turn(delta, settings);
				m_View.Position = pivot - m_View.GetForward() * m_Distance;
			}
		}

		if (input.IsHovered && io.MouseWheel != 0.0f)
		{
			// Zooming in never stops at the center. It moves the center forward instead.
			const glm::vec3 pivot = GetPivot();
			const float distance = std::max(m_Distance * std::pow(0.88f, io.MouseWheel), 0.5f);
			const float movement =
				std::max(m_Distance - distance, io.MouseWheel > 0.0f ? 0.05f * io.MouseWheel : -1e9f);
			m_View.Position = pivot - m_View.GetForward() * (m_Distance - movement);
			m_Distance = distance;
			m_IsMoving = false;
		}
	}

	void EditorCamera::Update2D(const Input& input)
	{
		const ImGuiIO& io = ImGui::GetIO();
		const bool isClicked =
			ImGui::IsMouseClicked(ImGuiMouseButton_Middle) || ImGui::IsMouseClicked(ImGuiMouseButton_Right);
		if (input.IsHovered && isClicked)
		{
			m_IsDragging = true;
			m_IsMoving = false;
		}
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle) && !ImGui::IsMouseDown(ImGuiMouseButton_Right))
			m_IsDragging = false;
		if (m_IsDragging)
		{
			const glm::vec2 delta = GetMouseDelta() * (m_FlatView.Height / std::max(input.ViewSize.y, 1.0f));
			m_FlatView.Position += glm::vec2(-delta.x, delta.y);
		}
		if (input.IsHovered && io.MouseWheel != 0.0f)
		{
			// The point under the mouse stays where it is.
			const glm::vec2 before = m_FlatView.ScreenToWorld(input.MousePosition, input.ViewSize);
			m_FlatView.Height = std::clamp(m_FlatView.Height * std::pow(0.88f, io.MouseWheel), 0.1f, 10000.0f);
			m_FlatView.Position += before - m_FlatView.ScreenToWorld(input.MousePosition, input.ViewSize);
			m_IsMoving = false;
		}
	}

}
