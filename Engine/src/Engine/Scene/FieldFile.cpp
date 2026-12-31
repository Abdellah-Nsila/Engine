// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Scene/FieldFile.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/Scene/FieldYaml.h"

namespace Engine
{

	std::string WriteFields(const FieldFunction& visitFields)
	{
		YAML::Emitter output;
		output << YAML::BeginMap;
		YamlWriter writer(output);
		visitFields(writer);
		output << YAML::EndMap;
		return std::string(output.c_str(), output.size()) + "\n";
	}

	bool ReadFields(const std::string& text, std::string_view name, const FieldFunction& visitFields)
	{
		try
		{
			const YAML::Node map = YAML::Load(text);
			if (!map.IsMap())
			{
				ENGINE_CORE_ERROR("'{}' has no list of names and values.", name);
				return false;
			}
			YamlReader reader(map, std::string(name));
			visitFields(reader);
			reader.ReportUnknown();
			return true;
		}
		catch (const YAML::Exception& exception)
		{
			ENGINE_CORE_ERROR("'{}' is damaged: {}", name, exception.what());
			return false;
		}
	}

	bool SaveFields(const std::filesystem::path& path, const FieldFunction& visitFields)
	{
		return FileSystem::WriteText(path, WriteFields(visitFields));
	}

	bool LoadFields(const std::filesystem::path& path, const FieldFunction& visitFields)
	{
		const std::optional<std::string> text = FileSystem::ReadText(path);
		return text && ReadFields(*text, path.filename().string(), visitFields);
	}

}
