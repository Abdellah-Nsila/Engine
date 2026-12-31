// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "EditorSettings.h"

#include <Engine.h>

namespace Editor
{

	// The eye of the editor. In 3D it flies: right mouse button with W, A, S, D, Q and E. The
	// middle button moves it sideways, Alt with the left button turns it around the center, and
	// the wheel moves it closer. In 2D it only moves and zooms.
	class EditorCamera
	{
		public:
			struct Input
			{
					bool IsHovered = false; // The mouse is over the picture and over nothing else.
					glm::vec2 MousePosition = {}; // From the top left corner of the picture
					glm::vec2 ViewSize = {};
			};

			void Update(EditorSettings& settings, const Input& input, float seconds);
			// Ends the flight. The event of the mouse button arrives even if the mouse is locked.
			void OnMouseReleased(Engine::MouseButton button);

			// Moves so that the box fills the view.
			void Focus(const Engine::Bounds& bounds);
			// Back to where a new scene is visible
			void Reset();
			// Looks at a scene like one of its cameras.
			void LookLike(const glm::mat4& place, const Engine::CameraComponent& camera);

			// While flying, letters are directions and not shortcuts.
			[[nodiscard]] bool IsFlying() const { return m_IsFlying; }
			[[nodiscard]] bool IsBusy() const { return m_IsFlying || m_IsDragging; }
			[[nodiscard]] bool IsMoving() const { return m_IsMoving || m_Velocity != glm::vec3(0.0f); }

			[[nodiscard]] const Engine::Camera& GetView() const { return m_View; }
			[[nodiscard]] const Engine::Camera2D& GetFlatView() const { return m_FlatView; }
			// The line through a point of the picture. In 2D it goes straight into the depth.
			[[nodiscard]] Engine::Ray GetRay(const glm::vec2& position, const glm::vec2& viewSize) const;

			bool IsFlat = false;

		private:
			void Update3D(EditorSettings& settings, const Input& input, float seconds);
			void Update2D(const Input& input);
			void Turn(const glm::vec2& mouseDelta, const EditorSettings& settings);
			void StopFlying();
			[[nodiscard]] glm::vec3 GetPivot() const { return m_View.Position + m_View.GetForward() * m_Distance; }

			Engine::Camera m_View;
			Engine::Camera2D m_FlatView;
			float m_Yaw = 0.0f;
			float m_Pitch = 0.0f;
			float m_Distance = 10.0f; // To the point that it turns around
			glm::vec3 m_Velocity = {};
			bool m_IsFlying = false;
			bool m_IsDragging = false;

			// A jump to another place takes a moment, so people see where they go.
			bool m_IsMoving = false;
			glm::vec3 m_TargetPosition = {};
			glm::vec2 m_FlatTargetPosition = {};
			float m_FlatTargetHeight = 10.0f;
	};

}
