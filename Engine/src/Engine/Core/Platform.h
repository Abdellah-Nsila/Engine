// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstdint>
#include <filesystem>
#include <string_view>

// What every operating system does in its own way.
namespace Engine::Platform
{

	// The path of the running program.
	[[nodiscard]] std::filesystem::path GetExecutablePath();

	// The folder for the settings and saved games of one program. It may not exist yet, and saving a
	// file creates it. Empty if the user has no home folder.
	[[nodiscard]] std::filesystem::path GetSettingsDirectory(std::string_view program);

	// The main memory that the program uses, in bytes.
	[[nodiscard]] uint64_t GetMemoryUsage();

}
