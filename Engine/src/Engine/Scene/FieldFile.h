// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Scene/FieldVisitor.h"

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace Engine
{

	// Files for everything that has VisitFields, such as the settings of a game:
	//
	//   GameSettings settings;
	//   LoadFields(path, settings);
	//   SaveFields(path, settings);

	using FieldFunction = std::function<void(FieldVisitor&)>;

	[[nodiscard]] std::string WriteFields(const FieldFunction& visitFields);
	// Values that are missing or wrong stay as they are. False if the text is no YAML. The name
	// is for messages.
	bool ReadFields(const std::string& text, std::string_view name, const FieldFunction& visitFields);

	bool SaveFields(const std::filesystem::path& path, const FieldFunction& visitFields);
	bool LoadFields(const std::filesystem::path& path, const FieldFunction& visitFields);

	template <HasFields T>
	bool SaveFields(const std::filesystem::path& path, T& object)
	{
		return SaveFields(path, [&](FieldVisitor& fields) { object.VisitFields(fields); });
	}

	template <HasFields T>
	bool LoadFields(const std::filesystem::path& path, T& object)
	{
		return LoadFields(path, [&](FieldVisitor& fields) { object.VisitFields(fields); });
	}

}
