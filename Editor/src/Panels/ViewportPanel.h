// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "ColliderLines.h"
#include "Document.h"
#include "EditorCamera.h"
#include "EditorSettings.h"
#include "Picking.h"

#include <Engine.h>

#include <imgui.h>

#include <optional>
#include <string>
#include <vector>

namespace Editor
{

	enum class Tool : uint8_t
	{
		Select,
		Move,
		Rotate,
		Scale
	};

	// Shows the scene. Here people click on things, move them, and play the game.
	class ViewportPanel
	{
		public:
			static constexpr const char* Name = "Viewport";

			ViewportPanel(Document& document, EditorSettings& settings);

			void Draw();
			void OnMouseReleased(Engine::MouseButton button) { m_Camera.OnMouseReleased(button); }

			// Moves the camera to the selection, or to the whole scene if nothing is selected.
			void FocusSelection();
			// Where a new entity should appear: in the middle of the view, on top of what is there.
			[[nodiscard]] glm::vec3 FindFreePlace();
			// Puts an entity there. Its lowest point touches the ground.
			void PlaceEntity(Engine::Entity entity, const glm::vec3& position) const;
			void SetTool(Tool tool) { m_Tool = tool; }
			[[nodiscard]] Tool GetTool() const { return m_Tool; }

			// While playing, the picture comes from the camera of the game or from the one of the editor.
			[[nodiscard]] bool ShowsGame() const { return m_Document.IsPlaying() && m_ShowsGameCamera; }
			[[nodiscard]] bool GameHasKeyboard() const { return m_GameHasKeyboard; }
			[[nodiscard]] bool GameHasMouse() const { return m_GameHasMouse; }
			// While the camera flies, letters are directions and not shortcuts.
			[[nodiscard]] bool IsFlying() const { return m_Camera.IsFlying(); }
			[[nodiscard]] bool IsBusy() const { return m_Camera.IsBusy() || m_IsGizmoUsed; }
			// True while the picture changes by itself.
			[[nodiscard]] bool IsMoving() const
			{
				return IsBusy() || m_Camera.IsMoving() || (!m_PreviewedParticles.empty() && !m_Document.IsPlaying());
			}
			[[nodiscard]] bool HasFocus() const { return m_HasFocus; }
			[[nodiscard]] bool IsFlat() const { return m_Camera.IsFlat; }

			[[nodiscard]] EditorCamera& GetCamera() { return m_Camera; }
			// Where the picture is in the window
			[[nodiscard]] glm::vec2 GetOrigin() const { return { m_Origin.x, m_Origin.y }; }
			[[nodiscard]] glm::vec2 GetSize() const { return { m_Size.x, m_Size.y }; }
			[[nodiscard]] const Engine::SceneRenderer& GetRenderer() const { return m_Renderer; }

		private:
			struct SceneIcon
			{
					Engine::Entity Entity;
					ImVec2 Position;
			};

			// Something that follows the mouse, as it was when the drag began
			struct DraggedEntity
			{
					Engine::UUID Id;
					glm::mat4 Place; // In the world, but without its own scale
					glm::vec3 Scale;
			};

			void ShowNewScene();
			void CreateTarget(Engine::Ref<Engine::Framebuffer>& target, const ImVec2& size, const char* name) const;
			void DrawTools();
			void DrawSnapSettings();
			void DrawViewOptions(float leftEnd);
			void HandleClick();
			void DrawGizmo();
			void StartDrag(const glm::mat4& gizmo);
			// Moves what is dragged to the new place of the arrows. False if nothing has changed.
			bool ContinueDrag(const glm::mat4& gizmo);
			void DrawSceneIcons();
			void DrawSelection();
			void DrawSelectionBox(Engine::Entity entity, bool isMain);
			void DrawHelpers(Engine::Entity entity);
			void DrawColliders();
			void DrawFlatGrid();
			void DrawCameraPreview();
			// Particles of the selection fly without starting the game.
			void PreviewParticles();
			void DropAsset(Engine::AssetHandle asset);
			void Render();

			[[nodiscard]] glm::vec2 GetMouseInView() const;
			// Null if the point is behind the camera
			[[nodiscard]] std::optional<ImVec2> ToScreen(const glm::vec3& position) const;
			// What is at a point of the picture, or a place on the ground
			[[nodiscard]] Hit FindPlace(const glm::vec2& position);

			Document& m_Document;
			EditorSettings& m_Settings;
			EditorCamera m_Camera;
			uint32_t m_SceneNumber = 0;

			Engine::SceneRenderer m_Renderer;
			Engine::Ref<Engine::Framebuffer> m_Target;
			Engine::Ref<Engine::Mesh> m_GridMesh;
			Engine::Ref<Engine::Material> m_GridMaterial;
			Engine::SceneRenderer m_PreviewRenderer;
			Engine::Ref<Engine::Framebuffer> m_PreviewTarget;

			Tool m_Tool = Tool::Move;
			bool m_IsLocal = false; // The arrows follow the rotation of the entity.
			bool m_ShowsGameCamera = true;
			bool m_HasGizmo = false; // It is visible in this frame.
			bool m_IsGizmoUsed = false;
			bool m_IsArrowDragged = false; // And not one of the squares between the arrows
			glm::mat4 m_DragStart = glm::mat4(1.0f); // The place of the arrows when the drag began
			std::vector<DraggedEntity> m_Dragged;
			bool m_IsClicking = false;

			// Of the current frame
			ImVec2 m_Origin = {};
			ImVec2 m_Size = {};
			bool m_IsHovered = false; // The mouse is over the picture and not over a button on it.
			bool m_HasFocus = false;
			bool m_GameHasKeyboard = false;
			bool m_GameHasMouse = false;
			std::vector<SceneIcon> m_Icons;
			std::vector<Engine::UUID> m_PreviewedParticles;
			ColliderLines m_ColliderLines;
			Engine::DebugLines m_FlatLines;
	};

}
