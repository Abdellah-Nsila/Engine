#include "enginepch.h"
#include "Engine/Core/Platform.h"

#ifdef ENGINE_PLATFORM_LINUX

	#include <fstream>
	#include <unistd.h>

namespace Engine::Platform
{

	std::filesystem::path GetExecutablePath()
	{
		std::error_code error;
		return std::filesystem::read_symlink("/proc/self/exe", error);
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
