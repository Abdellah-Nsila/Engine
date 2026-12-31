// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "EditorLayer.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"
#include "Windows.h"

#include <Engine/Debug/FrameStatistics.h>
#include <Engine/ImGui/ImGuiLayer.h>

#include <ImGuizmo.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <system_error>
#include <utility>

using namespace Engine;

namespace Editor
{

	namespace
	{

		constexpr const char* OpenDialog = "Open a scene";
		constexpr const char* SaveDialog = "Save the scene";
		constexpr const char* ChangesDialog = "Save the changes?";
		constexpr const char* RestoreDialog = "Restore your work?";
		constexpr float SecondsBetweenProtections = 60.0f;
		constexpr float IdleSeconds = 0.25f;

		Ref<Texture> LoadLogo(uint32_t size)
		{
			const std::optional<Image> image = Image::Load(FileSystem::GetAssetPath("engine/Logo.png"), 4);
			return image ? Device::Get().CreateTexture(image->Shrink(size), false, "Logo") : nullptr;
		}

	}

	EditorLayer::EditorLayer(EditorOptions options)
		: Layer("Editor"), m_Options(std::move(options)), m_Folder(EditorSettings::GetFolder()),
		  m_LayoutFile((m_Folder / "Layout.ini").string()), m_Viewport(m_Document, m_Settings),
		  m_SceneTree(m_Document, *this), m_Inspector(m_Document, *this, m_Thumbnails),
		  m_Assets(m_Document, *this, m_Thumbnails)
	{
	}

	EditorLayer::~EditorLayer() = default;

	// ---- Start and end ------------------------------------------------------------------------

	void EditorLayer::OnAttach()
	{
		std::error_code error;
		if (m_Options.KeepsFiles)
		{
			std::filesystem::create_directories(m_Folder, error);
			ImGui::GetIO().IniFilename = m_LayoutFile.c_str();
			if (std::filesystem::exists(m_Folder / "Settings.yaml", error))
				LoadFields(m_Folder / "Settings.yaml", m_Settings);
			m_SavedSettings = m_Settings;
		}
		Theme::LoadFonts();
		m_LargeLogo = LoadLogo(192);
		ApplyTheme();

		std::string scene = m_Options.Scene;
		if (scene.empty() && m_Options.KeepsFiles && m_Settings.OpensLastScene && !m_Settings.RecentScenes.empty())
			scene = m_Settings.RecentScenes.front();
		// The last scene may have been deleted. That is no error.
		if (!m_Options.Scene.empty() ||
			(!scene.empty() && std::filesystem::exists(FileSystem::GetAssetPath(scene), error)))
			OpenScene(scene);
		m_HasOldWork = m_Options.KeepsFiles && std::filesystem::exists(GetProtectedFile(), error);
		if (m_HasOldWork)
			m_NextDialog = RestoreDialog;
	}

	void EditorLayer::OnDetach()
	{
		m_Document.Stop();
		m_Document.FinishChange();
		if (!m_Options.KeepsFiles)
			return;
		if (m_Settings != m_SavedSettings)
			SaveFields(m_Folder / "Settings.yaml", m_Settings);
		ImGui::SaveIniSettingsToDisk(m_LayoutFile.c_str());
		ImGui::GetIO().IniFilename = nullptr;
		// The user had the chance to save. But while there is no answer about old work, keep it.
		if (!m_HasOldWork)
			ForgetProtectedWork();
	}

	void EditorLayer::ProtectWork()
	{
		if (!m_Options.KeepsFiles || m_HasOldWork || !m_Document.HasChanges() ||
			m_ProtectedRevision == m_Document.GetRevision())
			return;
		m_LastProtection.Reset();
		m_ProtectedRevision = m_Document.GetRevision();
		if (m_Document.SaveCopy(GetProtectedFile()))
			FileSystem::WriteText(GetProtectedName(), m_Document.GetFileName());
	}

	void EditorLayer::ForgetProtectedWork()
	{
		// The scene that opens at the start is not an answer to the question about old work.
		if (!m_Options.KeepsFiles || m_NextDialog == RestoreDialog)
			return;
		std::error_code error;
		std::filesystem::remove(GetProtectedFile(), error);
		std::filesystem::remove(GetProtectedName(), error);
	}

	void EditorLayer::KeepDamagedWork()
	{
		std::error_code error;
		std::filesystem::path kept = m_Folder / "Damaged.scene";
		for (int i = 2; std::filesystem::exists(kept, error); i++)
			kept = m_Folder / std::format("Damaged {}.scene", i);
		std::filesystem::rename(GetProtectedFile(), kept, error);
		m_HasOldWork = static_cast<bool>(error); // Then it stays where it is, and nothing replaces it.
		ENGINE_ERROR("The scene cannot be restored. Its file is '{}'.", (error ? GetProtectedFile() : kept).string());
	}

	// ---- Every frame --------------------------------------------------------------------------

	void EditorLayer::OnFixedUpdate(Timestep step)
	{
		m_Document.FixedUpdate(step);
	}

	void EditorLayer::OnUpdate(Timestep timestep)
	{
		m_Document.Update(timestep);
	}

	void EditorLayer::ApplyTheme()
	{
		const float displayScale = Application::Get().GetWindow().GetContentScale();
		const bool isSame = m_AppliedDisplayScale == displayScale && m_AppliedSettings.Theme == m_Settings.Theme &&
							m_AppliedSettings.Scale == m_Settings.Scale &&
							m_AppliedSettings.AccentColor == m_Settings.AccentColor;
		if (isSame)
			return;
		Theme::Apply(m_Settings, displayScale);
		m_AppliedSettings = m_Settings;
		m_AppliedDisplayScale = displayScale;
		const float pixels = Theme::Scaled(22.0f) * ImGui::GetIO().DisplayFramebufferScale.x;
		m_Logo = LoadLogo(static_cast<uint32_t>(std::max(pixels, 16.0f)));
	}

	void EditorLayer::OnImGuiRender()
	{
		ENGINE_PROFILE_FUNCTION();
		ApplyTheme();
		ImGuizmo::BeginFrame();
		m_Log.Update();
		m_Thumbnails.Update();

		DrawTopBar();
		DrawStatusBar();
		DrawDockSpace();
		if (m_Settings.ShowsSceneTree)
			m_SceneTree.Draw(m_Settings.ShowsSceneTree);
		m_Viewport.Draw();
		if (m_Settings.ShowsInspector)
			m_Inspector.Draw(m_Settings.ShowsInspector);
		if (m_Settings.ShowsAssets)
			m_Assets.Draw(m_Settings.ShowsAssets);
		if (m_Settings.ShowsLog)
			m_Log.Draw(m_Settings.ShowsLog);
		Windows::DrawSettings(m_Settings, m_ShowsSettings);
		Windows::DrawShortcuts(m_ShowsShortcuts);
		Windows::DrawAbout(m_LargeLogo, m_ShowsAbout);
		DrawDialogs();
		HandleShortcuts();
		// The game may have locked the mouse, and it can stop in many ways, such as by saving the scene.
		if (std::exchange(m_WasPlaying, m_Document.IsPlaying()) && !m_Document.IsPlaying())
			Input::SetCursorMode(CursorMode::Normal);

		// Everything that followed the mouse until now becomes one step for undo.
		const bool isUserBusy = ImGui::IsAnyItemActive() || m_Viewport.IsBusy();
		if (!isUserBusy)
		{
			m_Document.FinishChange();
			if (m_LastProtection.GetSeconds() > SecondsBetweenProtections)
				ProtectWork();
			if (m_Options.KeepsFiles && m_Settings != m_SavedSettings)
			{
				SaveFields(m_Folder / "Settings.yaml", m_Settings);
				m_SavedSettings = m_Settings;
			}
		}
		UpdateTitle();

		Application& application = Application::Get();
		application.GetImGuiLayer()->SetGameInput(m_Viewport.GameHasKeyboard(), m_Viewport.GameHasMouse());
		const bool isMoving = m_Document.GetPlayState() == PlayState::Playing || isUserBusy || m_Viewport.IsMoving() ||
							  m_Thumbnails.IsBusy() || AssetManager::IsLoading() || m_TriedSound.Get().IsPlaying();
		application.SetIdleTime(m_Settings.SavesPowerWhenIdle && !isMoving ? IdleSeconds : 0.0f);
	}

	void EditorLayer::UpdateTitle()
	{
		std::string title =
			std::format("{}{} - Engine Editor", m_Document.GetTitle(), m_Document.HasChanges() ? " *" : "");
		if (title == m_Title)
			return;
		m_Title = std::move(title);
		Application::Get().GetWindow().SetTitle(m_Title);
	}

	void EditorLayer::OnEvent(Event& event)
	{
		EventDispatcher dispatcher(event);
		dispatcher.Dispatch<WindowCloseEvent>(
			[this](WindowCloseEvent&)
			{
				if (!m_Document.HasChanges())
					return false;
				AskToSave([] { Application::Get().Close(); });
				return true;
			});
		dispatcher.Dispatch<FilesDroppedEvent>(
			[this](FilesDroppedEvent& files)
			{
				m_Assets.Import(files.GetPaths());
				m_Settings.ShowsAssets = true;
				return true;
			});
		dispatcher.Dispatch<MouseButtonReleasedEvent>(
			[this](MouseButtonReleasedEvent& released)
			{
				m_Viewport.OnMouseReleased(released.GetMouseButton());
				return false;
			});
		dispatcher.Dispatch<KeyPressedEvent>(
			[this](KeyPressedEvent& pressed)
			{
				// Dear ImGui gets no keys while the game has them.
				if (m_Viewport.GameHasKeyboard() && !pressed.IsRepeat())
					HandlePlayKey(pressed.GetKey());
				return false;
			});
	}

	// ---- The frame around the panels ------------------------------------------------------------

	void EditorLayer::DrawTopBar()
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x, Theme::Scaled(8.0f)));
		const bool isVisible = ImGui::BeginMainMenuBar();
		ImGui::PopStyleVar();
		if (!isVisible)
			return;
		const float barHeight = ImGui::GetWindowHeight();
		if (m_Logo)
		{
			// Not a widget, because the menus would stand on the same line as its lower end.
			const float size = Theme::Scaled(22.0f);
			const ImVec2 start = ImGui::GetCursorScreenPos();
			const float logoTop = start.y - ImGui::GetCursorPosY() + (barHeight - size) * 0.5f;
			ImGui::GetWindowDrawList()->AddImage(
				static_cast<ImTextureID>(m_Logo->GetNativeHandle()), { start.x, logoTop },
				{ start.x + size, logoTop + size });
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() + size + style.ItemSpacing.x);
		}
		DrawFileMenu();
		DrawEditMenu();
		DrawViewMenu();
		if (ImGui::BeginMenu("Help"))
		{
			if (ImGui::MenuItem("Shortcuts", "F1"))
				m_ShowsShortcuts = true;
			if (ImGui::MenuItem("About"))
				m_ShowsAbout = true;
			ImGui::EndMenu();
		}

		// Buttons have the normal height, in the middle of the bar.
		const float top = (barHeight - ImGui::GetFrameHeight()) * 0.5f;
		const float leftEnd = ImGui::GetCursorPosX();
		ImGui::SetCursorPosY(top);
		DrawPlayButtons(leftEnd);

		const float button = ImGui::GetFrameHeight();
		const float right = ImGui::GetWindowWidth() - button * 2.0f - style.WindowPadding.x;
		if (right > ImGui::GetCursorPosX())
		{
			ImGui::SetCursorPos({ right, top });
			const bool isDark = m_Settings.Theme == ThemeType::Dark;
			if (Widgets::IconButton(isDark ? Icon::Sun : Icon::Moon, isDark ? "Light theme" : "Dark theme"))
				m_Settings.Theme = isDark ? ThemeType::Light : ThemeType::Dark;
			ImGui::SameLine(0.0f, 0.0f);
			ImGui::SetCursorPosY(top);
			if (Widgets::IconButton(Icon::Settings, "Settings", m_ShowsSettings))
				m_ShowsSettings = !m_ShowsSettings;
		}
		ImGui::EndMainMenuBar();
	}

	void EditorLayer::DrawPlayButtons(float leftEnd)
	{
		const float top = ImGui::GetCursorPosY();
		const float button = ImGui::GetFrameHeight();
		const bool isPlaying = m_Document.IsPlaying();
		const bool isPaused = m_Document.GetPlayState() == PlayState::Paused;
		// In the middle of the window, or directly after the menus if it is narrow
		const float middle = (ImGui::GetWindowWidth() - button * 3.0f) * 0.5f;
		ImGui::SetCursorPosX(std::max(middle, leftEnd + ImGui::GetStyle().ItemSpacing.x));
		if (Widgets::IconButton(isPlaying ? Icon::Stop : Icon::Play, isPlaying ? "Stop" : "Play", isPlaying, "F5"))
			TogglePlay();
		ImGui::SameLine(0.0f, 0.0f);
		ImGui::SetCursorPosY(top);
		ImGui::BeginDisabled(!isPlaying);
		if (Widgets::IconButton(Icon::Pause, isPaused ? "Continue" : "Pause", isPaused, "F6"))
			SetPaused(!isPaused);
		ImGui::EndDisabled();
		ImGui::SameLine(0.0f, 0.0f);
		ImGui::SetCursorPosY(top);
		ImGui::BeginDisabled(!isPaused);
		if (Widgets::IconButton(Icon::Step, "One step", false, "F7"))
			m_Document.Step();
		ImGui::EndDisabled();
	}

	void EditorLayer::DrawFileMenu()
	{
		if (!ImGui::BeginMenu("File"))
			return;
		if (ImGui::MenuItem("New 3D scene", "Ctrl+N"))
			NewScene(false);
		if (ImGui::MenuItem("New 2D scene", "Ctrl+Shift+N"))
			NewScene(true);
		if (ImGui::MenuItem("Open...", "Ctrl+O"))
			m_NextDialog = OpenDialog;
		if (ImGui::BeginMenu("Open recent", !m_Settings.RecentScenes.empty()))
		{
			for (const std::string& scene : std::vector(m_Settings.RecentScenes))
			{
				if (ImGui::MenuItem(scene.c_str()))
					OpenScene(scene);
			}
			ImGui::EndMenu();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Save", "Ctrl+S"))
			Save();
		if (ImGui::MenuItem("Save as...", "Ctrl+Shift+S"))
			ShowSaveDialog();
		ImGui::Separator();
		if (ImGui::MenuItem("Quit"))
			AskToSave([] { Application::Get().Close(); });
		ImGui::EndMenu();
	}

	void EditorLayer::DrawEditMenu()
	{
		if (!ImGui::BeginMenu("Edit"))
			return;
		const auto getLabel = [](const char* action, std::string_view name)
		{ return name.empty() ? std::string(action) : std::format("{}: {}###{}", action, name, action); };
		if (ImGui::MenuItem(getLabel("Undo", m_Document.GetUndoName()).c_str(), "Ctrl+Z", false, m_Document.CanUndo()))
			m_Document.Undo();
		if (ImGui::MenuItem(getLabel("Redo", m_Document.GetRedoName()).c_str(), "Ctrl+Y", false, m_Document.CanRedo()))
			m_Document.Redo();
		ImGui::Separator();
		const bool hasSelection = !m_Document.GetSelection().empty();
		if (ImGui::MenuItem("Copy", "Ctrl+C", false, hasSelection))
			m_Document.CopySelection();
		if (ImGui::MenuItem("Paste", "Ctrl+V", false, m_Document.CanPaste()))
			m_Document.Paste();
		if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, hasSelection))
			m_Document.DuplicateSelection();
		if (ImGui::MenuItem("Delete", "Del", false, hasSelection))
			m_Document.DeleteSelection();
		ImGui::Separator();
		if (ImGui::MenuItem("Settings..."))
			m_ShowsSettings = true;
		ImGui::EndMenu();
	}

	void EditorLayer::DrawViewMenu()
	{
		if (!ImGui::BeginMenu("View"))
			return;
		ImGui::MenuItem(SceneTreePanel::Name, nullptr, &m_Settings.ShowsSceneTree);
		ImGui::MenuItem(InspectorPanel::Name, nullptr, &m_Settings.ShowsInspector);
		ImGui::MenuItem(AssetsPanel::Name, nullptr, &m_Settings.ShowsAssets);
		ImGui::MenuItem(LogPanel::Name, nullptr, &m_Settings.ShowsLog);
		ImGui::Separator();
		if (ImGui::MenuItem("Look at the selection", "F"))
			m_Viewport.FocusSelection();
		if (ImGui::MenuItem("Reset the layout"))
			m_ResetsLayout = true;
		ImGui::EndMenu();
	}

	void EditorLayer::DrawStatusBar()
	{
		const float height = ImGui::GetFrameHeight();
		constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings |
										   ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoNav;
		if (ImGui::BeginViewportSideBar("##Status bar", ImGui::GetMainViewport(), ImGuiDir_Down, height, flags))
		{
			if (ImGui::BeginMenuBar())
			{
				const FrameStatistics::Times times = Application::Get().GetFrameStatistics().GetMedians();
				const size_t entities = m_Document.GetScene().GetEntityCount();
				const std::string numbers = std::format(
					"{} {}     CPU {:.1f} ms     GPU {:.1f} ms", entities, entities == 1 ? "entity" : "entities",
					times.Cpu, times.Gpu);
				const float numbersWidth =
					ImGui::CalcTextSize(numbers.c_str()).x + ImGui::GetStyle().ItemSpacing.x * 2.0f;
				const float space = ImGui::GetWindowWidth() - ImGui::GetCursorPosX();
				const bool hasNumbers = space > numbersWidth + Theme::Scaled(120.0f);
				const float textWidth = space - (hasNumbers ? numbersWidth : 0.0f) - ImGui::GetStyle().ItemSpacing.x;
				if (const LogMessage* news = m_Log.GetNews())
				{
					const bool isError = news->Level >= LogLevel::Error;
					const ThemeColors& colors = Theme::GetColors();
					ImGui::PushStyleColor(ImGuiCol_Text, isError ? colors.Error : colors.Warning);
					Widgets::ShortText(
						std::format("{}  {}", isError ? Icon::Error : Icon::Warning, news->Text), textWidth);
					ImGui::PopStyleColor();
				}
				else
				{
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::GetColors().TextDim);
					Widgets::ShortText(
						m_Document.IsPlaying()
							? "The game is running. Changes to the scene are lost when it stops."
							: std::format("{}{}", m_Document.GetTitle(), m_Document.HasChanges() ? ", not saved" : ""),
						textWidth);
					ImGui::PopStyleColor();
				}
				if (hasNumbers)
				{
					ImGui::SameLine(ImGui::GetWindowWidth() - numbersWidth);
					Widgets::TextDim(numbers.c_str());
				}
				ImGui::EndMenuBar();
			}
		}
		ImGui::End();
	}

	// ---- Layout -------------------------------------------------------------------------------

	void EditorLayer::DrawDockSpace()
	{
		const ImGuiViewport& viewport = *ImGui::GetMainViewport();
		const ImGuiID dockSpace = ImGui::GetID("Dock space");
		ImGuiDockNode* root = ImGui::DockBuilderGetNode(dockSpace);
		if (!root || std::exchange(m_ResetsLayout, false))
			BuildLayout(dockSpace, viewport.WorkSize);
		else if (root->Size.x > 0.0f && root->Size.y > 0.0f)
		{
			// Normally only the viewport changes when the window does. All panels keep their part of
			// the window instead, so the layout works on small and on large screens.
			const ImVec2 change = { viewport.WorkSize.x / root->Size.x, viewport.WorkSize.y / root->Size.y };
			if (change.x != 1.0f || change.y != 1.0f)
			{
				for (const ImGuiStoragePair& pair : ImGui::GetCurrentContext()->DockContext.Nodes.Data)
				{
					if (auto* node = static_cast<ImGuiDockNode*>(pair.val_p); node && node != root)
						node->SizeRef = { node->SizeRef.x * change.x, node->SizeRef.y * change.y };
				}
			}
		}
		// ImGui selects the tab that was added last, so this has to wait until all of them are there.
		const ImGuiWindow* log = m_ShowsAssetsFirst ? ImGui::FindWindowByName(LogPanel::Name) : nullptr;
		const ImGuiWindow* assets = m_ShowsAssetsFirst ? ImGui::FindWindowByName(AssetsPanel::Name) : nullptr;
		if (log && assets && assets->DockNode && assets->DockNode == log->DockNode && assets->DockNode->TabBar)
		{
			assets->DockNode->TabBar->NextSelectedTabId = assets->TabId;
			m_ShowsAssetsFirst = false;
		}
		ImGui::DockSpaceOverViewport(dockSpace, &viewport, ImGuiDockNodeFlags_NoWindowMenuButton);
	}

	void EditorLayer::BuildLayout(ImGuiID dockSpace, const ImVec2& size)
	{
		m_Settings.ShowsSceneTree = m_Settings.ShowsInspector = m_Settings.ShowsAssets = m_Settings.ShowsLog = true;
		ImGui::DockBuilderRemoveNode(dockSpace);
		ImGui::DockBuilderAddNode(dockSpace, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockSpace, size);
		ImGuiID center = dockSpace;
		ImGuiID tree = 0;
		ImGuiID inspector = 0;
		if (size.x >= Theme::Scaled(1000.0f))
		{
			tree = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.18f, nullptr, &center);
			inspector = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.3f, nullptr, &center);
		}
		else
		{
			// A small window has space for only one column next to the viewport.
			inspector = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.36f, nullptr, &center);
			tree = ImGui::DockBuilderSplitNode(inspector, ImGuiDir_Up, 0.35f, nullptr, &inspector);
		}
		const ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.3f, nullptr, &center);
		ImGui::DockBuilderDockWindow(SceneTreePanel::Name, tree);
		ImGui::DockBuilderDockWindow(InspectorPanel::Name, inspector);
		ImGui::DockBuilderDockWindow(ViewportPanel::Name, center);
		ImGui::DockBuilderDockWindow(AssetsPanel::Name, bottom);
		ImGui::DockBuilderDockWindow(LogPanel::Name, bottom);
		ImGui::DockBuilderFinish(dockSpace);
		m_ShowsAssetsFirst = true;
	}

	// ---- What people can do ---------------------------------------------------------------------

	void EditorLayer::AskToSave(std::function<void()> action)
	{
		if (!m_Document.HasChanges())
		{
			action();
			return;
		}
		m_AfterSaving = std::move(action);
		m_NextDialog = ChangesDialog;
	}

	void EditorLayer::NewScene(bool isFlat)
	{
		AskToSave(
			[this, isFlat]
			{
				m_Document.NewScene(isFlat);
				ForgetProtectedWork();
			});
	}

	void EditorLayer::OpenScene(const std::string& name)
	{
		AskToSave(
			[this, name]
			{
				if (!m_Document.Open(name))
				{
					std::erase(m_Settings.RecentScenes, name);
					return;
				}
				m_Settings.AddRecentScene(name);
				ForgetProtectedWork();
			});
	}

	void EditorLayer::Save()
	{
		m_Document.Stop();
		if (m_Document.GetFileName().empty())
		{
			ShowSaveDialog();
			return;
		}
		FinishSaving(m_Document.Save());
	}

	void EditorLayer::FinishSaving(bool isSaved)
	{
		// If it did not work, the next time somebody saves must not close the window.
		const std::function<void()> next = std::exchange(m_AfterSaving, nullptr);
		if (!isSaved)
			return;
		ForgetProtectedWork();
		if (next)
			next();
	}

	void EditorLayer::AddEntity(const EntityTemplate& entityTemplate, Entity parent)
	{
		const glm::vec3 place = parent ? glm::vec3(0.0f) : m_Viewport.FindFreePlace();
		const Entity entity = m_Document.GetScene().CreateEntity(entityTemplate.Name, parent);
		entityTemplate.AddComponents(entity);
		if (!parent)
			m_Viewport.PlaceEntity(entity, place);
		m_Document.Select(entity);
		m_Document.Commit(std::string("Add ") + entityTemplate.Name);
	}

	void EditorLayer::AddAsset(AssetHandle asset, Entity parent)
	{
		const glm::vec3 place = parent ? glm::vec3(0.0f) : m_Viewport.FindFreePlace();
		const Entity entity = CreateFromAsset(m_Document.GetScene(), asset, parent);
		if (!entity)
		{
			ENGINE_WARN("'{}' cannot be a part of a scene.", AssetManager::GetName(asset));
			return;
		}
		if (!parent)
			m_Viewport.PlaceEntity(entity, place);
		m_Document.Select(entity);
		m_Document.Commit("Add " + entity.GetName());
	}

	void EditorLayer::ToggleSound(AssetHandle sound)
	{
		if (IsSoundPlaying(sound))
			m_TriedSound = {};
		else
			// A paused game does not pause the sounds of this group.
			m_TriedSound = OwnedSound(Audio::Play(sound, { .Group = SoundGroup::Menu }), sound);
	}

	bool EditorLayer::IsSoundPlaying(AssetHandle sound) const
	{
		return m_TriedSound.GetAsset() == sound && m_TriedSound.Get().IsPlaying();
	}

	void EditorLayer::TogglePlay()
	{
		if (m_Document.IsPlaying())
		{
			m_Document.Stop();
			return;
		}
		m_Document.FinishChange();
		ProtectWork(); // A mistake in the game can end the whole program.
		m_Document.Play();
		m_GameCursor = CursorMode::Normal;
		ImGui::SetWindowFocus(ViewportPanel::Name);
	}

	void EditorLayer::SetPaused(bool isPaused)
	{
		// The game may have locked the mouse.
		const Window& window = Application::Get().GetWindow();
		if (isPaused)
			m_GameCursor = window.GetCursorMode();
		m_Document.SetPaused(isPaused);
		Input::SetCursorMode(isPaused ? CursorMode::Normal : m_GameCursor);
		if (!isPaused)
			ImGui::SetWindowFocus(ViewportPanel::Name);
	}

	void EditorLayer::HandlePlayKey(Key key)
	{
		if (key == Key::F5)
			TogglePlay();
		else if (key == Key::F6 && m_Document.IsPlaying())
			SetPaused(m_Document.GetPlayState() != PlayState::Paused);
		else if (key == Key::F7)
			m_Document.Step();
	}

	void EditorLayer::HandleShortcuts()
	{
		// A dialog needs an answer first, and letters are directions while the camera flies.
		if (ImGui::GetTopMostPopupModal() || m_Viewport.IsBusy() || m_Viewport.GameHasKeyboard())
			return;
		const auto isPressed = [](ImGuiKeyChord keys, ImGuiInputFlags flags = 0)
		{ return ImGui::Shortcut(keys, flags | ImGuiInputFlags_RouteGlobal); };
		constexpr ImGuiKeyChord ctrl = ImGuiMod_Ctrl;
		constexpr ImGuiKeyChord ctrlShift = ImGuiMod_Ctrl | ImGuiMod_Shift;
		if (isPressed(ctrl | ImGuiKey_N))
			NewScene(false);
		if (isPressed(ctrlShift | ImGuiKey_N))
			NewScene(true);
		if (isPressed(ctrl | ImGuiKey_O))
			m_NextDialog = OpenDialog;
		if (isPressed(ctrl | ImGuiKey_S))
			Save();
		if (isPressed(ctrlShift | ImGuiKey_S))
			ShowSaveDialog();
		if (isPressed(ctrl | ImGuiKey_Z, ImGuiInputFlags_Repeat))
			m_Document.Undo();
		if (isPressed(ctrl | ImGuiKey_Y, ImGuiInputFlags_Repeat) ||
			isPressed(ctrlShift | ImGuiKey_Z, ImGuiInputFlags_Repeat))
			m_Document.Redo();
		if (isPressed(ImGuiKey_F1))
			m_ShowsShortcuts = !m_ShowsShortcuts;
		if (isPressed(ImGuiKey_F5))
			HandlePlayKey(Key::F5);
		if (isPressed(ImGuiKey_F6))
			HandlePlayKey(Key::F6);
		if (isPressed(ImGuiKey_F7))
			HandlePlayKey(Key::F7);

		if (m_Assets.HasFocus() && isPressed(ImGuiKey_Delete))
			m_Assets.DeleteSelected();
		// These would be confusing while something else has the focus, such as the log.
		if (!m_Viewport.HasFocus() && !m_SceneTree.HasFocus())
			return;
		if (isPressed(ctrl | ImGuiKey_D))
			m_Document.DuplicateSelection();
		if (isPressed(ctrl | ImGuiKey_C))
			m_Document.CopySelection();
		if (isPressed(ctrl | ImGuiKey_X))
		{
			m_Document.CopySelection();
			m_Document.DeleteSelection();
		}
		if (isPressed(ctrl | ImGuiKey_V))
			m_Document.Paste();
		if (isPressed(ImGuiKey_Delete))
			m_Document.DeleteSelection();
		if (isPressed(ImGuiKey_F2))
			m_SceneTree.StartRenaming();
		if (isPressed(ImGuiKey_F))
			m_Viewport.FocusSelection();
		if (isPressed(ImGuiKey_Q))
			m_Viewport.SetTool(Tool::Select);
		if (isPressed(ImGuiKey_W))
			m_Viewport.SetTool(Tool::Move);
		if (isPressed(ImGuiKey_E))
			m_Viewport.SetTool(Tool::Rotate);
		if (isPressed(ImGuiKey_R))
			m_Viewport.SetTool(Tool::Scale);
	}

	// ---- Dialogs ------------------------------------------------------------------------------

	void EditorLayer::DrawDialogs()
	{
		if (const char* dialog = std::exchange(m_NextDialog, nullptr))
		{
			// Nobody can play while there is a question, and the mouse has to be free to answer it.
			if (m_Document.GetPlayState() == PlayState::Playing)
				SetPaused(true);
			ImGui::OpenPopup(dialog);
			if (dialog == OpenDialog)
			{
				m_Files = AssetManager::FindAll(AssetType::Scene);
				std::erase_if(
					m_Files, [](const std::string& name) { return !name.ends_with(SceneSerializer::FileExtension); });
				m_Search.clear();
				m_ChosenFile.clear();
			}
		}
		DrawOpenDialog();
		DrawSaveDialog();

		if (Widgets::BeginDialog(ChangesDialog))
		{
			ImGui::TextUnformatted(std::format("'{}' has changes that are not saved.", m_Document.GetTitle()).c_str());
			const Widgets::DialogResult result = Widgets::EndDialog("Save", true, "Don't save");
			if (result == Widgets::DialogResult::Yes)
				Save();
			if (result == Widgets::DialogResult::No)
				std::exchange(m_AfterSaving, nullptr)();
			if (result == Widgets::DialogResult::Cancel)
				m_AfterSaving = nullptr;
		}

		if (Widgets::BeginDialog(RestoreDialog))
		{
			ImGui::TextUnformatted("The editor was closed without saving the scene.");
			const Widgets::DialogResult result = Widgets::EndDialog("Restore", true, "Delete it", false);
			m_HasOldWork = result == Widgets::DialogResult::None;
			if (result == Widgets::DialogResult::Yes)
			{
				const std::string name = FileSystem::ReadText(GetProtectedName()).value_or("");
				if (!m_Document.Restore(GetProtectedFile(), name))
					KeepDamagedWork();
			}
			if (result == Widgets::DialogResult::No)
				ForgetProtectedWork();
		}
	}

	void EditorLayer::DrawOpenDialog()
	{
		if (!Widgets::BeginDialog(OpenDialog))
			return;
		const ImVec2 screen = ImGui::GetMainViewport()->WorkSize;
		ImGui::BeginChild(
			"Scenes",
			{ std::min(Theme::Scaled(460.0f), screen.x * 0.8f), std::min(Theme::Scaled(300.0f), screen.y * 0.5f) });
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		Widgets::SearchField("Search", m_Search);
		ImGui::BeginChild("List");
		bool isDoubleClicked = false;
		std::string first;
		for (const std::string& file : m_Files)
		{
			if (!Widgets::MatchesSearch(file, m_Search))
				continue;
			if (first.empty())
				first = file;
			if (ImGui::Selectable(
					std::format("{}  {}", Icon::Scene, file).c_str(), m_ChosenFile == file,
					ImGuiSelectableFlags_AllowDoubleClick))
			{
				m_ChosenFile = file;
				isDoubleClicked = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
			}
		}
		if (first.empty())
			Widgets::TextDim(m_Files.empty() ? "There are no scenes yet. Save one first." : "Nothing found");
		ImGui::EndChild();
		ImGui::EndChild();
		// Typing a name and pressing Enter is enough.
		if (!Widgets::MatchesSearch(m_ChosenFile, m_Search) || (m_ChosenFile.empty() && !m_Search.empty()))
			m_ChosenFile = first;
		if (isDoubleClicked)
			ImGui::CloseCurrentPopup();
		const Widgets::DialogResult result = Widgets::EndDialog("Open", !m_ChosenFile.empty());
		if (isDoubleClicked || result == Widgets::DialogResult::Yes)
			OpenScene(m_ChosenFile);
	}

	void EditorLayer::ShowSaveDialog()
	{
		m_Document.Stop();
		const std::filesystem::path file = m_Document.GetFileName();
		m_SaveName = m_Document.GetTitle();
		m_SaveFolder = file.empty() ? m_Assets.GetFolder() : file.parent_path().generic_string();
		m_Files = { "" };
		std::error_code error;
		const std::filesystem::path& assets = FileSystem::GetAssetDirectory();
		using Iterator = std::filesystem::recursive_directory_iterator;
		for (auto item = Iterator(assets, error); !error && item != Iterator(); item.increment(error))
		{
			const std::string folder = item->path().lexically_relative(assets).generic_string();
			if (item->is_directory(error) && !folder.starts_with("engine") && !folder.starts_with("editor"))
				m_Files.push_back(folder);
		}
		std::ranges::sort(m_Files);
		m_NextDialog = SaveDialog;
	}

	void EditorLayer::DrawSaveDialog()
	{
		if (!Widgets::BeginDialog(SaveDialog))
			return;
		const auto getFolderName = [](const std::string& folder)
		{ return folder.empty() ? "assets" : "assets/" + folder; };
		ImGui::TextUnformatted("Name");
		Widgets::NameField("##Scene name", m_SaveName);
		ImGui::TextUnformatted("Folder");
		ImGui::SetNextItemWidth(Theme::Scaled(300.0f));
		if (Widgets::BeginChoice("##Folder", getFolderName(m_SaveFolder)))
		{
			for (const std::string& folder : m_Files)
			{
				if (ImGui::Selectable(getFolderName(folder).c_str(), folder == m_SaveFolder))
					m_SaveFolder = folder;
			}
			ImGui::EndCombo();
		}

		const std::string file =
			(std::filesystem::path(m_SaveFolder) / (m_SaveName + std::string(SceneSerializer::FileExtension)))
				.generic_string();
		const bool isGood = Widgets::IsGoodFileName(m_SaveName);
		std::error_code error;
		const bool exists = isGood && file != m_Document.GetFileName() &&
							std::filesystem::exists(FileSystem::GetAssetPath(file), error);
		if (exists)
			ImGui::TextColored(Theme::GetColors().Warning, "%s", "This replaces the scene with the same name.");
		else
			Widgets::TextDim(isGood ? file.c_str() : "Use letters, numbers and spaces.");
		const Widgets::DialogResult result = Widgets::EndDialog(exists ? "Replace" : "Save", isGood);
		if (result == Widgets::DialogResult::Cancel)
			m_AfterSaving = nullptr;
		if (result != Widgets::DialogResult::Yes)
			return;
		const bool isSaved = m_Document.SaveAs(file);
		if (isSaved)
			m_Settings.AddRecentScene(file);
		FinishSaving(isSaved);
	}

}
