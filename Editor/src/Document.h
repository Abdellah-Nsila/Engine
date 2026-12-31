// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <array>
#include <deque>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace Editor
{

	enum class PlayState : uint8_t
	{
		Stopped,
		Playing,
		Paused
	};

	// The scene that is open: its file, what is selected, undo, and play mode. It knows nothing
	// about windows and buttons, so tests can use it directly.
	class Document
	{
		public:
			Document();
			~Document();

			// Files. The names are those of assets, such as "mygame/Level1.scene".
			void NewScene(bool isFlat);
			bool Open(const std::string& name);
			bool Save();
			bool SaveAs(const std::string& name);
			// Empty if the scene has no file yet.
			[[nodiscard]] const std::string& GetFileName() const { return m_FileName; }
			[[nodiscard]] std::string GetTitle() const;
			[[nodiscard]] bool HasChanges() const { return m_Current != m_Saved || m_IsChanging; }

			// Writes the scene to another place, to protect work that is not saved.
			bool SaveCopy(const std::filesystem::path& path);
			// Opens such a copy. It counts as a changed version of the original file.
			bool Restore(const std::filesystem::path& path, const std::string& originalName);

			// The scene that is visible: while playing, this is a copy of the one that is edited.
			[[nodiscard]] Engine::Scene& GetScene() { return m_PlayedScene ? *m_PlayedScene : *m_Scene; }

			// Call one of these after every change, or the change cannot be undone. The name appears
			// in the menu. Changes while playing are only for trying things out, so they are forgotten.
			//
			// Change is for values that follow the mouse. All of them become one step when somebody
			// calls FinishChange. Undo, saving and everything else that needs it do this first.
			void Commit(std::string name);
			void Change(std::string name);
			// The same for a material. FinishChange saves it to its file.
			void ChangeMaterial(Engine::AssetHandle material, const Engine::MaterialFile& values);
			void FinishChange();
			void Undo();
			void Redo();
			[[nodiscard]] bool CanUndo() const { return (!m_Past.empty() || m_IsChanging) && !IsPlaying(); }
			[[nodiscard]] bool CanRedo() const { return !m_Future.empty() && !m_IsChanging && !IsPlaying(); }
			// What the next step would change
			[[nodiscard]] std::string_view GetUndoName() const;
			[[nodiscard]] std::string_view GetRedoName() const;

			// The last selected entity is the main one, which the inspector shows.
			[[nodiscard]] Engine::Entity GetSelected();
			[[nodiscard]] const std::vector<Engine::UUID>& GetSelection() const { return m_Selection; }
			[[nodiscard]] bool IsSelected(Engine::UUID id) const { return m_SelectedIds.contains(id); }
			// Without entities that are below another selected one, because they follow it anyway.
			[[nodiscard]] std::vector<Engine::Entity> GetSelectedRoots();
			void Select(Engine::Entity entity);
			void AddToSelection(Engine::Entity entity);
			void ToggleSelection(Engine::Entity entity);
			void RemoveFromSelection(Engine::UUID id);
			void ClearSelection();
			// Either entities or one file are selected, never both.
			void SelectAsset(Engine::AssetHandle asset);
			[[nodiscard]] Engine::AssetHandle GetSelectedAsset() const { return m_SelectedAsset; }

			// These change the scene and commit it.
			void DeleteSelection();
			void DuplicateSelection();
			// Null puts the selection at the top of the scene.
			void MoveSelectionTo(Engine::Entity parent);
			// The copies stay there when another scene is opened.
			void CopySelection();
			void Paste();
			[[nodiscard]] bool CanPaste() const { return !m_Clipboard.empty(); }

			void Play();
			void Stop();
			void SetPaused(bool isPaused);
			// Runs one fixed update while paused.
			void Step();
			[[nodiscard]] PlayState GetPlayState() const { return m_PlayState; }
			[[nodiscard]] bool IsPlaying() const { return m_PlayState != PlayState::Stopped; }
			void FixedUpdate(Engine::Timestep step);
			void Update(Engine::Timestep timestep);

			// Another number means that another scene was opened.
			[[nodiscard]] uint32_t GetSceneNumber() const { return m_SceneNumber; }
			// Another number means that the scene has changed.
			[[nodiscard]] uint32_t GetRevision() const { return m_Revision; }

		private:
			using Snapshot = Engine::Ref<const Engine::Scene>;

			struct UndoStep
			{
					std::string Name;
					Snapshot OtherScene; // Before the change, or after it once it is undone
					Engine::AssetHandle Material = {}; // If it is valid, the step has no scene.
					Engine::MaterialFile Before = {};
					Engine::MaterialFile After = {};
			};

			struct CopiedEntity
			{
					Snapshot Content;
					Engine::UUID Parent; // Null if it had none
					glm::mat4 ParentPlace; // In the world
			};

			void SetScene(Engine::Scope<Engine::Scene> scene, std::string fileName);
			void AddStep(UndoStep step);
			// Undoes or repeats the last step of one list and puts the opposite into the other list.
			void ApplyStep(std::deque<UndoStep>& from, std::deque<UndoStep>& to, bool isUndo);
			void ForgetMissingEntities();

			Engine::Scope<Engine::Scene> m_Scene;
			Engine::Scope<Engine::Scene> m_PlayedScene;
			std::string m_FileName;
			uint32_t m_SceneNumber = 0;
			uint32_t m_Revision = 0;

			// A copy of the scene after the last step. Undo needs it, because panels change the
			// scene first and tell us afterwards.
			Snapshot m_Current;
			Snapshot m_Saved;
			std::deque<UndoStep> m_Past;
			std::deque<UndoStep> m_Future;
			bool m_IsChanging = false;
			UndoStep m_CurrentChange;

			std::vector<Engine::UUID> m_Selection;
			std::unordered_set<Engine::UUID> m_SelectedIds; // The same, but fast to search
			Engine::AssetHandle m_SelectedAsset;
			std::vector<CopiedEntity> m_Clipboard;

			PlayState m_PlayState = PlayState::Stopped;
			bool m_IsStepping = false;
			std::array<bool, 2> m_WereSoundsPaused = {}; // Effects and music, before the editor paused them
	};

}
