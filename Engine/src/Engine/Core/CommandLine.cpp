// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/CommandLine.h"
#include "Engine/Core/Log.h"

#include <charconv>

namespace Engine
{

	CommandLine::CommandLine(int argc, const char* const* argv)
	{
		// The first argument is the path of the program itself.
		for (int i = 1; i < argc; i++)
			m_Arguments.emplace_back(argv[i]);
	}

	bool CommandLine::Has(std::string_view name) const
	{
		return std::ranges::find(m_Arguments, name) != m_Arguments.end();
	}

	std::optional<std::string_view> CommandLine::GetValue(std::string_view name) const
	{
		auto it = std::ranges::find(m_Arguments, name);
		if (it == m_Arguments.end() || ++it == m_Arguments.end() || it->starts_with("--"))
			return std::nullopt;
		return *it;
	}

	int CommandLine::GetInt(std::string_view name, int fallback) const
	{
		if (!Has(name))
			return fallback;
		const std::string_view text = GetValue(name).value_or("");

		int value = 0;
		const char* end = text.data() + text.size();
		auto [last, error] = std::from_chars(text.data(), end, value);
		if (error != std::errc() || last != end)
		{
			ENGINE_CORE_WARN("{} needs a whole number, not '{}'. Using {}.", name, text, fallback);
			return fallback;
		}
		return value;
	}

}
