// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/Core/Platform.h"

#include <fstream>

namespace Engine::FileSystem
{

	static std::filesystem::path s_OtherAssetDirectory;

	void SetAssetDirectory(const std::filesystem::path& directory)
	{
		s_OtherAssetDirectory = directory;
	}

	const std::filesystem::path& GetAssetDirectory()
	{
		if (!s_OtherAssetDirectory.empty())
			return s_OtherAssetDirectory;
		static const std::filesystem::path s_Directory = []
		{
			std::filesystem::path directory = Platform::GetExecutablePath().parent_path() / "assets";
#ifdef ENGINE_ASSET_DIRECTORY
			std::error_code error;
			if (!std::filesystem::is_directory(directory, error))
				directory = ENGINE_ASSET_DIRECTORY;
#endif
			return directory;
		}();
		return s_Directory;
	}

	std::filesystem::path GetAssetPath(const std::filesystem::path& path)
	{
		return GetAssetDirectory() / path;
	}

	template <typename Container>
	static std::optional<Container> ReadFile(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary | std::ios::ate);
		std::error_code error;
		if (!file || std::filesystem::is_directory(path, error))
		{
			ENGINE_CORE_ERROR("Could not open '{}'.", path.string());
			return std::nullopt;
		}

		const std::streamsize size = file.tellg();
		Container content;
		content.resize(static_cast<size_t>(size));
		file.seekg(0);
		if (!file.read(reinterpret_cast<char*>(content.data()), size))
		{
			ENGINE_CORE_ERROR("Could not read '{}'.", path.string());
			return std::nullopt;
		}
		return content;
	}

	std::optional<std::string> ReadText(const std::filesystem::path& path)
	{
		return ReadFile<std::string>(path);
	}

	std::optional<std::vector<std::byte>> ReadBinary(const std::filesystem::path& path)
	{
		return ReadFile<std::vector<std::byte>>(path);
	}

	bool WriteText(const std::filesystem::path& path, std::string_view text)
	{
		return WriteBinary(path, std::as_bytes(std::span(text)));
	}

	bool WriteBinary(const std::filesystem::path& path, std::span<const std::byte> data)
	{
		std::error_code error;
		if (path.has_parent_path())
			std::filesystem::create_directories(path.parent_path(), error);

		// Write to a second file and swap the names, so a crash or a full disk cannot
		// destroy the user's old file.
		std::filesystem::path temporary = path;
		temporary += ".tmp";
		{
			std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
			file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
			file.close();
			if (!file)
			{
				ENGINE_CORE_ERROR("Could not write '{}'.", path.string());
				std::filesystem::remove(temporary, error);
				return false;
			}
		}

		std::filesystem::rename(temporary, path, error);
		if (error)
		{
			ENGINE_CORE_ERROR("Could not write '{}': {}", path.string(), error.message());
			std::filesystem::remove(temporary, error);
			return false;
		}
		return true;
	}

}
