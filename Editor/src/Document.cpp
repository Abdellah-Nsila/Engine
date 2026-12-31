// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Document.h"

#include <algorithm>
#include <utility>

using namespace Engine;

namespace Editor
{

	namespace
	{

		// Every step keeps a copy of the scene. These limits keep the memory small.
		constexpr size_t MaxSteps = 100;
		constexpr size_t MaxEntitiesInHistory = 200'000;

		void SaveMaterial(AssetHandle handle, MaterialFile file)
		{
			AssetManager::SetMaterialFile(handle, file);
			if (!SaveFields(AssetManager::GetPath(handle), file))
				ENGINE_ERROR("The material '{}' could not be saved.", AssetManager::GetName(handle));
		}

		std::string DescribeEntities(const char* action, const std::vector<Entity>& entities)
		{
			return entities.size() == 1 ? std::format("{} {}", action, entities[0].GetName())
										: std::format("{} {} entities", action, entities.size());
		}

	}

	Document::Document()
	{
		NewScene(false);
	}

	Document::~Document() = default;

	// ---- Files --------------------------------------------------------------------------------

	void Document::NewScene(bool isFlat)
	{
		auto scene = CreateScope<Scene>("New scene");
		Entity camera = scene->CreateEntity("Camera");
		if (isFlat)
			camera.Add<CameraComponent>({ .View = CameraComponent::ViewType::Flat });
		else
		{
			camera.Add<CameraComponent>();
			camera.GetTransform().Position = { 0.0f, 3.0f, 8.0f };
			camera.GetTransform().LookAt({ 0.0f, 0.5f, 0.0f });

			Entity sun = scene->CreateEntity("Sun");
			sun.Add<SunLightComponent>();
			sun.GetTransform().Position = { 0.0f, 5.0f, 0.0f };
			sun.GetTransform().LookAlong({ -0.5f, -1.0f, -0.6f });
		}
		SetScene(std::move(scene), "");
	}

	bool Document::Open(const std::string& name)
	{
		Scope<Scene> scene = SceneSerializer::Load(FileSystem::GetAssetPath(name));
		if (!scene)
			return false;
		SetScene(std::move(scene), name);
		return true;
	}

	bool Document::Save()
	{
		return !m_FileName.empty() && SaveAs(m_FileName);
	}

	bool Document::SaveAs(const std::string& name)
	{
		FinishChange();
		if (name != m_FileName)
		{
			const std::string oldName = std::exchange(m_Scene->Name, std::filesystem::path(name).stem().string());
			if (!SceneSerializer::Save(*m_Scene, FileSystem::GetAssetPath(name)))
			{
				m_Scene->Name = oldName;
				return false;
			}
			m_Current = m_Scene->Copy();
			m_FileName = name;
		}
		else if (!SceneSerializer::Save(*m_Scene, FileSystem::GetAssetPath(name)))
			return false;
		m_Saved = m_Current;
		return true;
	}

	bool Document::SaveCopy(const std::filesystem::path& path)
	{
		return SceneSerializer::Save(*m_Scene, path);
	}

	bool Document::Restore(const std::filesystem::path& path, const std::string& originalName)
	{
		Scope<Scene> scene = SceneSerializer::Load(path);
		if (!scene)
			return false;
		SetScene(std::move(scene), originalName);
		m_Saved = nullptr;
		return true;
	}

	std::string Document::GetTitle() const
	{
		return m_FileName.empty() ? "New scene" : std::filesystem::path(m_FileName).stem().string();
	}

	void Document::SetScene(Scope<Scene> scene, std::string fileName)
	{
		Stop();
		FinishChange(); // A material may still wait to be saved.
		m_Scene = std::move(scene);
		m_FileName = std::move(fileName);
		m_Current = m_Scene->Copy();
		m_Saved = m_Current;
		m_Past.clear();
		m_Future.clear();
		ClearSelection();
		m_SceneNumber++;
		m_Revision++;
	}

	// ---- Undo ---------------------------------------------------------------------------------

	void Document::AddStep(UndoStep step)
	{
		m_Past.push_back(std::move(step));
		m_Future.clear();
		const size_t steps = MaxEntitiesInHistory / std::max<size_t>(m_Scene->GetEntityCount(), 1);
		while (m_Past.size() > std::clamp<size_t>(steps, 5, MaxSteps))
			m_Past.pop_front();
	}

	void Document::Commit(std::string name)
	{
		Change(std::move(name));
		FinishChange();
	}

	void Document::Change(std::string name)
	{
		if (IsPlaying())
			return;
		// Something else can start to change before the last change was finished.
		if (m_IsChanging && (m_CurrentChange.Material.IsValid() || m_CurrentChange.Name != name))
			FinishChange();
		m_IsChanging = true;
		m_CurrentChange = { .Name = std::move(name), .OtherScene = nullptr };
	}

	void Document::ChangeMaterial(AssetHandle material, const MaterialFile& values)
	{
		const MaterialFile* before = AssetManager::GetMaterialFile(material);
		if (!before || *before == values)
			return;
		if (m_IsChanging && m_CurrentChange.Material != material)
			FinishChange();
		if (!m_IsChanging)
			m_CurrentChange = {
				.Name = "Change material", .OtherScene = nullptr, .Material = material, .Before = *before
			};
		m_IsChanging = true;
		m_CurrentChange.After = values;
		AssetManager::SetMaterialFile(material, values);
	}

	void Document::FinishChange()
	{
		if (!std::exchange(m_IsChanging, false))
			return;
		UndoStep step = std::exchange(m_CurrentChange, {});
		if (step.Material.IsValid())
		{
			if (step.Before == step.After)
				return;
			SaveMaterial(step.Material, step.After);
		}
		else
			step.OtherScene = std::exchange(m_Current, m_Scene->Copy());
		m_Revision++;
		AddStep(std::move(step));
	}

	void Document::ApplyStep(std::deque<UndoStep>& from, std::deque<UndoStep>& to, bool isUndo)
	{
		UndoStep step = std::move(from.back());
		from.pop_back();
		if (step.Material.IsValid())
			SaveMaterial(step.Material, isUndo ? step.Before : step.After);
		else
		{
			std::swap(step.OtherScene, m_Current);
			m_Scene = m_Current->Copy();
			ForgetMissingEntities();
		}
		m_Revision++;
		to.push_back(std::move(step));
	}

	void Document::Undo()
	{
		if (!CanUndo())
			return;
		FinishChange();
		if (!m_Past.empty())
			ApplyStep(m_Past, m_Future, true);
	}

	void Document::Redo()
	{
		if (CanRedo())
			ApplyStep(m_Future, m_Past, false);
	}

	std::string_view Document::GetRedoName() const
	{
		return CanRedo() ? std::string_view(m_Future.back().Name) : std::string_view();
	}

	std::string_view Document::GetUndoName() const
	{
		if (!CanUndo())
			return "";
		return m_IsChanging ? m_CurrentChange.Name : m_Past.back().Name;
	}

	// ---- Selection ----------------------------------------------------------------------------

	void Document::ForgetMissingEntities()
	{
		std::erase_if(m_Selection, [&](UUID id) { return !GetScene().FindEntity(id); });
		m_SelectedIds = { m_Selection.begin(), m_Selection.end() };
	}

	Entity Document::GetSelected()
	{
		return m_Selection.empty() ? Entity() : GetScene().FindEntity(m_Selection.back());
	}

	std::vector<Entity> Document::GetSelectedRoots()
	{
		std::vector<Entity> result;
		for (const UUID id : m_Selection)
		{
			const Entity entity = GetScene().FindEntity(id);
			if (!entity)
				continue;
			bool isRoot = true;
			for (Entity parent = entity.GetParent(); parent && isRoot; parent = parent.GetParent())
				isRoot = !IsSelected(parent.GetId());
			if (isRoot)
				result.push_back(entity);
		}
		return result;
	}

	void Document::Select(Entity entity)
	{
		ClearSelection();
		AddToSelection(entity);
	}

	void Document::AddToSelection(Entity entity)
	{
		if (!entity)
			return;
		m_SelectedAsset = {};
		RemoveFromSelection(entity.GetId());
		m_Selection.push_back(entity.GetId());
		m_SelectedIds.insert(entity.GetId());
	}

	void Document::RemoveFromSelection(UUID id)
	{
		if (m_SelectedIds.erase(id) > 0)
			std::erase(m_Selection, id);
	}

	void Document::ToggleSelection(Entity entity)
	{
		if (entity && IsSelected(entity.GetId()))
			RemoveFromSelection(entity.GetId());
		else
			AddToSelection(entity);
	}

	void Document::ClearSelection()
	{
		m_Selection.clear();
		m_SelectedIds.clear();
		m_SelectedAsset = {};
	}

	void Document::SelectAsset(AssetHandle asset)
	{
		ClearSelection();
		m_SelectedAsset = asset;
	}

	void Document::DeleteSelection()
	{
		const std::vector<Entity> entities = GetSelectedRoots();
		if (entities.empty())
			return;
		std::string name = DescribeEntities("Delete", entities);
		for (Entity entity : entities)
			entity.Destroy();
		ClearSelection();
		Commit(std::move(name));
	}

	void Document::DuplicateSelection()
	{
		const std::vector<Entity> entities = GetSelectedRoots();
		if (entities.empty())
			return;
		ClearSelection();
		for (const Entity entity : entities)
			AddToSelection(GetScene().Duplicate(entity));
		Commit(DescribeEntities("Duplicate", entities));
	}

	void Document::MoveSelectionTo(Entity parent)
	{
		bool hasMoved = false;
		for (Entity entity : GetSelectedRoots())
			hasMoved |= entity != parent && entity.GetParent() != parent && entity.SetParent(parent);
		if (hasMoved)
			Commit("Move in the tree");
	}

	void Document::CopySelection()
	{
		const std::vector<Entity> entities = GetSelectedRoots();
		if (entities.empty())
			return;
		m_Clipboard.clear();
		for (const Entity entity : entities)
		{
			const Entity parent = entity.GetParent();
			m_Clipboard.push_back(
				{ .Content = GetScene().Extract(entity),
				  .Parent = parent ? parent.GetId() : UUID::Null(),
				  .ParentPlace = parent ? parent.GetWorldTransform() : glm::mat4(1.0f) });
		}
	}

	void Document::Paste()
	{
		if (m_Clipboard.empty())
			return;
		// The copies become neighbours of what is selected.
		const Entity selected = GetSelected();
		const Entity parent = selected ? selected.GetParent() : Entity();
		std::vector<Entity> entities;
		const UUID parentId = parent ? parent.GetId() : UUID::Null();
		for (const CopiedEntity& copy : m_Clipboard)
		{
			Entity entity = GetScene().Instantiate(*copy.Content, parent);
			// Below another parent, the same values would be another place in the world.
			if (copy.Parent != parentId)
				entity.SetWorldTransform(copy.ParentPlace * entity.GetTransform().GetMatrix());
			entities.push_back(entity);
		}
		ClearSelection();
		for (const Entity entity : entities)
			AddToSelection(entity);
		Commit(DescribeEntities("Paste", entities));
	}

	// ---- Play ---------------------------------------------------------------------------------

	void Document::Play()
	{
		if (IsPlaying())
			return;
		FinishChange();
		m_PlayedScene = m_Scene->Copy();
		m_PlayState = PlayState::Playing;
		Audio::Reset(); // The game starts as if it were a program of its own.
	}

	void Document::Stop()
	{
		if (!IsPlaying())
			return;
		FinishChange(); // Materials can change while playing.
		m_PlayedScene.reset();
		Audio::Reset();
		m_PlayState = PlayState::Stopped;
		m_IsStepping = false;
		ForgetMissingEntities();
	}

	void Document::SetPaused(bool isPaused)
	{
		if (!IsPlaying() || isPaused == (m_PlayState == PlayState::Paused))
			return;
		m_PlayState = isPaused ? PlayState::Paused : PlayState::Playing;
		// The game may have paused some of its sounds itself.
		for (const SoundGroup group : { SoundGroup::Effects, SoundGroup::Music })
		{
			bool& wasPaused = m_WereSoundsPaused[static_cast<size_t>(group)];
			if (isPaused)
				wasPaused = Audio::IsPaused(group);
			Audio::SetPaused(group, isPaused || wasPaused);
		}
	}

	void Document::Step()
	{
		m_IsStepping = m_PlayState == PlayState::Paused;
	}

	void Document::FixedUpdate(Timestep step)
	{
		// The fixed update comes last here. Then the picture shows where things are after it.
		if (std::exchange(m_IsStepping, false))
			m_PlayedScene->Update(step);
		else if (m_PlayState != PlayState::Playing)
			return;
		m_PlayedScene->FixedUpdate(step);
	}

	void Document::Update(Timestep timestep)
	{
		if (m_PlayState == PlayState::Playing)
			m_PlayedScene->Update(timestep);
	}

}
