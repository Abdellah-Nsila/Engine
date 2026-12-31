// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Panels/InspectorPanel.h"
#include "ColliderLines.h"
#include "EntityTemplates.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

#include <Engine/Scene/UnknownComponents.h>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <system_error>
#include <utility>

using namespace Engine;

namespace Editor
{

	InspectorPanel::InspectorPanel(Document& document, EditorActions& actions, Thumbnails& thumbnails)
		: m_Document(document), m_Actions(actions), m_Thumbnails(thumbnails)
	{
	}

	void InspectorPanel::Draw(bool& isOpen)
	{
		if (ImGui::Begin(Name, &isOpen, ImGuiWindowFlags_NoFocusOnAppearing))
		{
			const Entity entity = m_Document.GetSelected();
			const AssetHandle asset = m_Document.GetSelectedAsset();
			const UUID id = entity ? entity.GetId() : asset.Id;
			if (id != m_ShownId)
			{
				m_ShownId = id;
				m_Fields.ForgetAngles();
				ImGui::SetScrollY(0.0f);
			}
			m_Fields.SetScene(&m_Document.GetScene());
			// Fields of different things must not share the state of their widgets.
			ImGui::PushID(std::to_string(id.GetValue()).c_str());
			if (entity)
				DrawEntity(entity);
			else if (asset.IsValid())
				DrawAsset(asset);
			else
				DrawSceneSettings();
			ImGui::PopID();
		}
		ImGui::End();
		if (m_Action)
			std::exchange(m_Action, nullptr)();
	}

	bool InspectorPanel::DrawSection(const char* icon, const std::string& name, const std::function<void()>& drawMenu)
	{
		const ThemeColors& colors = Theme::GetColors();
		const float rightEnd = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
		ImGui::PushStyleColor(ImGuiCol_Header, colors.Field);
		const bool isOpen = ImGui::CollapsingHeader(
			std::format("{}  {}###{}", icon, name, name).c_str(),
			ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
		ImGui::PopStyleColor();
		if (drawMenu)
		{
			const std::string menuName = name + " menu";
			ImGui::OpenPopupOnItemClick(menuName.c_str(), ImGuiPopupFlags_MouseButtonRight);
			ImGui::SameLine(rightEnd - ImGui::GetFrameHeight());
			if (Widgets::IconButton(Icon::Menu, ("Options of " + name).c_str()))
				ImGui::OpenPopup(menuName.c_str());
			if (ImGui::BeginPopup(menuName.c_str()))
			{
				drawMenu();
				ImGui::EndPopup();
			}
		}
		return isOpen;
	}

	// ---- Entities -----------------------------------------------------------------------------

	void InspectorPanel::DrawEntity(Entity entity)
	{
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Widgets::GetIcon(entity));
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		std::string name = entity.GetName();
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::InputText("##Name", &name) && !name.empty())
		{
			entity.SetName(name);
			m_Document.Change("Rename an entity");
		}
		const size_t count = m_Document.GetSelection().size();
		if (count > 1)
			Widgets::TextDim(std::format("{} entities are selected. This is the last one.", count).c_str());

		for (const Scope<ComponentType>& type : ComponentRegistry::GetTypes())
		{
			if (type->VisitFields && type->Has(entity))
				DrawComponent(entity, *type);
		}
		DrawUnknownComponents(entity);
		ImGui::Spacing();
		DrawAddComponent(entity);
	}

	void InspectorPanel::DrawComponent(Entity entity, const ComponentType& type)
	{
		const std::string name = Widgets::ToReadable(type.Name);
		const auto drawMenu = [&]
		{
			if (ImGui::MenuItem(std::format("{}  Reset", Icon::Reset).c_str(), nullptr, false, type.Add != nullptr))
				m_Action = [this, entity, &type, name]
				{
					type.Add(entity);
					m_Document.Commit("Reset " + name);
				};
			// Every entity needs a place.
			const bool canRemove = type.Name != "Transform";
			if (ImGui::MenuItem(std::format("{}  Remove", Icon::Delete).c_str(), nullptr, false, canRemove))
				m_Action = [this, entity, &type, name]
				{
					type.Remove(entity);
					m_Document.Commit("Remove " + name);
				};
		};
		if (!DrawSection(Widgets::GetComponentIcon(type.Name), name, drawMenu))
			return;
		ImGui::PushID(type.Name.c_str());
		if (Widgets::BeginFields("Fields"))
		{
			type.VisitFields(entity, m_Fields);
			Widgets::EndFields();
		}
		ImGui::PopID();
		if (const std::string field = m_Fields.TakeChange(); !field.empty())
			m_Document.Change(std::format("Change {} of {}", field, entity.GetName()));
	}

	void InspectorPanel::DrawUnknownComponents(Entity entity)
	{
		const auto* unknown = entity.TryGet<UnknownComponents>();
		if (!unknown)
			return;
		for (const auto& [name, text] : unknown->Items)
		{
			if (!DrawSection(Icon::Component, name, nullptr))
				continue;
			ImGui::PushTextWrapPos(0.0f);
			Widgets::TextDim("This component belongs to a game that this editor does not know. It stays in the file.");
			ImGui::PopTextWrapPos();
		}
	}

	void InspectorPanel::DrawAddComponent(Entity entity)
	{
		const std::string label = std::format("{}  Add a component###Add a component", Icon::Add);
		if (ImGui::Button(label.c_str(), { -FLT_MIN, 0.0f }))
		{
			m_Search.clear();
			ImGui::OpenPopup("Components");
		}
		const ImVec2 min = ImGui::GetItemRectMin();
		const ImVec2 max = ImGui::GetItemRectMax();
		ImGui::SetNextWindowPos({ min.x, max.y + Theme::Scaled(2.0f) }, ImGuiCond_Appearing);
		ImGui::SetNextWindowSize({ std::max(max.x - min.x, Theme::Scaled(220.0f)), Theme::Scaled(280.0f) });
		if (!ImGui::BeginPopup("Components", ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove))
			return;
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		Widgets::SearchField("Search", m_Search);
		ImGui::BeginChild("Types");
		int shown = 0;
		for (const Scope<ComponentType>& type : ComponentRegistry::GetTypes())
		{
			const std::string name = Widgets::ToReadable(type->Name);
			if (!type->Add || !type->VisitFields || type->Has(entity) || !Widgets::MatchesSearch(name, m_Search))
				continue;
			// Enter takes the first one.
			const bool isTaken = shown == 0 && !m_Search.empty() && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
			if (ImGui::Selectable(std::format("{}  {}", Widgets::GetComponentIcon(type->Name), name).c_str()) ||
				isTaken)
			{
				m_Action = [this, entity, &type = *type, name]
				{
					AddComponent(entity, type);
					m_Document.Commit("Add " + name);
				};
				ImGui::CloseCurrentPopup();
			}
			shown++;
		}
		if (shown == 0)
			Widgets::TextDim("Nothing found");
		ImGui::EndChild();
		ImGui::EndPopup();
	}

	// ---- The scene ----------------------------------------------------------------------------

	void InspectorPanel::DrawSceneSettings()
	{
		Scene& scene = m_Document.GetScene();
		ImGui::AlignTextToFramePadding();
		Widgets::ShortText(std::format("{}  {}", Icon::Scene, m_Document.GetTitle()), ImGui::GetContentRegionAvail().x);
		const size_t count = scene.GetEntityCount();
		Widgets::TextDim(count == 1 ? "1 entity" : std::format("{} entities", count).c_str());
		if (DrawSection(Icon::Sky, "Sky and image", nullptr) && Widgets::BeginFields("Fields"))
		{
			scene.Settings.VisitFields(m_Fields);
			Widgets::EndFields();
			if (const std::string field = m_Fields.TakeChange(); !field.empty())
				m_Document.Change("Change " + field);
		}
		ImGui::Spacing();
		ImGui::PushTextWrapPos(0.0f);
		Widgets::TextDim("Select an entity or a file to see its values here.");
		ImGui::PopTextWrapPos();
	}

	// ---- Files --------------------------------------------------------------------------------

	void InspectorPanel::DrawAsset(AssetHandle asset)
	{
		const std::string& name = AssetManager::GetName(asset);
		const AssetType type = AssetManager::GetType(name);
		ImGui::AlignTextToFramePadding();
		Widgets::ShortText(
			std::format("{}  {}", Widgets::GetIcon(type), Widgets::GetShortName(name)),
			ImGui::GetContentRegionAvail().x);

		std::error_code error;
		const std::filesystem::path path = AssetManager::GetPath(asset);
		const auto time = std::filesystem::last_write_time(path, error);
		if (error)
		{
			Widgets::TextDim("This file does not exist any more.");
			return;
		}
		if (const Ref<Texture> picture = m_Thumbnails.Get(name, time.time_since_epoch().count()))
		{
			const float size = std::min(ImGui::GetContentRegionAvail().x, Theme::Scaled(160.0f));
			const auto width = static_cast<float>(picture->GetWidth());
			const auto height = static_cast<float>(picture->GetHeight());
			const float scale = size / std::max(width, height);
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (ImGui::GetContentRegionAvail().x - width * scale) * 0.5f);
			ImGui::Image(static_cast<ImTextureID>(picture->GetNativeHandle()), { width * scale, height * scale });
		}

		const std::string kilobytes = std::format("{} KB", (std::filesystem::file_size(path, error) + 1023) / 1024);
		if (type == AssetType::Material)
		{
			if (const MaterialFile* file = AssetManager::GetMaterialFile(asset))
				DrawMaterial(asset, *file);
			return;
		}
		Widgets::TextDim(kilobytes.c_str());
		const bool isLevel = name.ends_with(SceneSerializer::FileExtension);
		if (isLevel && Widgets::MainButton("Open", { -FLT_MIN, 0.0f }))
			m_Action = [this, name] { m_Actions.OpenScene(name); };
		if (type == AssetType::Sound)
			DrawSound(asset);
		if (CanBePlaced(type) && ImGui::Button("Add to the scene", { -FLT_MIN, 0.0f }))
			m_Action = [this, asset] { m_Actions.AddAsset(asset, {}); };
	}

	void InspectorPanel::DrawSound(AssetHandle asset)
	{
		const Ref<Sound> sound = AssetManager::Get<Sound>(asset);
		if (!sound)
		{
			Widgets::TextDim(AssetManager::GetState(asset) == AssetState::Failed ? "This file is damaged." : "Loading");
			return;
		}
		const int seconds = static_cast<int>(sound->GetSeconds());
		const std::string length = seconds < 60 ? std::format("{:.1f} seconds", sound->GetSeconds())
												: std::format("{}:{:02} minutes", seconds / 60, seconds % 60);
		Widgets::TextDim(std::format("{}, {}", length, sound->GetChannels() == 1 ? "mono" : "stereo").c_str());
		const bool isPlaying = m_Actions.IsSoundPlaying(asset);
		const std::string label =
			isPlaying ? std::format("{}  Stop###Try", Icon::Stop) : std::format("{}  Play###Try", Icon::Play);
		if (ImGui::Button(label.c_str(), { -FLT_MIN, 0.0f }))
			m_Actions.ToggleSound(asset);
	}

	void InspectorPanel::DrawMaterial(AssetHandle asset, const MaterialFile& file)
	{
		if (!Widgets::BeginFields("Fields"))
			return;
		MaterialFile values = file;
		values.VisitFields(m_Fields);
		Widgets::EndFields();
		if (m_Fields.TakeChange().empty())
			return;
		m_Document.ChangeMaterial(asset, values);
	}

}
