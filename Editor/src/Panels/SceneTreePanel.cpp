// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Panels/SceneTreePanel.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <utility>

using namespace Engine;

namespace Editor
{

	SceneTreePanel::SceneTreePanel(Document& document, EditorActions& actions)
		: m_Document(document), m_Actions(actions)
	{
	}

	void SceneTreePanel::StartRenaming()
	{
		const Entity entity = m_Document.GetSelected();
		if (!entity)
			return;
		m_Renamed = entity.GetId();
		m_NewName = entity.GetName();
		m_StartsRenaming = true;
		ShowSelected();
	}

	void SceneTreePanel::Draw(bool& isOpen)
	{
		m_HasFocus = false;
		if (ImGui::Begin(Name, &isOpen, ImGuiWindowFlags_NoFocusOnAppearing))
		{
			m_HasFocus = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
			DrawToolbar();
			DrawRows();
		}
		ImGui::End();
		if (m_Action)
			std::exchange(m_Action, nullptr)();
	}

	void SceneTreePanel::DrawToolbar()
	{
		Widgets::SearchField("Search", m_Search, ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		if (Widgets::IconButton(Icon::Add, "Add an entity"))
			ImGui::OpenPopup("Templates");
		if (ImGui::BeginPopup("Templates"))
		{
			DrawTemplates({});
			ImGui::EndPopup();
		}
	}

	void SceneTreePanel::DrawTemplates(Entity parent)
	{
		const bool isFlat = m_Actions.IsFlatView();
		for (const EntityTemplate& entityTemplate : GetEntityTemplates())
		{
			if (isFlat ? !entityTemplate.IsVisibleIn2D : !entityTemplate.IsVisibleIn3D)
				continue;
			if (entityTemplate.StartsGroup)
				ImGui::Separator();
			if (ImGui::MenuItem(std::format("{}  {}", entityTemplate.Icon, entityTemplate.Name).c_str()))
				m_Action = [this, &entityTemplate, parent] { m_Actions.AddEntity(entityTemplate, parent); };
		}
	}

	// ---- Rows ---------------------------------------------------------------------------------

	void SceneTreePanel::FindRows()
	{
		m_Rows.clear();
		Scene& scene = m_Document.GetScene();
		for (const Entity entity : scene.GetRootEntities())
			AddRows(entity, 0);
	}

	void SceneTreePanel::AddRows(Entity entity, int depth)
	{
		// A search shows its results as a simple list.
		const bool isSearching = !m_Search.empty();
		const bool hasChildren = !entity.GetChildren().IsEmpty();
		const bool isOpen = hasChildren && !isSearching && m_OpenEntities.contains(entity.GetId());
		if (!isSearching || Widgets::MatchesSearch(entity.GetName(), m_Search))
			m_Rows.push_back({ entity, isSearching ? 0 : depth, hasChildren && !isSearching, isOpen });
		if (!isOpen && !isSearching)
			return;
		for (const Entity child : entity.GetChildren())
			AddRows(child, depth + 1);
	}

	void SceneTreePanel::ShowSelected()
	{
		const Entity selected = m_Document.GetSelected();
		if (!selected)
			return;
		for (Entity parent = selected.GetParent(); parent; parent = parent.GetParent())
			m_OpenEntities.insert(parent.GetId());
		m_IsScrolling = true;
	}

	void SceneTreePanel::DrawRows()
	{
		const UUID selected = m_Document.GetSelection().empty() ? UUID::Null() : m_Document.GetSelection().back();
		if (selected != m_LastSelected)
			ShowSelected(); // Somebody clicked on it in the viewport.
		m_LastSelected = selected;
		FindRows();

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::BeginChild("Rows");
		ImGui::PopStyleVar();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
		const float rowHeight = ImGui::GetFrameHeight();
		if (std::exchange(m_IsScrolling, false))
		{
			const auto row = std::ranges::find(m_Rows, m_Document.GetSelected(), &Row::Entity);
			const float top = static_cast<float>(row - m_Rows.begin()) * rowHeight;
			const float height = ImGui::GetWindowHeight();
			if (row != m_Rows.end() && (top < ImGui::GetScrollY() || top + rowHeight > ImGui::GetScrollY() + height))
				ImGui::SetScrollY(top - height * 0.4f);
		}

		const int rowCount = static_cast<int>(m_Rows.size());
		constexpr ImGuiMultiSelectFlags flags =
			ImGuiMultiSelectFlags_ClearOnEscape | ImGuiMultiSelectFlags_ClearOnClickVoid;
		ImGuiMultiSelectIO* changes =
			ImGui::BeginMultiSelect(flags, static_cast<int>(m_Document.GetSelection().size()), rowCount);
		ApplySelection(*changes);
		ImGuiListClipper clipper;
		clipper.Begin(rowCount, rowHeight);
		if (changes->RangeSrcItem >= 0 && changes->RangeSrcItem < rowCount)
			clipper.IncludeItemByIndex(static_cast<int>(changes->RangeSrcItem));
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
				DrawRow(static_cast<size_t>(i));
		}
		changes = ImGui::EndMultiSelect();
		ApplySelection(*changes);
		m_LastSelected = m_Document.GetSelection().empty() ? UUID::Null() : m_Document.GetSelection().back();

		// The empty space below the rows is the top of the tree.
		const ImVec2 space = ImGui::GetContentRegionAvail();
		ImGui::Dummy({ std::max(space.x, 1.0f), std::max(space.y, rowHeight) });
		if (Widgets::AcceptEntities())
			m_Action = [this] { m_Document.MoveSelectionTo({}); };
		if (const AssetHandle asset = Widgets::AcceptAsset(AssetType::None); asset.IsValid())
			m_Action = [this, asset] { m_Actions.AddAsset(asset, {}); };
		if (ImGui::BeginPopupContextWindow(
				"Empty space", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
		{
			DrawTemplates({});
			ImGui::Separator();
			if (ImGui::MenuItem("Paste", "Ctrl+V", false, m_Document.CanPaste()))
				m_Action = [this] { m_Document.Paste(); };
			ImGui::EndPopup();
		}
		ImGui::PopStyleVar();
		if (m_Rows.empty())
		{
			ImGui::SetCursorPos({ 0.0f, 0.0f });
			Widgets::EmptyHint(
				Icon::Tree, m_Search.empty() ? "This scene is empty. Press + to add something." : "Nothing found");
		}
		ImGui::EndChild();
	}

	void SceneTreePanel::ApplySelection(const ImGuiMultiSelectIO& changes)
	{
		for (const ImGuiSelectionRequest& request : changes.Requests)
		{
			if (request.Type == ImGuiSelectionRequestType_SetAll)
			{
				m_Document.ClearSelection();
				for (size_t i = 0; i < m_Rows.size() && request.Selected; i++)
					m_Document.AddToSelection(m_Rows[i].Entity);
			}
			if (request.Type != ImGuiSelectionRequestType_SetRange)
				continue;
			// The last one becomes the main one, so follow the direction in which people selected.
			const auto first = static_cast<int>(request.RangeFirstItem);
			const auto last = static_cast<int>(request.RangeLastItem);
			const bool isForward = request.RangeDirection >= 0;
			for (int i = isForward ? first : last; isForward ? i <= last : i >= first; i += isForward ? 1 : -1)
			{
				const Entity entity = m_Rows[static_cast<size_t>(i)].Entity;
				if (request.Selected)
					m_Document.AddToSelection(entity);
				else
					m_Document.RemoveFromSelection(entity.GetId());
			}
		}
	}

	void SceneTreePanel::DrawRow(size_t index)
	{
		const Row& row = m_Rows[index];
		const UUID id = row.Entity.GetId();
		const float indent = ImGui::GetStyle().IndentSpacing * static_cast<float>(row.Depth);
		if (indent > 0.0f)
			ImGui::Indent(indent);
		if (id == m_Renamed)
			DrawRenameField(row);
		else
		{
			ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_OpenOnArrow |
									   ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_FramePadding;
			if (!row.HasChildren)
				flags |= ImGuiTreeNodeFlags_Leaf;
			if (m_Document.IsSelected(id))
				flags |= ImGuiTreeNodeFlags_Selected;
			ImGui::SetNextItemOpen(row.IsOpen);
			ImGui::SetNextItemSelectionUserData(static_cast<ImGuiSelectionUserData>(index));
			const std::string label =
				std::format("{}  {}###{}", Widgets::GetIcon(row.Entity), row.Entity.GetName(), id.GetValue());
			const bool isOpen = ImGui::TreeNodeEx(label.c_str(), flags);
			if (row.HasChildren && isOpen != row.IsOpen)
			{
				if (isOpen)
					m_OpenEntities.insert(id);
				else
					m_OpenEntities.erase(id);
			}
			if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
				!ImGui::IsItemToggledOpen())
				m_Actions.FocusSelection();
			Widgets::DragEntities(row.Entity.GetName());
			if (Widgets::AcceptEntities())
				m_Action = [this, parent = row.Entity]
				{
					m_Document.MoveSelectionTo(parent);
					m_OpenEntities.insert(parent.GetId());
				};
			if (const AssetHandle asset = Widgets::AcceptAsset(AssetType::None); asset.IsValid())
				m_Action = [this, asset, parent = row.Entity] { m_Actions.AddAsset(asset, parent); };
			DrawContextMenu(row);
		}
		if (indent > 0.0f)
			ImGui::Unindent(indent);
	}

	void SceneTreePanel::DrawRenameField(const Row& row)
	{
		if (std::exchange(m_StartsRenaming, false))
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputText("##New name", &m_NewName, ImGuiInputTextFlags_AutoSelectAll);
		// Enter, Escape and a click somewhere else end it. Escape restores the old name first.
		if (!ImGui::IsItemDeactivated())
			return;
		m_Renamed = UUID::Null();
		if (m_NewName.empty() || m_NewName == row.Entity.GetName())
			return;
		m_Action = [this, entity = row.Entity, name = m_NewName]() mutable
		{
			entity.SetName(name);
			m_Document.Commit("Rename " + name);
		};
	}

	void SceneTreePanel::DrawContextMenu(const Row& row)
	{
		if (!ImGui::BeginPopupContextItem())
			return;
		if (ImGui::BeginMenu("Add below"))
		{
			DrawTemplates(row.Entity);
			ImGui::EndMenu();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Rename", "F2"))
			m_Action = [this] { StartRenaming(); };
		if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
			m_Action = [this] { m_Document.DuplicateSelection(); };
		if (ImGui::MenuItem("Copy", "Ctrl+C"))
			m_Action = [this] { m_Document.CopySelection(); };
		if (ImGui::MenuItem("Paste", "Ctrl+V", false, m_Document.CanPaste()))
			m_Action = [this] { m_Document.Paste(); };
		if (row.Entity.GetParent() && ImGui::MenuItem("Move to the top"))
			m_Action = [this] { m_Document.MoveSelectionTo({}); };
		ImGui::Separator();
		if (ImGui::MenuItem("Delete", "Del"))
			m_Action = [this] { m_Document.DeleteSelection(); };
		ImGui::EndPopup();
	}

}
