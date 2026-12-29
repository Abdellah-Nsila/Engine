#pragma once

#include <cstdint>
#include <filesystem>

// What every operating system does in its own way.
namespace Engine::Platform
{

	// The path of the running program.
	[[nodiscard]] std::filesystem::path GetExecutablePath();

	// The main memory that the program uses, in bytes.
	[[nodiscard]] uint64_t GetMemoryUsage();

}
