// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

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

	// The folder with shaders, images, sounds and models. It is "assets" next to the program,
	// or the one in the source code while the program is being developed.
	[[nodiscard]] const std::filesystem::path& GetAssetDirectory();
	// For tests and tools that work with another folder. Call it before the application starts. The
	// folder needs the files of the engine too. An empty path means the normal folder.
	void SetAssetDirectory(const std::filesystem::path& directory);
	// GetAssetPath("engine/shaders/Copy.glsl") is a file that can be opened.
	[[nodiscard]] std::filesystem::path GetAssetPath(const std::filesystem::path& path);

	// Reads a whole file. Returns nothing, with a message in the log, if that fails.
	[[nodiscard]] std::optional<std::string> ReadText(const std::filesystem::path& path);
	[[nodiscard]] std::optional<std::vector<std::byte>> ReadBinary(const std::filesystem::path& path);

	// Creates missing folders. The old file stays intact if writing the new one fails.
	bool WriteText(const std::filesystem::path& path, std::string_view text);
	bool WriteBinary(const std::filesystem::path& path, std::span<const std::byte> data);

}
