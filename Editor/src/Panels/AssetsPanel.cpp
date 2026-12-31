// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Panels/AssetsPanel.h"
#include "EditorSettings.h"
#include "EntityTemplates.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <cctype>
#include <system_error>
#include <utility>

using namespace Engine;

namespace Editor
{

	namespace
	{

		constexpr float SecondsBetweenReads = 1.0f;
		constexpr const char* NewDialog = "New file";
		constexpr const char* DeleteDialog = "Delete a file?";

		// These two folders belong to the engine and the editor. Nobody should change them by accident.
		bool IsInternal(const std::string& assetName)
		{
			return assetName == "engine" || assetName == "editor";
		}

		// "Car.glb" becomes "Car 2.glb" if there is one already.
		std::filesystem::path FindFreeName(const std::filesystem::path& path)
		{
			std::error_code error;
			std::filesystem::path result = path;
			for (int i = 2; std::filesystem::exists(result, error); i++)
				result =
					path.parent_path() / std::format("{} {}{}", path.stem().string(), i, path.extension().string());
			return result;
		}

	}

	AssetsPanel::AssetsPanel(Document& document, EditorActions& actions, Thumbnails& thumbnails)
		: m_Document(document), m_Actions(actions), m_Thumbnails(thumbnails)
	{
	}

	void AssetsPanel::ShowFolder(const std::filesystem::path& folder)
	{
		m_Folder = folder.generic_string();
		m_Search.clear();
		m_NeedsReading = true;
	}

	void AssetsPanel::ReadFolder()
	{
		m_NeedsReading = false;
		m_LastRead.Reset();
		m_Entries.clear();
		std::error_code error;
		// Somebody may have deleted the folder in another program.
		while (!m_Folder.empty() && !std::filesystem::is_directory(FileSystem::GetAssetPath(m_Folder), error))
			m_Folder = std::filesystem::path(m_Folder).parent_path().generic_string();

		const auto add = [&](const std::filesystem::directory_entry& file)
		{
			Entry entry;
			entry.AssetName = file.path().lexically_relative(FileSystem::GetAssetDirectory()).generic_string();
			entry.IsFolder = file.is_directory(error);
			entry.Type = entry.IsFolder ? AssetType::None : AssetManager::GetType(entry.AssetName);
			entry.Version = file.last_write_time(error).time_since_epoch().count();
			const std::string fileName = file.path().filename().string();
			const bool isKnown = entry.IsFolder || entry.Type != AssetType::None;
			if (isKnown && !fileName.starts_with('.') && !IsInternal(entry.AssetName) &&
				Widgets::MatchesSearch(fileName, m_Search))
				m_Entries.push_back(std::move(entry));
		};
		const std::filesystem::path folder = FileSystem::GetAssetPath(m_Folder);
		if (m_Search.empty())
		{
			for (auto file = std::filesystem::directory_iterator(folder, error);
				 !error && file != std::filesystem::directory_iterator(); file.increment(error))
				add(*file);
		}
		else
		{
			using Iterator = std::filesystem::recursive_directory_iterator;
			for (auto file = Iterator(folder, error); !error && file != Iterator(); file.increment(error))
			{
				if (IsInternal(file->path().lexically_relative(FileSystem::GetAssetDirectory()).generic_string()))
					file.disable_recursion_pending();
				else
					add(*file);
			}
		}

		// Folders first, then by name. Capital letters do not matter.
		std::ranges::sort(
			m_Entries,
			[](const Entry& a, const Entry& b)
			{
				if (a.IsFolder != b.IsFolder)
					return a.IsFolder;
				return std::ranges::lexicographical_compare(
					a.AssetName, b.AssetName, {}, [](unsigned char c) { return std::tolower(c); },
					[](unsigned char c) { return std::tolower(c); });
			});
	}

	// ---- The panel ----------------------------------------------------------------------------

	void AssetsPanel::Draw(bool& isOpen)
	{
		m_HasFocus = false;
		if (ImGui::Begin(Name, &isOpen, ImGuiWindowFlags_NoFocusOnAppearing))
		{
			m_HasFocus = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
			// Files can appear at any time, for example from Blender.
			if (m_NeedsReading || m_LastRead.GetSeconds() > SecondsBetweenReads)
				ReadFolder();
			DrawToolbar();
			DrawTiles();
		}
		ImGui::End();
		DrawNewDialog();
		DrawDeleteDialog();
		if (m_Action)
			std::exchange(m_Action, nullptr)();
	}

	void AssetsPanel::DrawToolbar()
	{
		if (Widgets::IconButton(Icon::Add, "New file"))
			ImGui::OpenPopup("New");
		if (ImGui::BeginPopup("New"))
		{
			DrawNewMenu();
			ImGui::EndPopup();
		}
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		const float space = ImGui::GetContentRegionAvail().x;
		const float searchWidth = std::clamp(space * 0.35f, Theme::Scaled(90.0f), Theme::Scaled(240.0f));
		const float start = ImGui::GetCursorPosX();
		DrawPath(space - searchWidth - ImGui::GetStyle().ItemSpacing.x);
		ImGui::SameLine(start + space - searchWidth);
		if (Widgets::SearchField("Search", m_Search))
			m_NeedsReading = true;
	}

	void AssetsPanel::DrawPath(float width)
	{
		// "Assets > cars > wheels". If there is not enough space, the first folders are left out.
		struct Part
		{
				std::string Name;
				std::string Folder;
		};
		std::vector<Part> parts = { { "Assets", "" } };
		for (const std::filesystem::path& part : std::filesystem::path(m_Folder))
			parts.push_back({ part.string(), (std::filesystem::path(parts.back().Folder) / part).generic_string() });
		const float padding = ImGui::GetStyle().FramePadding.x;
		const float arrowWidth = ImGui::CalcTextSize(Icon::ChevronRight).x;
		const auto getWidth = [&](const Part& part)
		{ return ImGui::CalcTextSize(part.Name.c_str()).x + padding * 2.0f + arrowWidth; };
		size_t first = parts.size() - 1;
		for (float used = getWidth(parts[first]); first > 0; first--)
		{
			used += getWidth(parts[first - 1]);
			if (used > width)
				break;
		}

		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4());
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, ImGui::GetStyle().ItemSpacing.y));
		for (size_t i = first; i < parts.size(); i++)
		{
			if (i > first)
			{
				ImGui::SameLine();
				ImGui::AlignTextToFramePadding();
				Widgets::TextDim(Icon::ChevronRight);
				ImGui::SameLine();
			}
			ImGui::PushID(static_cast<int>(i));
			if (ImGui::Button(parts[i].Name.c_str()))
				m_Action = [this, folder = parts[i].Folder] { ShowFolder(folder); };
			ImGui::PopID();
		}
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}

	void AssetsPanel::DrawTiles()
	{
		ImGui::BeginChild("Files");
		const float spacing = Theme::Scaled(4.0f);
		const float space = ImGui::GetContentRegionAvail().x;
		const auto columns = static_cast<size_t>(std::max((space + spacing) / (Theme::Scaled(92.0f) + spacing), 1.0f));
		const float width =
			std::floor((space - spacing * static_cast<float>(columns - 1)) / static_cast<float>(columns));
		const float height = Theme::Scaled(64.0f + 14.0f) + ImGui::GetTextLineHeight();

		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(spacing, spacing));
		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>((m_Entries.size() + columns - 1) / columns), height + spacing);
		while (clipper.Step())
		{
			for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++)
			{
				const size_t first = static_cast<size_t>(row) * columns;
				for (size_t i = first; i < std::min(first + columns, m_Entries.size()); i++)
				{
					if (i > first)
						ImGui::SameLine();
					DrawTile(m_Entries[i], width);
				}
			}
		}
		ImGui::PopStyleVar();

		if (m_Entries.empty())
			Widgets::EmptyHint(
				Icon::FolderOpen, m_Search.empty()
									  ? "This folder is empty. Drag files from your computer into this window."
									  : "Nothing found");
		if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			m_Document.SelectAsset({});
		if (ImGui::BeginPopupContextWindow(
				"Empty space", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
		{
			DrawNewMenu();
			ImGui::Separator();
			if (ImGui::MenuItem("Show in the file manager"))
				ImGui::GetPlatformIO().Platform_OpenInShellFn(
					ImGui::GetCurrentContext(), FileSystem::GetAssetPath(m_Folder).c_str());
			ImGui::EndPopup();
		}
		ImGui::EndChild();
	}

	void AssetsPanel::DrawTile(const Entry& entry, float width)
	{
		const std::string name = Widgets::GetShortName(entry.AssetName);
		const float height = Theme::Scaled(64.0f + 10.0f) + ImGui::GetTextLineHeight();
		const AssetHandle handle = AssetManager::GetHandle(entry.AssetName);
		const bool isSelected = !entry.IsFolder && m_Document.GetSelectedAsset() == handle;
		const ImVec2 start = ImGui::GetCursorScreenPos();
		ImGui::PushID(entry.AssetName.c_str());
		if (ImGui::Selectable(
				("##" + name).c_str(), isSelected, ImGuiSelectableFlags_AllowDoubleClick, { width, height }))
		{
			if (!entry.IsFolder)
				m_Document.SelectAsset(handle);
			if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || ImGui::IsKeyPressed(ImGuiKey_Enter, false))
				Open(entry);
		}
		if (!entry.IsFolder)
			Widgets::DragAsset(entry.AssetName);
		DrawContextMenu(entry);

		// The picture, or a large icon
		ImDrawList& list = *ImGui::GetWindowDrawList();
		const float size = Theme::Scaled(64.0f);
		const ImVec2 center = { start.x + width * 0.5f, start.y + Theme::Scaled(4.0f) + size * 0.5f };
		const Ref<Texture> picture = entry.IsFolder ? nullptr : m_Thumbnails.Get(entry.AssetName, entry.Version);
		if (picture)
		{
			const auto pixels =
				ImVec2(static_cast<float>(picture->GetWidth()), static_cast<float>(picture->GetHeight()));
			const float scale = size * 0.5f / std::max(pixels.x, pixels.y);
			list.AddImageRounded(
				static_cast<ImTextureID>(picture->GetNativeHandle()),
				{ center.x - pixels.x * scale, center.y - pixels.y * scale },
				{ center.x + pixels.x * scale, center.y + pixels.y * scale }, { 0.0f, 0.0f }, { 1.0f, 1.0f },
				IM_COL32_WHITE, Theme::Scaled(4.0f));
		}
		else
		{
			const char* icon = entry.IsFolder ? Icon::Folder : Widgets::GetIcon(entry.Type);
			ImGui::PushFont(nullptr, FontSize::Icon);
			const ImVec2 iconSize = ImGui::CalcTextSize(icon);
			list.AddText(
				{ center.x - iconSize.x * 0.5f, center.y - iconSize.y * 0.5f },
				ImGui::GetColorU32(entry.IsFolder ? ImGuiCol_CheckboxSelectedBg : ImGuiCol_TextDisabled), icon);
			ImGui::PopFont();
		}

		// The name in the middle, or its beginning if it is too long
		const ImVec2 textSize = ImGui::CalcTextSize(name.c_str());
		const float padding = Theme::Scaled(4.0f);
		const float left = start.x + std::max((width - textSize.x) * 0.5f, padding);
		const float top = start.y + size + Theme::Scaled(7.0f);
		Widgets::DrawShortText(list, { left, top }, start.x + width - padding, name);
		if (textSize.x > width - padding * 2.0f || !m_Search.empty())
			ImGui::SetItemTooltip("%s", entry.AssetName.c_str());
		ImGui::PopID();
	}

	void AssetsPanel::DrawContextMenu(const Entry& entry)
	{
		if (!ImGui::BeginPopupContextItem())
			return;
		const AssetHandle handle = AssetManager::GetHandle(entry.AssetName);
		const bool isLevel = entry.AssetName.ends_with(SceneSerializer::FileExtension);
		if ((entry.IsFolder || isLevel) && ImGui::MenuItem("Open"))
			Open(entry);
		if (entry.Type == AssetType::Sound && ImGui::MenuItem(m_Actions.IsSoundPlaying(handle) ? "Stop" : "Play"))
			Open(entry);
		if (CanBePlaced(entry.Type) && ImGui::MenuItem("Add to the scene"))
			m_Action = [this, handle] { m_Actions.AddAsset(handle, {}); };
		if (ImGui::MenuItem("Copy the name"))
			ImGui::SetClipboardText(entry.AssetName.c_str());
		if (ImGui::MenuItem("Show in the file manager"))
		{
			const std::filesystem::path path = FileSystem::GetAssetPath(entry.AssetName);
			ImGui::GetPlatformIO().Platform_OpenInShellFn(
				ImGui::GetCurrentContext(), (entry.IsFolder ? path : path.parent_path()).c_str());
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Delete", "Del"))
		{
			m_Deleted = entry.AssetName;
			m_OpensDeleteDialog = true;
		}
		ImGui::EndPopup();
	}

	void AssetsPanel::Open(const Entry& entry)
	{
		if (entry.IsFolder)
			m_Action = [this, folder = entry.AssetName] { ShowFolder(folder); };
		else if (entry.AssetName.ends_with(SceneSerializer::FileExtension))
			m_Action = [this, name = entry.AssetName] { m_Actions.OpenScene(name); };
		else if (entry.Type == AssetType::Scene || entry.Type == AssetType::Texture)
			m_Action = [this, handle = AssetManager::GetHandle(entry.AssetName)] { m_Actions.AddAsset(handle, {}); };
		else if (entry.Type == AssetType::Sound)
			m_Actions.ToggleSound(AssetManager::GetHandle(entry.AssetName));
	}

	// ---- New files ----------------------------------------------------------------------------

	void AssetsPanel::DrawNewMenu()
	{
		const auto add = [&](const char* icon, const char* name, NewFile type)
		{
			if (!ImGui::MenuItem(std::format("{}  {}", icon, name).c_str()))
				return;
			m_NewFile = type;
			m_NewName = std::format("New {}", type == NewFile::Folder ? "folder" : "material");
			m_OpensNewDialog = true;
		};
		add(Icon::Folder, "Folder", NewFile::Folder);
		add(Icon::Material, "Material", NewFile::Material);
	}

	void AssetsPanel::DrawNewDialog()
	{
		if (std::exchange(m_OpensNewDialog, false))
			ImGui::OpenPopup(NewDialog);
		if (!Widgets::BeginDialog(NewDialog))
			return;
		Widgets::NameField("##File name", m_NewName);
		const std::string fileName =
			m_NewName + (m_NewFile == NewFile::Material ? std::string(MaterialFile::Extension) : std::string());
		std::error_code error;
		const bool exists = std::filesystem::exists(FileSystem::GetAssetPath(m_Folder) / fileName, error);
		const bool isGood = Widgets::IsGoodFileName(m_NewName) && !exists;
		Widgets::TextDim(
			exists	 ? "There is already a file with this name."
			: isGood ? "The name can have letters, numbers and spaces."
					 : "This name does not work. Use letters, numbers and spaces.");
		if (Widgets::EndDialog("Create", isGood) == Widgets::DialogResult::Yes)
			Create(m_NewFile, m_NewName);
	}

	void AssetsPanel::Create(NewFile type, const std::string& name)
	{
		const std::filesystem::path path = FileSystem::GetAssetPath(m_Folder) / name;
		m_NeedsReading = true;
		if (type == NewFile::Folder)
		{
			std::error_code error;
			if (!std::filesystem::create_directories(path, error))
				ENGINE_ERROR("The folder '{}' could not be created.", path.string());
			return;
		}
		const std::string assetName =
			(std::filesystem::path(m_Folder) / (name + std::string(MaterialFile::Extension))).generic_string();
		MaterialFile material;
		if (SaveFields(FileSystem::GetAssetPath(assetName), material))
			m_Document.SelectAsset(AssetManager::GetHandle(assetName));
	}

	void AssetsPanel::Import(const std::vector<std::string>& paths)
	{
		m_NeedsReading = true;
		for (const std::string& text : paths)
		{
			const std::filesystem::path source = text;
			if (source.extension() == ".blend")
			{
				ENGINE_WARN("'{}' needs an export first: scripts/export.sh FILE.blend", source.filename().string());
				continue;
			}
			std::error_code error;
			const std::filesystem::path target = FindFreeName(FileSystem::GetAssetPath(m_Folder) / source.filename());
			std::filesystem::copy(source, target, std::filesystem::copy_options::recursive, error);
			if (error)
				ENGINE_ERROR("'{}' could not be copied: {}", text, error.message());
			else
				ENGINE_INFO("Added '{}'", target.lexically_relative(FileSystem::GetAssetDirectory()).generic_string());
		}
	}

	// ---- Deleting -----------------------------------------------------------------------------

	void AssetsPanel::DeleteSelected()
	{
		if (!m_Document.GetSelectedAsset().IsValid())
			return;
		m_Deleted = AssetManager::GetName(m_Document.GetSelectedAsset());
		m_OpensDeleteDialog = true;
	}

	void AssetsPanel::DrawDeleteDialog()
	{
		if (std::exchange(m_OpensDeleteDialog, false))
			ImGui::OpenPopup(DeleteDialog);
		if (!Widgets::BeginDialog(DeleteDialog))
			return;
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + Theme::Scaled(340.0f));
		ImGui::TextUnformatted(std::format("'{}' goes to the folder '.editor/trash'.", m_Deleted).c_str());
		Widgets::TextDim("Scenes that use it will show something pink instead.");
		ImGui::PopTextWrapPos();
		if (Widgets::EndDialog("Delete") == Widgets::DialogResult::Yes)
			MoveToTrash(m_Deleted);
	}

	void AssetsPanel::MoveToTrash(const std::string& assetName)
	{
		const std::filesystem::path trash = EditorSettings::GetFolder() / "trash";
		std::error_code error;
		std::filesystem::create_directories(trash, error);
		const std::filesystem::path source = FileSystem::GetAssetPath(assetName);
		std::filesystem::rename(source, FindFreeName(trash / source.filename()), error);
		if (error)
			ENGINE_ERROR("'{}' could not be deleted: {}", assetName, error.message());
		if (m_Document.GetSelectedAsset() == AssetManager::GetHandle(assetName))
			m_Document.SelectAsset({});
		m_NeedsReading = true;
	}

}
