// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <filesystem>
#include <format>
#include <string_view>

#include <unistd.h>

// A folder for the files of one test. It is deleted at the end of the test.
class TemporaryFolder
{
	public:
		explicit TemporaryFolder(std::string_view name)
			: m_Path(std::filesystem::temp_directory_path() / std::format("engine-test-{}-{}", name, getpid()))
		{
			std::filesystem::remove_all(m_Path);
			std::filesystem::create_directories(m_Path);
		}
		~TemporaryFolder()
		{
			std::error_code error;
			std::filesystem::remove_all(m_Path, error);
		}

		TemporaryFolder(const TemporaryFolder&) = delete;
		TemporaryFolder& operator=(const TemporaryFolder&) = delete;

		[[nodiscard]] std::filesystem::path operator/(std::string_view file) const { return m_Path / file; }

	private:
		std::filesystem::path m_Path;
};
