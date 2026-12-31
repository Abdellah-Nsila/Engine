// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Document.h"
#include "EditorActions.h"
#include "EditorSettings.h"
#include "Panels/AssetsPanel.h"
#include "Panels/InspectorPanel.h"
#include "Panels/LogPanel.h"
#include "Panels/SceneTreePanel.h"
#include "Panels/ViewportPanel.h"
#include "Thumbnails.h"

#include <Engine.h>

#include <imgui.h>

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace Editor
{

	struct EditorOptions
	{
			// The scene to open. Without one, it is the last one or a new one.
			std::string Scene = {};
			// Reads and writes the settings, the layout, and work that is not saved. Tests switch it off.
			bool KeepsFiles = true;
	};

	// The whole editor: the panels, and the frame around them with menus, dialogs and shortcuts.
	class EditorLayer final : public Engine::Layer, private EditorActions
	{
		public:
			explicit EditorLayer(EditorOptions options = {});
			~EditorLayer() override;

			void OnAttach() override;
			void OnDetach() override;
			void OnFixedUpdate(Engine::Timestep step) override;
			void OnUpdate(Engine::Timestep timestep) override;
			void OnImGuiRender() override;
			void OnEvent(Engine::Event& event) override;

			[[nodiscard]] Document& GetDocument() { return m_Document; }
			[[nodiscard]] EditorSettings& GetSettings() { return m_Settings; }
			[[nodiscard]] ViewportPanel& GetViewport() { return m_Viewport; }

		private:
			void OpenScene(const std::string& name) override;
			void AddEntity(const EntityTemplate& entityTemplate, Engine::Entity parent) override;
			void AddAsset(Engine::AssetHandle asset, Engine::Entity parent) override;
			void ToggleSound(Engine::AssetHandle sound) override;
			[[nodiscard]] bool IsSoundPlaying(Engine::AssetHandle sound) const override;
			void FocusSelection() override { m_Viewport.FocusSelection(); }
			[[nodiscard]] bool IsFlatView() const override { return m_Viewport.IsFlat(); }

			void ApplyTheme();
			void DrawTopBar();
			void DrawFileMenu();
			void DrawEditMenu();
			void DrawViewMenu();
			void DrawPlayButtons(float leftEnd);
			void DrawStatusBar();
			void DrawDockSpace();
			void BuildLayout(ImGuiID dockSpace, const ImVec2& size);
			void DrawDialogs();
			void DrawOpenDialog();
			void DrawSaveDialog();
			void HandleShortcuts();
			void HandlePlayKey(Engine::Key key);

			void NewScene(bool isFlat);
			void Save();
			// Goes on with what waited for it, such as closing the window.
			void FinishSaving(bool isSaved);
			void ShowSaveDialog();
			void TogglePlay();
			void SetPaused(bool isPaused);
			// Runs the action, but asks first if there are changes that are not saved.
			void AskToSave(std::function<void()> action);
			void UpdateTitle();

			// Work that is not saved goes to a file from time to time, in case the program crashes.
			void ProtectWork();
			void ForgetProtectedWork();
			// Somebody may still be able to repair the file by hand.
			void KeepDamagedWork();
			[[nodiscard]] std::filesystem::path GetProtectedFile() const { return m_Folder / "Unsaved.scene"; }
			[[nodiscard]] std::filesystem::path GetProtectedName() const { return m_Folder / "Unsaved.txt"; }

			EditorOptions m_Options;
			std::filesystem::path m_Folder;
			std::string m_LayoutFile; // Dear ImGui keeps a pointer to it.
			EditorSettings m_Settings;
			EditorSettings m_SavedSettings;
			EditorSettings m_AppliedSettings; // What the theme was made from
			float m_AppliedDisplayScale = 0.0f;

			Document m_Document;
			Thumbnails m_Thumbnails;
			ViewportPanel m_Viewport;
			SceneTreePanel m_SceneTree;
			InspectorPanel m_Inspector;
			AssetsPanel m_Assets;
			LogPanel m_Log;
			Engine::OwnedSound m_TriedSound; // A file that somebody listens to
			Engine::Ref<Engine::Texture> m_Logo; // Small, for the menu
			Engine::Ref<Engine::Texture> m_LargeLogo;

			bool m_ShowsSettings = false;
			bool m_ShowsShortcuts = false;
			bool m_ShowsAbout = false;
			bool m_ResetsLayout = false;
			bool m_ShowsAssetsFirst = false; // In front of the log, which has the same place
			std::string m_Title;
			Engine::CursorMode m_GameCursor = Engine::CursorMode::Normal; // While the game is paused
			bool m_WasPlaying = false; // In the last frame

			// Dialogs. The name is the one that opens in the next frame.
			const char* m_NextDialog = nullptr;
			std::function<void()> m_AfterSaving;
			std::vector<std::string> m_Files; // Scenes or folders to choose from
			std::string m_Search;
			std::string m_ChosenFile;
			std::string m_SaveFolder;
			std::string m_SaveName;

			bool m_HasOldWork = false; // From a run that crashed. The user has not decided about it yet.
			Engine::Timer m_LastProtection;
			uint32_t m_ProtectedRevision = 0;
	};

}
