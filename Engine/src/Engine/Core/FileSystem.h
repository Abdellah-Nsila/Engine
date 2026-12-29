#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Engine::FileSystem
{

	// Reads a whole file. Returns nothing, with a message in the log, if that fails.
	[[nodiscard]] std::optional<std::string> ReadText(const std::filesystem::path& path);
	[[nodiscard]] std::optional<std::vector<std::byte>> ReadBinary(const std::filesystem::path& path);

	// Creates missing folders. The old file stays intact if writing the new one fails.
	bool WriteText(const std::filesystem::path& path, std::string_view text);
	bool WriteBinary(const std::filesystem::path& path, std::span<const std::byte> data);

}
