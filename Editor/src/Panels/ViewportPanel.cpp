// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Panels/ViewportPanel.h"
#include "EntityTemplates.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

#include <ImGuizmo.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

using namespace Engine;

namespace Editor
{

	namespace
	{

		// A square with lines at its edges, stronger ones every 10 meters
		Ref<Texture> CreateGridImage()
		{
			constexpr uint32_t size = 1024;
			constexpr uint32_t cell = size / 10;
			Image image(size, size, 4);
			for (uint32_t y = 0; y < size; y++)
			{
				for (uint32_t x = 0; x < size; x++)
				{
					const auto getDistance = [](uint32_t position, uint32_t step)
					{ return std::min(position % step, step - position % step); };
					const uint32_t strong = std::min({ x, y, size - x, size - y });
					const uint32_t weak = std::min(getDistance(x, cell), getDistance(y, cell));
					const std::span<uint8_t> pixel = image.GetPixel(x, y);
					std::ranges::fill(pixel.first(3), uint8_t(255));
					pixel[3] = strong < 2 ? 220 : weak < 1 ? 130 : 0;
				}
			}
			return Device::Get().CreateTexture(image, true, "Grid");
		}

		ImGuizmo::OPERATION GetOperation(Tool tool, bool isFlat)
		{
			switch (tool)
			{
				case Tool::Rotate: return isFlat ? ImGuizmo::ROTATE_Z : ImGuizmo::ROTATE;
				case Tool::Scale: return ImGuizmo::SCALE;
				case Tool::Move:
				case Tool::Select: break;
			}
			return ImGuizmo::TRANSLATE;
		}

		// The mouse is over one of the arrows, or over the middle where they meet.
		bool IsOverArrow(Tool tool)
		{
			static constexpr std::array moving = { ImGuizmo::TRANSLATE_X, ImGuizmo::TRANSLATE_Y,
												   ImGuizmo::TRANSLATE_Z };
			static constexpr std::array scaling = { ImGuizmo::SCALE_X, ImGuizmo::SCALE_Y, ImGuizmo::SCALE_Z };
			return std::ranges::any_of(
				tool == Tool::Scale ? scaling : moving,
				[](ImGuizmo::OPERATION arrow) { return ImGuizmo::IsOver(arrow); });
		}

		// The place in the world, but without the scale of the entity itself. That can be zero or
		// negative, and then a matrix does not tell where the entity points.
		glm::mat4 GetUnscaledPlace(Entity entity)
		{
			TransformComponent transform = entity.GetTransform();
			transform.Scale = glm::vec3(1.0f);
			const Entity parent = entity.GetParent();
			return parent ? parent.GetWorldTransform() * transform.GetMatrix() : transform.GetMatrix();
		}

		// Buttons on top of the picture
		void BeginOverlay(const char* name, const ImVec2& position)
		{
			ImVec4 color = Theme::GetColors().Popup;
			color.w = 0.92f;
			ImGui::SetCursorScreenPos(position);
			ImGui::PushStyleColor(ImGuiCol_ChildBg, color);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Theme::Scaled(4.0f), Theme::Scaled(4.0f)));
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Theme::Scaled(2.0f), Theme::Scaled(2.0f)));
			ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, Theme::Scaled(6.0f));
			ImGui::BeginChild(
				name, { 0.0f, 0.0f },
				ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize |
					ImGuiChildFlags_AlwaysUseWindowPadding,
				ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		}

		void EndOverlay()
		{
			ImGui::EndChild();
			ImGui::PopStyleVar(3);
			ImGui::PopStyleColor();
		}

		void DrawDivider()
		{
			ImGui::SameLine();
			const ImVec2 start = ImGui::GetCursorScreenPos();
			const float height = ImGui::GetFrameHeight();
			ImGui::GetWindowDrawList()->AddLine(
				{ start.x + Theme::Scaled(3.0f), start.y + height * 0.2f },
				{ start.x + Theme::Scaled(3.0f), start.y + height * 0.8f }, ImGui::GetColorU32(ImGuiCol_Border));
			ImGui::Dummy({ Theme::Scaled(6.0f), height });
			ImGui::SameLine();
		}

	}

	ViewportPanel::ViewportPanel(Document& document, EditorSettings& settings)
		: m_Document(document), m_Settings(settings)
	{
		m_Camera.Reset();
		MeshData plane = CreatePlane({ 400.0f, 400.0f });
		for (MeshVertex& vertex : plane.Vertices)
			vertex.UV *= 40.0f; // One image is 10 meters large.
		m_GridMesh = CreateRef<Mesh>(plane, "Grid");
		m_GridMaterial = CreateRef<Material>(Material{
			.Name = "Grid",
			.BaseColor = { 0.05f, 0.05f, 0.06f, 1.0f },
			.BaseColorImage = CreateGridImage(),
			.Alpha = AlphaMode::Blend,
			.IsDoubleSided = true,
			.IsUnlit = true,
		});
	}

	void ViewportPanel::ShowNewScene()
	{
		m_SceneNumber = m_Document.GetSceneNumber();
		// Start where the game starts. In a new scene, the ground should be visible from the side.
		const Entity camera = m_Document.GetScene().FindActiveCamera();
		m_Camera.Reset();
		if (!camera)
			return;
		const auto& component = camera.Get<CameraComponent>();
		if (m_Document.GetFileName().empty())
			m_Camera.IsFlat = component.View == CameraComponent::ViewType::Flat;
		else
			m_Camera.LookLike(camera.GetWorldTransform(), component);
	}

	void ViewportPanel::CreateTarget(Ref<Framebuffer>& target, const ImVec2& size, const char* name) const
	{
		// The desktop may enlarge the window. The picture has all pixels of the screen anyway.
		const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
		const auto width = static_cast<uint32_t>(std::max(size.x * scale.x, 1.0f));
		const auto height = static_cast<uint32_t>(std::max(size.y * scale.y, 1.0f));
		if (target && target->GetWidth() == width && target->GetHeight() == height)
			return;
		Device& device = Device::Get();
		const Ref<Texture> image = device.CreateTexture(
			{ .Format = TextureFormat::RGBA8, .Width = width, .Height = height, .MipLevels = 1, .Name = name });
		target = device.CreateFramebuffer({ .Colors = { { image } }, .Name = name });
	}

	glm::vec2 ViewportPanel::GetMouseInView() const
	{
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		return { mouse.x - m_Origin.x, mouse.y - m_Origin.y };
	}

	std::optional<ImVec2> ViewportPanel::ToScreen(const glm::vec3& position) const
	{
		const glm::vec2 size = { m_Size.x, m_Size.y };
		std::optional<glm::vec2> result;
		if (m_Camera.IsFlat)
			result = m_Camera.GetFlatView().WorldToScreen(position, size);
		else
			result = m_Camera.GetView().WorldToScreen(position, size);
		if (!result)
			return std::nullopt;
		return ImVec2(m_Origin.x + result->x, m_Origin.y + result->y);
	}

	void ViewportPanel::FocusSelection()
	{
		Bounds bounds;
		for (const Entity entity : m_Document.GetSelectedRoots())
			bounds.Add(GetWorldBounds(entity));
		if (bounds.IsEmpty())
		{
			for (const Entity entity : m_Document.GetScene().GetRootEntities())
				bounds.Add(GetWorldBounds(entity));
		}
		if (!bounds.IsEmpty())
			m_Camera.Focus(bounds);
	}

	void ViewportPanel::Draw()
	{
		m_IsHovered = false;
		m_HasFocus = false;
		m_GameHasKeyboard = false;
		m_GameHasMouse = false;
		if (m_SceneNumber != m_Document.GetSceneNumber())
			ShowNewScene();

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		const bool isVisible = ImGui::Begin(
			Name, nullptr,
			ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoFocusOnAppearing);
		ImGui::PopStyleVar();
		m_HasFocus = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
		m_Origin = ImGui::GetCursorScreenPos();
		m_Size = ImGui::GetContentRegionAvail();
		if (!isVisible || m_Size.x < 16.0f || m_Size.y < 16.0f)
		{
			ImGui::End();
			return;
		}

		// The picture is drawn at the end, when everything has moved. The window shows it after that.
		CreateTarget(m_Target, m_Size, "Viewport");
		ImGui::Image(static_cast<ImTextureID>(m_Target->GetColor()->GetNativeHandle()), m_Size);
		const bool isPictureHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
		bool isPreview = false;
		const AssetHandle dropped = Widgets::AcceptAsset(AssetType::None, &isPreview);
		if (dropped.IsValid() && !isPreview)
			DropAsset(dropped);

		DrawTools();
		m_IsHovered = isPictureHovered && !ImGui::IsAnyItemHovered() &&
					  ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
		// The right button gives the panel the focus too, or the keys would go somewhere else.
		if (m_IsHovered &&
			(ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle)))
			ImGui::SetWindowFocus();

		if (ShowsGame())
		{
			const bool isRunning = m_Document.GetPlayState() == PlayState::Playing;
			m_GameHasKeyboard = isRunning && m_HasFocus;
			m_GameHasMouse = m_GameHasKeyboard && isPictureHovered;
			m_Icons.clear();
		}
		else
		{
			m_Camera.Update(
				m_Settings, { m_IsHovered && !ImGuizmo::IsUsing(), GetMouseInView(), { m_Size.x, m_Size.y } },
				ImGui::GetIO().DeltaTime);
			ImGui::GetWindowDrawList()->PushClipRect(m_Origin, { m_Origin.x + m_Size.x, m_Origin.y + m_Size.y }, true);
			if (m_Camera.IsFlat && m_Settings.ShowsGrid)
				DrawFlatGrid();
			DrawColliders();
			DrawSelection();
			DrawSceneIcons();
			DrawGizmo();
			HandleClick();
			ImGui::GetWindowDrawList()->PopClipRect();
			DrawCameraPreview();
		}
		PreviewParticles();
		Render();

		if (m_Document.IsPlaying())
			ImGui::GetWindowDrawList()->AddRect(
				m_Origin, { m_Origin.x + m_Size.x, m_Origin.y + m_Size.y },
				ImGui::GetColorU32(Theme::GetColors().Accent), 0.0f, Theme::Scaled(2.0f));
		ImGui::End();
	}

	// ---- Buttons ------------------------------------------------------------------------------

	void ViewportPanel::DrawTools()
	{
		const float margin = Theme::Scaled(8.0f);
		const ImVec2 corner = { m_Origin.x + margin, m_Origin.y + margin };
		if (m_Document.IsPlaying())
		{
			BeginOverlay("Play tools", corner);
			if (Widgets::IconButton(Icon::Game, "Look through the camera of the game", m_ShowsGameCamera))
				m_ShowsGameCamera = true;
			ImGui::SameLine();
			if (Widgets::IconButton(Icon::Focus, "Look around freely", !m_ShowsGameCamera))
				m_ShowsGameCamera = false;
			EndOverlay();
			if (m_ShowsGameCamera)
				return;
		}
		else
		{
			BeginOverlay("Tools", corner);
			struct ToolButton
			{
					Tool Value;
					const char* Icon;
					const char* Name;
					const char* Shortcut;
			};
			constexpr std::array buttons = {
				ToolButton{ Tool::Select, Icon::Select, "Select", "Q" },
				ToolButton{ Tool::Move, Icon::Move, "Move", "W" },
				ToolButton{ Tool::Rotate, Icon::Rotate, "Rotate", "E" },
				ToolButton{ Tool::Scale, Icon::Scale, "Scale", "R" },
			};
			for (const ToolButton& button : buttons)
			{
				if (Widgets::IconButton(button.Icon, button.Name, m_Tool == button.Value, button.Shortcut))
					m_Tool = button.Value;
				ImGui::SameLine();
			}
			DrawDivider();
			if (Widgets::IconButton(
					m_IsLocal ? Icon::Local : Icon::World,
					m_IsLocal ? "Directions of the entity" : "Directions of the world"))
				m_IsLocal = !m_IsLocal;
			ImGui::SameLine();
			if (Widgets::IconButton(Icon::Magnet, "Move in steps", m_Settings.Snaps, "or hold Ctrl"))
				m_Settings.Snaps = !m_Settings.Snaps;
			if (ImGui::BeginPopupContextItem("Steps"))
			{
				DrawSnapSettings();
				ImGui::EndPopup();
			}
			EndOverlay();
		}
		DrawViewOptions(ImGui::GetItemRectMax().x);
	}

	void ViewportPanel::DrawSnapSettings()
	{
		constexpr ImGuiSliderFlags clamp = ImGuiSliderFlags_AlwaysClamp;
		ImGui::PushItemWidth(Theme::Scaled(110.0f));
		ImGui::DragFloat("Move", &m_Settings.MoveStep, 0.05f, 0.01f, 100.0f, "%.2f m", clamp);
		ImGui::DragFloat("Rotate", &m_Settings.RotateStep, 0.5f, 1.0f, 90.0f, "%.0f°", clamp);
		ImGui::DragFloat("Scale", &m_Settings.ScaleStep, 0.01f, 0.01f, 10.0f, "%.2f", clamp);
		ImGui::PopItemWidth();
	}

	void ViewportPanel::DrawViewOptions(float leftEnd)
	{
		// In the right corner, or below the other buttons if there is no space.
		const float margin = Theme::Scaled(8.0f);
		const float button = ImGui::GetFrameHeight();
		const float width = button * 4.0f + Theme::Scaled(16.0f);
		ImVec2 position = { m_Origin.x + m_Size.x - width - margin, m_Origin.y + margin };
		if (position.x < leftEnd + margin)
			position = { m_Origin.x + margin, m_Origin.y + margin * 2.0f + button + Theme::Scaled(8.0f) };
		BeginOverlay("View options", position);
		if (Widgets::IconButton(Icon::Flat, "Flat view for 2D scenes", m_Camera.IsFlat))
			m_Camera.IsFlat = !m_Camera.IsFlat;
		ImGui::SameLine();
		if (Widgets::IconButton(Icon::Grid, "Show the grid", m_Settings.ShowsGrid))
			m_Settings.ShowsGrid = !m_Settings.ShowsGrid;
		ImGui::SameLine();
		if (Widgets::IconButton(Icon::Physics, "Show all colliders", m_Settings.ShowsColliders))
			m_Settings.ShowsColliders = !m_Settings.ShowsColliders;
		ImGui::SameLine();
		if (Widgets::IconButton(Icon::Focus, "Look at the selection", false, "F"))
			FocusSelection();
		EndOverlay();
	}

	// ---- Clicking and moving ------------------------------------------------------------------

	void ViewportPanel::HandleClick()
	{
		// A click selects when the button goes up, because holding it can also move the camera.
		// ImGuizmo remembers the last arrows even when they are gone.
		const bool isOverGizmo = m_HasGizmo && ImGuizmo::IsOver();
		if (m_IsHovered && !isOverGizmo && !ImGui::GetIO().KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			m_IsClicking = true;
		if (!m_IsClicking || !ImGui::IsMouseReleased(ImGuiMouseButton_Left))
			return;
		m_IsClicking = false;
		const ImGuiIO& io = ImGui::GetIO();
		const bool wasDragged =
			io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] > io.MouseDragThreshold * io.MouseDragThreshold;
		if (wasDragged || m_IsGizmoUsed)
			return;

		Entity hit;
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		for (const SceneIcon& icon : m_Icons)
		{
			if (std::hypot(icon.Position.x - mouse.x, icon.Position.y - mouse.y) < Theme::Scaled(13.0f))
				hit = icon.Entity;
		}
		Scene& scene = m_Document.GetScene();
		const glm::vec2 size = { m_Size.x, m_Size.y };
		const bool findsColliders = m_Settings.ShowsColliders;
		if (!hit && m_Camera.IsFlat)
			hit = FindHit(scene, m_Camera.GetFlatView().ScreenToWorld(GetMouseInView(), size), findsColliders).Entity;
		else if (!hit)
			hit = FindHit(scene, m_Camera.GetRay(GetMouseInView(), size), findsColliders).Entity;

		const Entity entity = GetClickedEntity(hit, m_Document.GetSelected());
		if (ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift)
			m_Document.ToggleSelection(entity);
		else if (entity)
			m_Document.Select(entity);
		else
			m_Document.ClearSelection();
	}

	void ViewportPanel::DrawGizmo()
	{
		const Entity selected = m_Document.GetSelected();
		m_HasGizmo = selected && m_Tool != Tool::Select;
		if (!m_HasGizmo)
		{
			m_IsGizmoUsed = false;
			return;
		}
		// The arrows always have the same size.
		TransformComponent place;
		place.SetMatrix(GetUnscaledPlace(selected));
		place.Scale = glm::vec3(1.0f);
		glm::mat4 gizmo = place.GetMatrix();

		// The arrows only need a normal projection, not the one of the renderer.
		const float aspect = m_Size.x / m_Size.y;
		glm::mat4 view = m_Camera.GetView().GetView();
		glm::mat4 projection = glm::perspective(m_Camera.GetView().FieldOfView, aspect, 0.1f, 1000.0f);
		if (m_Camera.IsFlat)
		{
			const Camera2D& flat = m_Camera.GetFlatView();
			const float height = flat.Height * 0.5f;
			view = glm::translate(glm::mat4(1.0f), glm::vec3(-flat.Position, -500.0f));
			projection = glm::ortho(-height * aspect, height * aspect, -height, height, 0.1f, 1000.0f);
			gizmo[3].z = 0.0f;
		}

		ImGuizmo::SetDrawlist();
		ImGuizmo::SetRect(m_Origin.x, m_Origin.y, m_Size.x, m_Size.y);
		ImGuizmo::SetOrthographic(m_Camera.IsFlat);
		ImGuizmo::SetGizmoSizeClipSpace(0.14f);
		ImGuizmo::Enable(!m_Camera.IsBusy());
		const glm::vec3 steps = glm::vec3(
			m_Tool == Tool::Move	 ? m_Settings.MoveStep
			: m_Tool == Tool::Rotate ? m_Settings.RotateStep
									 : m_Settings.ScaleStep);
		const bool snaps = m_Settings.Snaps != ImGui::GetIO().KeyCtrl; // Ctrl does the opposite.
		const glm::mat4 before = gizmo;
		const bool isDragging = ImGuizmo::IsUsing();
		// The mask hides arrows: flat scenes have only two. While somebody drags, it is the other way
		// round in ImGuizmo. It shows the arrow only with the mask, and the squares only without it.
		if (!isDragging)
			m_IsArrowDragged = IsOverArrow(m_Tool);
		const bool showsArrow = isDragging && m_IsArrowDragged;
		const bool hidesDepth = !isDragging && m_Camera.IsFlat && m_Tool != Tool::Rotate;
		ImGuizmo::SetAxisMask(showsArrow, showsArrow, showsArrow || hidesDepth);
		const bool hasMoved = ImGuizmo::Manipulate(
			glm::value_ptr(view), glm::value_ptr(projection), GetOperation(m_Tool, m_Camera.IsFlat),
			m_IsLocal ? ImGuizmo::LOCAL : ImGuizmo::WORLD, glm::value_ptr(gizmo), nullptr,
			snaps ? glm::value_ptr(steps) : nullptr);
		if (!isDragging && ImGuizmo::IsUsing())
			StartDrag(before);
		else if (isDragging && hasMoved && ContinueDrag(gizmo))
		{
			const char* action = m_Tool == Tool::Move ? "Move " : m_Tool == Tool::Rotate ? "Rotate " : "Scale ";
			m_Document.Change(action + (m_Document.GetSelection().size() == 1 ? selected.GetName() : "entities"));
		}
		// Letting go of an arrow is not a click on what is behind it.
		m_IsGizmoUsed = ImGuizmo::IsUsing() || (m_IsGizmoUsed && !ImGui::IsMouseReleased(ImGuiMouseButton_Left));
	}

	void ViewportPanel::StartDrag(const glm::mat4& gizmo)
	{
		m_DragStart = gizmo;
		m_Dragged.clear();
		for (const Entity entity : m_Document.GetSelectedRoots())
			m_Dragged.push_back(
				{ .Id = entity.GetId(), .Place = GetUnscaledPlace(entity), .Scale = entity.GetTransform().Scale });
	}

	bool ViewportPanel::ContinueDrag(const glm::mat4& gizmo)
	{
		// Always the whole way since the start. The sum of many small steps would not be exact.
		const glm::mat4 change = m_Tool == Tool::Move
									 ? glm::translate(glm::mat4(1.0f), glm::vec3(gizmo[3] - m_DragStart[3]))
									 : gizmo * glm::inverse(m_DragStart);
		// ImGuizmo divides by the distance between the mouse and the middle. If that is zero, wait for
		// the next movement, or the scene would lose the place of these things.
		const std::span numbers(glm::value_ptr(change), 16);
		if (!std::ranges::all_of(numbers, [](float number) { return std::isfinite(number); }))
			return false;
		bool hasChanged = false;
		for (const DraggedEntity& dragged : m_Dragged)
		{
			Entity entity = m_Document.GetScene().FindEntity(dragged.Id);
			if (!entity)
				continue; // The game has destroyed it.
			TransformComponent& transform = entity.GetTransform();
			const TransformComponent old = transform;
			entity.SetWorldTransform(change * dragged.Place);
			const TransformComponent moved = std::exchange(transform, old);

			// Each tool changes only its own values. The others keep every digit.
			if (m_Tool == Tool::Move || m_Dragged.size() > 1)
				transform.Position = moved.Position;
			if (m_Tool == Tool::Rotate)
				transform.Rotation = moved.Rotation;
			if (m_Tool == Tool::Scale)
			{
				for (int i = 0; i < 3; i++)
				{
					const bool isSame = std::abs(moved.Scale[i] - 1.0f) < 1.0e-5f;
					transform.Scale[i] = isSame ? dragged.Scale[i] : dragged.Scale[i] * moved.Scale[i];
				}
			}
			if (m_Camera.IsFlat)
			{
				transform.Position.z = old.Position.z;
				transform.Scale.z = old.Scale.z;
			}
			hasChanged |= transform != old;
		}
		return hasChanged;
	}

	// ---- Dropping -----------------------------------------------------------------------------

	glm::vec3 ViewportPanel::FindFreePlace()
	{
		return FindPlace({ m_Size.x * 0.5f, m_Size.y * 0.5f }).Position;
	}

	void ViewportPanel::PlaceEntity(Entity entity, const glm::vec3& position) const
	{
		entity.GetTransform().Position = position;
		if (m_Camera.IsFlat || !entity.Has<MeshComponent>())
			return;
		const Bounds bounds = GetWorldBounds(entity);
		entity.GetTransform().Position.y += position.y - bounds.Min.y;
	}

	Hit ViewportPanel::FindPlace(const glm::vec2& position)
	{
		// The panel may not have been visible yet.
		const glm::vec2 size = { std::max(m_Size.x, 1.0f), std::max(m_Size.y, 1.0f) };
		Hit result;
		if (m_Camera.IsFlat)
			result = FindHit(m_Document.GetScene(), m_Camera.GetFlatView().ScreenToWorld(position, size));
		else
		{
			const Ray ray = m_Camera.GetRay(position, size);
			result = FindHit(m_Document.GetScene(), ray);
			if (!result.Entity)
			{
				// On the ground, but not at the end of the world
				const float distance = ray.Direction.y < -0.01f ? -ray.Origin.y / ray.Direction.y : -1.0f;
				result.Position =
					ray.Origin + ray.Direction * (distance > 0.0f && distance < 200.0f ? distance : 10.0f);
			}
		}
		if (m_Settings.Snaps)
			result.Position = glm::round(result.Position / m_Settings.MoveStep) * m_Settings.MoveStep;
		return result;
	}

	void ViewportPanel::DropAsset(AssetHandle asset)
	{
		const Hit place = FindPlace(GetMouseInView());
		Scene& scene = m_Document.GetScene();
		const AssetType type = AssetManager::GetType(AssetManager::GetName(asset));
		if (type == AssetType::Material)
		{
			auto* mesh = place.Entity ? Entity(place.Entity).TryGet<MeshComponent>() : nullptr;
			if (!mesh)
			{
				ENGINE_WARN("Drop a material on a mesh to change how it looks.");
				return;
			}
			const Ref<Mesh> shape = AssetManager::Get<Mesh>(mesh->Mesh);
			mesh->Materials.assign(std::max<size_t>(shape ? shape->Materials.size() : 1, 1), asset);
			m_Document.Select(place.Entity);
			m_Document.Commit("Change the material of " + place.Entity.GetName());
			return;
		}
		if (type == AssetType::Environment)
		{
			scene.Settings.SkyPhoto = asset;
			m_Document.Commit("Change the sky");
			return;
		}
		const Entity entity = CreateFromAsset(scene, asset);
		if (!entity)
		{
			ENGINE_WARN("'{}' cannot be a part of a scene.", AssetManager::GetName(asset));
			return;
		}
		PlaceEntity(entity, place.Position);
		m_Document.Select(entity);
		m_Document.Commit("Add " + entity.GetName());
		ImGui::SetWindowFocus();
	}

	// ---- Helpers on top of the picture ----------------------------------------------------------

	void ViewportPanel::DrawFlatGrid()
	{
		// The lines are 1, 10, 100, ... meters apart, so there are never too many.
		const Camera2D& camera = m_Camera.GetFlatView();
		const float pixelsPerMeter = m_Size.y / camera.Height;
		const float step = std::pow(10.0f, std::ceil(std::log10(12.0f / pixelsPerMeter)));
		const glm::vec2 half = { camera.Height * 0.5f * m_Size.x / m_Size.y, camera.Height * 0.5f };
		ImDrawList& list = *ImGui::GetWindowDrawList();
		const ImVec4 text = ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
		const auto getColor = [&](float number)
		{
			const bool isStrong = std::fmod(std::abs(number), 10.0f) < 0.5f;
			return ImGui::GetColorU32({ text.x, text.y, text.z, number == 0.0f ? 0.6f : isStrong ? 0.25f : 0.1f });
		};
		for (float i = std::ceil((camera.Position.x - half.x) / step); i * step < camera.Position.x + half.x; i++)
		{
			const float x = m_Origin.x + (i * step - camera.Position.x + half.x) * pixelsPerMeter;
			list.AddLine({ x, m_Origin.y }, { x, m_Origin.y + m_Size.y }, getColor(i));
		}
		for (float i = std::ceil((camera.Position.y - half.y) / step); i * step < camera.Position.y + half.y; i++)
		{
			const float y = m_Origin.y + (camera.Position.y + half.y - i * step) * pixelsPerMeter;
			list.AddLine({ m_Origin.x, y }, { m_Origin.x + m_Size.x, y }, getColor(i));
		}
	}

	void ViewportPanel::DrawSceneIcons()
	{
		m_Icons.clear();
		if (!m_Settings.ShowsIcons)
			return;
		ImDrawList& list = *ImGui::GetWindowDrawList();
		const float radius = Theme::Scaled(12.0f);
		const auto draw = [&](Entity entity, const char* icon, const glm::vec3& light)
		{
			const std::optional<ImVec2> position = ToScreen(entity.GetWorldTransform()[3]);
			if (!position)
				return;
			const glm::vec3 color = Color::LinearToSrgb(light / std::max({ light.x, light.y, light.z, 0.001f }));
			const bool isSelected = m_Document.IsSelected(entity.GetId());
			list.AddCircleFilled(*position, radius, IM_COL32(20, 21, 24, 190));
			if (isSelected)
				list.AddCircle(
					*position, radius, ImGui::GetColorU32(Theme::GetColors().Accent), 0, Theme::Scaled(2.0f));
			const ImVec2 size = ImGui::CalcTextSize(icon);
			list.AddText(
				{ position->x - size.x * 0.5f, position->y - size.y * 0.5f },
				ImGui::GetColorU32({ color.x, color.y, color.z, 1.0f }), icon);
			m_Icons.push_back({ entity, *position });
		};
		Scene& scene = m_Document.GetScene();
		scene.Each<CameraComponent>([&](Entity entity, CameraComponent&)
									{ draw(entity, Icon::Camera, glm::vec3(0.8f)); });
		scene.Each<SunLightComponent>([&](Entity entity, const SunLightComponent& light)
									  { draw(entity, Icon::Sun, light.Color); });
		scene.Each<PointLightComponent>([&](Entity entity, const PointLightComponent& light)
										{ draw(entity, Icon::PointLight, light.Color); });
		scene.Each<SpotLightComponent>([&](Entity entity, const SpotLightComponent& light)
									   { draw(entity, Icon::SpotLight, light.Color); });
		// Something that is visible needs no icon in front of it.
		scene.Each<SoundSourceComponent>(
			[&](Entity entity, SoundSourceComponent&)
			{
				if (GetLocalBounds(entity).IsEmpty())
					draw(entity, Icon::Audio, glm::vec3(0.8f));
			});
		scene.Each<ParticleEmitterComponent>(
			[&](Entity entity, const ParticleEmitterComponent& emitter)
			{
				if (GetLocalBounds(entity).IsEmpty())
					draw(entity, Icon::Particles, emitter.StartColor);
			});
	}

	void ViewportPanel::DrawSelection()
	{
		const std::vector<UUID>& selection = m_Document.GetSelection();
		for (const UUID id : selection)
		{
			if (const Entity entity = m_Document.GetScene().FindEntity(id))
				DrawSelectionBox(entity, id == selection.back());
		}
		if (const Entity selected = m_Document.GetSelected(); selected && !m_Camera.IsFlat)
			DrawHelpers(selected);
	}

	void ViewportPanel::DrawSelectionBox(Entity entity, bool isMain)
	{
		// The box turns with the entity and contains everything below it.
		const glm::mat4 place = entity.GetWorldTransform();
		Bounds bounds = GetLocalBounds(entity);
		if (glm::determinant(glm::mat3(place)) != 0.0f)
		{
			const glm::mat4 inverse = glm::inverse(place);
			const auto addChildren = [&](const auto& self, Entity parent) -> void
			{
				for (const Entity child : parent.GetChildren())
				{
					const Bounds local = GetLocalBounds(child);
					if (!local.IsEmpty())
						bounds.Add(local.Transform(inverse * child.GetWorldTransform()));
					self(self, child);
				}
			};
			addChildren(addChildren, entity);
		}
		if (bounds.IsEmpty())
			return;

		const glm::vec3 accent = m_Settings.AccentColor * (isMain ? 1.0f : 0.4f);
		if (!m_Camera.IsFlat)
		{
			const glm::mat4 box = glm::scale(
				glm::translate(place, bounds.GetCenter()), glm::max(bounds.GetSize() * 0.5f, glm::vec3(0.001f)));
			m_Renderer.Lines.AddBox(box, accent);
			return;
		}
		std::array<ImVec2, 4> corners;
		const std::array offsets = { bounds.Min, glm::vec3(bounds.Max.x, bounds.Min.y, 0.0f), bounds.Max,
									 glm::vec3(bounds.Min.x, bounds.Max.y, 0.0f) };
		for (size_t i = 0; i < corners.size(); i++)
			corners[i] = ToScreen(glm::vec3(place * glm::vec4(offsets[i], 1.0f))).value_or(ImVec2());
		ImVec4 color = Theme::GetColors().Accent;
		color.w = isMain ? 1.0f : 0.5f;
		ImGui::GetWindowDrawList()->AddPolyline(
			corners.data(), static_cast<int>(corners.size()), ImGui::GetColorU32(color), Theme::Scaled(1.5f),
			ImDrawFlags_Closed);
	}

	void ViewportPanel::DrawHelpers(Entity entity)
	{
		DebugLines& lines = m_Renderer.Lines;
		TransformComponent place;
		place.SetMatrix(entity.GetWorldTransform());
		const glm::vec3 color = glm::vec3(1.0f, 0.75f, 0.2f);
		if (const auto* light = entity.TryGet<PointLightComponent>())
			lines.AddSphere(place.Position, light->Range, color * 0.5f);
		if (const auto* source = entity.TryGet<SoundSourceComponent>(); source && !source->IsEverywhere)
			lines.AddSphere(place.Position, source->Range, color * 0.5f);
		if (entity.Has<SunLightComponent>())
		{
			for (const glm::vec2 offset : { glm::vec2(0.0f), glm::vec2(0.4f, 0.0f), glm::vec2(-0.4f, 0.0f),
											glm::vec2(0.0f, 0.4f), glm::vec2(0.0f, -0.4f) })
			{
				const glm::vec3 start = place.Position + place.GetRight() * offset.x + place.GetUp() * offset.y;
				lines.AddArrow(start, start + place.GetForward() * 1.5f, color);
			}
		}
		// The four edges of what a camera or a lamp sees
		const auto addCone = [&](float distance, float width, float height, bool isRound)
		{
			const glm::vec3 center = place.Position + place.GetForward() * distance;
			std::array<glm::vec3, 4> corners;
			for (int i = 0; i < 4; i++)
			{
				const glm::vec2 side = isRound ? std::array{ glm::vec2(1, 0), glm::vec2(0, 1), glm::vec2(-1, 0),
															 glm::vec2(0, -1) }[static_cast<size_t>(i)]
											   : std::array{ glm::vec2(1, 1), glm::vec2(-1, 1), glm::vec2(-1, -1),
															 glm::vec2(1, -1) }[static_cast<size_t>(i)];
				corners[static_cast<size_t>(i)] =
					center + place.GetRight() * side.x * width + place.GetUp() * side.y * height;
				lines.AddLine(place.Position, corners[static_cast<size_t>(i)], color);
			}
			if (isRound)
				lines.AddCircle(center, place.GetForward(), width, color);
			for (size_t i = 0; i < 4 && !isRound; i++)
				lines.AddLine(corners[i], corners[(i + 1) % 4], color);
		};
		if (const auto* light = entity.TryGet<SpotLightComponent>())
		{
			const float radius = std::tan(std::min(light->OuterAngle, 1.5f)) * light->Range;
			addCone(light->Range, radius, radius, true);
		}
		const auto* camera = entity.TryGet<CameraComponent>();
		if (camera && camera->View == CameraComponent::ViewType::Perspective)
		{
			const float height = std::tan(camera->FieldOfView * 0.5f) * 2.0f;
			addCone(2.0f, height * 16.0f / 9.0f, height, false);
		}
	}

	void ViewportPanel::DrawColliders()
	{
		// In a flat view, these lines are a part of the user interface, not of the picture.
		m_FlatLines.Clear();
		DebugLines& lines = m_Camera.IsFlat ? m_FlatLines : m_Renderer.Lines;
		if (m_Settings.ShowsColliders)
		{
			Scene& scene = m_Document.GetScene();
			scene.Each<ColliderComponent>([&](Entity entity, ColliderComponent&)
										  { m_ColliderLines.Add(lines, entity); });
			scene.Each<Collider2DComponent>(
				[&](Entity entity, Collider2DComponent&)
				{
					if (!entity.Has<ColliderComponent>())
						m_ColliderLines.Add(lines, entity);
				});
		}
		else
		{
			for (const Entity entity : m_Document.GetSelectedRoots())
				m_ColliderLines.AddTree(lines, entity);
		}
		const std::span<const DebugLines::Vertex> vertices = m_FlatLines.GetVertices();
		for (size_t i = 0; i + 1 < vertices.size(); i += 2)
		{
			const std::optional<ImVec2> from = ToScreen(vertices[i].Position);
			const std::optional<ImVec2> to = ToScreen(vertices[i + 1].Position);
			if (from && to)
				ImGui::GetWindowDrawList()->AddLine(*from, *to, vertices[i].Color, Theme::Scaled(1.5f));
		}
	}

	void ViewportPanel::DrawCameraPreview()
	{
		// A small picture of what the selected camera sees
		const Entity entity = m_Document.GetSelected();
		const auto* component = entity ? entity.TryGet<CameraComponent>() : nullptr;
		const float width = std::min(m_Size.x * 0.3f, Theme::Scaled(320.0f));
		if (!component || m_Size.x < Theme::Scaled(400.0f) || m_Size.y < Theme::Scaled(250.0f))
			return;
		const ImVec2 size = { std::floor(width), std::floor(width * 9.0f / 16.0f) };
		CreateTarget(m_PreviewTarget, size, "Camera preview");
		TransformComponent place;
		place.SetMatrix(entity.GetWorldTransform());
		m_PreviewRenderer.Settings = RenderSettings::Low();
		if (component->View == CameraComponent::ViewType::Flat)
		{
			Camera2D camera;
			camera.Position = place.Position;
			camera.Height = component->Height;
			camera.Rotation = std::atan2(place.GetRight().y, place.GetRight().x);
			m_PreviewRenderer.Render(m_Document.GetScene(), camera, component->BackgroundColor, m_PreviewTarget.get());
		}
		else
		{
			Camera camera;
			camera.Position = place.Position;
			camera.Rotation = place.Rotation;
			camera.FieldOfView = component->FieldOfView;
			camera.NearPlane = component->NearPlane;
			m_PreviewRenderer.Render(m_Document.GetScene(), camera, m_PreviewTarget.get());
		}
		const float margin = Theme::Scaled(10.0f);
		const ImVec2 min = { m_Origin.x + m_Size.x - size.x - margin, m_Origin.y + m_Size.y - size.y - margin };
		const ImVec2 max = { min.x + size.x, min.y + size.y };
		ImDrawList& list = *ImGui::GetWindowDrawList();
		list.AddImageRounded(
			static_cast<ImTextureID>(m_PreviewTarget->GetColor()->GetNativeHandle()), min, max, { 0.0f, 0.0f },
			{ 1.0f, 1.0f }, IM_COL32_WHITE, Theme::Scaled(4.0f));
		list.AddRect(min, max, ImGui::GetColorU32(ImGuiCol_Border), Theme::Scaled(4.0f), Theme::Scaled(1.0f));
	}

	void ViewportPanel::PreviewParticles()
	{
		if (m_Document.IsPlaying())
			return;
		Scene& scene = m_Document.GetScene();
		std::vector<UUID> played;
		bool areFinished = true;
		const auto play = [&](const auto& self, Entity entity) -> void
		{
			auto* emitter = entity.TryGet<ParticleEmitterComponent>();
			if (emitter && std::ranges::find(played, entity.GetId()) == played.end())
			{
				UpdateParticles(entity, ImGui::GetIO().DeltaTime, m_Camera.IsFlat);
				areFinished = areFinished && emitter->IsFinished();
				played.push_back(entity.GetId());
			}
			for (const Entity child : entity.GetChildren())
				self(self, child);
		};
		for (const UUID id : m_Document.GetSelection())
		{
			if (const Entity entity = scene.FindEntity(id))
				play(play, entity);
		}

		// Those that are not selected any more disappear, and what happens only once starts again.
		const auto clear = [&](UUID id)
		{
			const Entity entity = scene.FindEntity(id);
			if (auto* emitter = entity ? entity.TryGet<ParticleEmitterComponent>() : nullptr)
				emitter->Cloud = {};
		};
		for (const UUID id : m_PreviewedParticles)
		{
			if (std::ranges::find(played, id) == played.end())
				clear(id);
		}
		if (areFinished)
			std::ranges::for_each(played, clear);
		m_PreviewedParticles = std::move(played);
	}

	void ViewportPanel::Render()
	{
		Scene& scene = m_Document.GetScene();
		m_Renderer.Settings = m_Settings.GetRenderSettings();
		if (ShowsGame())
		{
			m_Renderer.DrawMore = nullptr;
			if (!m_Renderer.Render(scene, m_Target.get()))
			{
				CommandList& commands = Device::Get().GetCommandList();
				commands.BeginRenderPass({ .Name = "No camera", .Target = m_Target.get() });
				commands.EndRenderPass();
				const char* text = "This scene has no active camera.";
				const ImVec2 size = ImGui::CalcTextSize(text);
				ImGui::GetWindowDrawList()->AddText(
					{ m_Origin.x + (m_Size.x - size.x) * 0.5f, m_Origin.y + (m_Size.y - size.y) * 0.5f },
					IM_COL32(220, 220, 220, 255), text);
			}
			return;
		}
		if (m_Camera.IsFlat)
		{
			const Entity camera = scene.FindActiveCamera();
			const glm::vec4 background =
				camera ? camera.Get<CameraComponent>().BackgroundColor : CameraComponent().BackgroundColor;
			m_Renderer.Render(scene, m_Camera.GetFlatView(), background, m_Target.get());
			return;
		}
		m_Renderer.DrawMore = nullptr;
		if (m_Settings.ShowsGrid)
		{
			// The lines through the origin have the colors of the arrows.
			constexpr float end = 1000.0f;
			constexpr float height = 0.004f;
			m_Renderer.Lines.AddLine({ -end, height, 0.0f }, { end, height, 0.0f }, { 0.6f, 0.05f, 0.05f });
			m_Renderer.Lines.AddLine({ 0.0f, height, -end }, { 0.0f, height, end }, { 0.05f, 0.15f, 0.7f });
			m_Renderer.DrawMore = [this](Renderer3D& renderer)
			{
				// The grid follows the camera in steps of 10 meters, so it never ends. It is a little
				// above the ground, or both would flicker.
				const glm::vec3 position = glm::round(m_Camera.GetView().Position / 10.0f) * 10.0f;
				renderer.DrawMesh(
					m_GridMesh, glm::translate(glm::mat4(1.0f), glm::vec3(position.x, 0.003f, position.z)),
					{ .Material = m_GridMaterial, .CastsShadow = false });
			};
		}
		m_Renderer.Render(scene, m_Camera.GetView(), m_Target.get());
	}

}
