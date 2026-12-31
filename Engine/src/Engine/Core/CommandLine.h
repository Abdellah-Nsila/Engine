// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Engine
{

	// The arguments given to the program: --flag, or --name value.
	class CommandLine
	{
		public:
			CommandLine() = default;
			CommandLine(int argc, const char* const* argv);

			[[nodiscard]] bool Has(std::string_view name) const;

			// The word after the name. Empty if the name is missing or has no value.
			[[nodiscard]] std::optional<std::string_view> GetValue(std::string_view name) const;

			// Returns the fallback, with a warning, if the value is not a whole number.
			[[nodiscard]] int GetInt(std::string_view name, int fallback) const;

		private:
			std::vector<std::string> m_Arguments;
	};

}
