// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Scene/SceneSerializer.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/Debug/Profile.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/FieldYaml.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/UnknownComponents.h"

namespace Engine
{

	namespace
	{

		constexpr int FileVersion = 1;

		void WriteEntity(YAML::Emitter& output, Entity entity)
		{
			output << YAML::BeginMap;
			output << YAML::Key << "Id" << YAML::Value << entity.GetId().GetValue();
			output << YAML::Key << "Name" << YAML::Value << YAML::DoubleQuoted << entity.GetName();
			if (const Entity parent = entity.GetParent())
				output << YAML::Key << "Parent" << YAML::Value << parent.GetId().GetValue();
			output << YAML::Key << "Components" << YAML::Value << YAML::BeginMap;
			YamlWriter writer(output);
			for (const Scope<ComponentType>& type : ComponentRegistry::GetTypes())
			{
				if (!type->VisitFields || !type->Has(entity))
					continue;
				output << YAML::Key << type->Name << YAML::Value << YAML::BeginMap;
				type->VisitFields(entity, writer);
				output << YAML::EndMap;
			}
			if (const auto* unknown = entity.TryGet<UnknownComponents>())
			{
				for (const auto& [name, text] : unknown->Items)
					output << YAML::Key << name << YAML::Value << YAML::Load(text);
			}
			output << YAML::EndMap << YAML::EndMap;
		}

		void WriteTree(YAML::Emitter& output, EntityRange entities)
		{
			for (const Entity entity : entities)
			{
				WriteEntity(output, entity);
				WriteTree(output, entity.GetChildren());
			}
		}

		UUID ReadId(const YAML::Node& map, const char* name)
		{
			const YAML::Node node = map[name];
			uint64_t id = 0;
			return node.IsDefined() && node.IsScalar() && TextToNumber(node.Scalar(), id) ? UUID(id) : UUID::Null();
		}

		void ReadComponents(const YAML::Node& components, Entity entity)
		{
			if (!components.IsDefined() || !components.IsMap())
				return;
			for (const auto& item : components)
			{
				const std::string& name = item.first.Scalar();
				const ComponentType* type = ComponentRegistry::Find(name);
				if (!type || !type->VisitFields || !type->Add)
				{
					ENGINE_CORE_WARN(
						"'{}' has the unknown component '{}'. If it belongs to your game, register it before "
						"loading the scene.",
						entity.GetName(), name);
					UnknownComponents* unknown = entity.TryGet<UnknownComponents>();
					(unknown ? *unknown : entity.Add<UnknownComponents>())
						.Items.emplace_back(name, YAML::Dump(item.second));
					continue;
				}
				if (!type->Has(entity))
					type->Add(entity);
				YamlReader reader(item.second, std::format("{} of '{}'", name, entity.GetName()));
				if (item.second.IsMap())
					type->VisitFields(entity, reader);
				reader.ReportUnknown();
			}
		}

		Scope<Scene> ReadScene(const YAML::Node& root, std::string_view fileName)
		{
			if (!root.IsMap() || !root["Scene"].IsDefined() || !root["Entities"].IsDefined())
			{
				ENGINE_CORE_ERROR("'{}' is not a scene.", fileName);
				return nullptr;
			}
			int version = 0;
			if (!root["Version"].IsDefined() || !TextToNumber(root["Version"].Scalar(), version) || version < 1)
			{
				ENGINE_CORE_ERROR("The scene '{}' has no version.", fileName);
				return nullptr;
			}
			if (version > FileVersion)
			{
				ENGINE_CORE_ERROR("The scene '{}' was saved by a newer version of the engine.", fileName);
				return nullptr;
			}

			Scope<Scene> scene = CreateScope<Scene>(root["Scene"].Scalar());
			if (const YAML::Node settings = root["Settings"]; settings.IsDefined() && settings.IsMap())
			{
				YamlReader reader(settings, std::format("The settings of '{}'", fileName));
				scene->Settings.VisitFields(reader);
				reader.ReportUnknown();
			}

			// A parent can come later in the file than its child, so connect them at the end.
			std::vector<std::pair<Entity, UUID>> parents;
			for (const YAML::Node& item : root["Entities"])
			{
				if (!item.IsMap())
				{
					ENGINE_CORE_WARN("'{}' contains an entity that is damaged. It is ignored.", fileName);
					continue;
				}
				const YAML::Node name = item["Name"];
				const std::string text = name.IsDefined() && name.IsScalar() ? name.Scalar() : "Entity";
				const Entity entity = scene->CreateEntity(ReadId(item, "Id"), text);
				if (item["Parent"].IsDefined())
					parents.emplace_back(entity, ReadId(item, "Parent"));
				ReadComponents(item["Components"], entity);
			}
			for (auto& [entity, parentId] : parents)
			{
				const Entity parent = scene->FindEntity(parentId);
				const TransformComponent transform = entity.GetTransform();
				if (!parent)
					ENGINE_CORE_WARN("The parent of '{}' is missing in '{}'.", entity.GetName(), fileName);
				else if (entity.SetParent(parent))
					entity.GetTransform() = transform; // The file already has the place in the parent.
			}
			return scene;
		}

	}

	std::string SceneSerializer::ToText(const Scene& scene)
	{
		ENGINE_PROFILE_FUNCTION();
		// Entities give write access, but writing a file only reads them.
		Scene& source = const_cast<Scene&>(scene);
		YAML::Emitter output;
		output << YAML::BeginMap;
		output << YAML::Key << "Scene" << YAML::Value << YAML::DoubleQuoted << scene.Name;
		output << YAML::Key << "Version" << YAML::Value << FileVersion;
		output << YAML::Key << "Settings" << YAML::Value << YAML::BeginMap;
		YamlWriter writer(output);
		source.Settings.VisitFields(writer);
		output << YAML::EndMap;
		output << YAML::Key << "Entities" << YAML::Value;
		if (source.GetEntityCount() == 0)
			output << YAML::Flow;
		output << YAML::BeginSeq;
		WriteTree(output, source.GetRootEntities());
		output << YAML::EndSeq << YAML::EndMap;
		return std::string(output.c_str(), output.size()) + "\n";
	}

	Scope<Scene> SceneSerializer::FromText(const std::string& text, std::string_view name)
	{
		ENGINE_PROFILE_FUNCTION();
		try
		{
			return ReadScene(YAML::Load(text), name);
		}
		catch (const YAML::Exception& exception)
		{
			ENGINE_CORE_ERROR("The scene '{}' is damaged: {}", name, exception.what());
			return nullptr;
		}
	}

	void SceneSerializer::ReadProperties(const std::string& json, Entity entity)
	{
		try
		{
			YAML::Node components(YAML::NodeType::Map);
			for (const auto& item : YAML::Load(json))
			{
				const std::string& name = item.first.Scalar();
				const size_t dot = name.find('.');
				const std::string component = name.substr(0, dot);
				// Add-ons for Blender leave properties of their own.
				if (!ComponentRegistry::Find(component))
					continue;
				if (dot != std::string::npos)
					components[component][name.substr(dot + 1)] = item.second;
				else if (!components[component].IsDefined() || !components[component].IsMap())
					components[component] = item.second.IsMap() ? item.second : YAML::Node(YAML::NodeType::Map);
			}
			ReadComponents(components, entity);
		}
		catch (const YAML::Exception& exception)
		{
			ENGINE_CORE_WARN("The properties of '{}' are damaged: {}", entity.GetName(), exception.what());
		}
	}

	bool SceneSerializer::Save(const Scene& scene, const std::filesystem::path& path)
	{
		return FileSystem::WriteText(path, ToText(scene));
	}

	Scope<Scene> SceneSerializer::Load(const std::filesystem::path& path)
	{
		const std::optional<std::string> text = FileSystem::ReadText(path);
		return text ? FromText(*text, path.filename().string()) : nullptr;
	}

}
