// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Platform.h"

#ifdef ENGINE_PLATFORM_LINUX

	#include <cstdlib>
	#include <fstream>
	#include <unistd.h>

namespace Engine::Platform
{

	std::filesystem::path GetExecutablePath()
	{
		std::error_code error;
		return std::filesystem::read_symlink("/proc/self/exe", error);
	}

	std::filesystem::path GetSettingsDirectory(std::string_view program)
	{
		// The rule of all Linux desktops: XDG Base Directory Specification
		const char* const settings = std::getenv("XDG_CONFIG_HOME");
		if (settings && std::filesystem::path(settings).is_absolute())
			return std::filesystem::path(settings) / program;
		const char* const home = std::getenv("HOME");
		return home && *home ? std::filesystem::path(home) / ".config" / program : std::filesystem::path();
	}

	uint64_t GetMemoryUsage()
	{
		// The second number is the memory in use, counted in pages.
		std::ifstream file("/proc/self/statm");
		uint64_t reserved = 0;
		uint64_t used = 0;
		file >> reserved >> used;
		return used * static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
	}

}

#endif
