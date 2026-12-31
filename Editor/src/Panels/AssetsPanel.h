// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Document.h"
#include "EditorActions.h"
#include "Thumbnails.h"

#include <Engine.h>

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace Editor
{

	// The files in the asset folder. People drag them into the scene or into a field.
	class AssetsPanel
	{
		public:
			static constexpr const char* Name = "Assets";

			AssetsPanel(Document& document, EditorActions& actions, Thumbnails& thumbnails);

			void Draw(bool& isOpen);
			// Copies files from somewhere else into the folder that is visible.
			void Import(const std::vector<std::string>& paths);
			void ShowFolder(const std::filesystem::path& folder);
			// Relative to the asset folder, which has an empty name itself
			[[nodiscard]] const std::string& GetFolder() const { return m_Folder; }
			[[nodiscard]] bool HasFocus() const { return m_HasFocus; }
			// Asks first.
			void DeleteSelected();

		private:
			struct Entry
			{
					std::string AssetName;
					Engine::AssetType Type;
					bool IsFolder;
					int64_t Version; // The time when it was written
			};

			enum class NewFile : uint8_t
			{
				Folder,
				Material
			};

			void ReadFolder();
			void DrawToolbar();
			void DrawPath(float width);
			void DrawTiles();
			void DrawTile(const Entry& entry, float width);
			void DrawContextMenu(const Entry& entry);
			void DrawNewMenu();
			void DrawNewDialog();
			void DrawDeleteDialog();
			void Open(const Entry& entry);
			void Create(NewFile type, const std::string& name);
			void MoveToTrash(const std::string& assetName);

			Document& m_Document;
			EditorActions& m_Actions;
			Thumbnails& m_Thumbnails;

			std::string m_Folder;
			std::string m_Search;
			std::vector<Entry> m_Entries;
			Engine::Timer m_LastRead;
			bool m_NeedsReading = true;
			bool m_HasFocus = false;

			NewFile m_NewFile = NewFile::Folder;
			std::string m_NewName;
			bool m_OpensNewDialog = false;
			std::string m_Deleted;
			bool m_OpensDeleteDialog = false;
			// Changes wait until all files are drawn.
			std::function<void()> m_Action;
	};

}
