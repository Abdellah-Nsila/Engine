// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Document.h"
#include "EditorActions.h"

#include <Engine.h>

#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

struct ImGuiMultiSelectIO;

namespace Editor
{

	// All entities of the scene. Only the visible rows are drawn, so many entities are no problem.
	class SceneTreePanel
	{
		public:
			static constexpr const char* Name = "Scene";

			SceneTreePanel(Document& document, EditorActions& actions);

			void Draw(bool& isOpen);
			// Shows a text field in the row of the selected entity.
			void StartRenaming();
			[[nodiscard]] bool HasFocus() const { return m_HasFocus; }

		private:
			struct Row
			{
					Engine::Entity Entity;
					int Depth;
					bool HasChildren;
					bool IsOpen;
			};

			void DrawToolbar();
			void DrawRows();
			void DrawRow(size_t index);
			void DrawRenameField(const Row& row);
			void DrawContextMenu(const Row& row);
			void DrawTemplates(Engine::Entity parent);
			void FindRows();
			void AddRows(Engine::Entity entity, int depth);
			// Opens everything above the selected entity and scrolls to it.
			void ShowSelected();
			void ApplySelection(const ImGuiMultiSelectIO& changes);

			Document& m_Document;
			EditorActions& m_Actions;
			std::string m_Search;
			std::vector<Row> m_Rows;
			std::unordered_set<Engine::UUID> m_OpenEntities;
			Engine::UUID m_LastSelected = Engine::UUID::Null();
			bool m_HasFocus = false;
			bool m_IsScrolling = false;

			Engine::UUID m_Renamed = Engine::UUID::Null();
			std::string m_NewName;
			bool m_StartsRenaming = false;

			// Changes to the scene wait until all rows are drawn.
			std::function<void()> m_Action;
	};

}
