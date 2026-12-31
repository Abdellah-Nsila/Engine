// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/ShaderPreprocessor.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"

namespace Engine
{

	namespace
	{

		class Preprocessor
		{
			public:
				explicit Preprocessor(ShaderFile& result) : m_Result(result) {}

				bool AddMainFile(const std::filesystem::path& path);

				// Code of the shared part and the stages
				std::string Shared;
				std::string Vertex;
				std::string Fragment;

			private:
				// Adds the lines of a file to the current part.
				bool AddFile(const std::filesystem::path& path);
				bool AddInclude(std::string_view line, const std::filesystem::path& path, size_t lineNumber);
				bool StartStage(std::string_view line, const std::filesystem::path& path, size_t lineNumber);
				size_t GetFileIndex(const std::filesystem::path& path);
				void Watch(const std::filesystem::path& path);

				ShaderFile& m_Result;
				std::string* m_Current = &Shared;
				std::vector<std::filesystem::path> m_Files; // The number of a file is its place here.
				std::vector<std::filesystem::path> m_OpenFiles; // The file that is read and the ones that include it
		};

		std::string_view Trim(std::string_view text)
		{
			const size_t first = text.find_first_not_of(" \t\r");
			if (first == std::string_view::npos)
				return {};
			return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
		}

		void Preprocessor::Watch(const std::filesystem::path& path)
		{
			if (std::ranges::find(m_Result.Inputs, path, &ShaderFile::Input::Path) == m_Result.Inputs.end())
				m_Result.Inputs.push_back({ path, GetFileTime(path) });
		}

		size_t Preprocessor::GetFileIndex(const std::filesystem::path& path)
		{
			const auto found = std::ranges::find(m_Files, path);
			if (found != m_Files.end())
				return static_cast<size_t>(found - m_Files.begin());
			m_Files.push_back(path);
			m_Result.Source.Files.push_back(path.filename().string());
			return m_Files.size() - 1;
		}

		bool Preprocessor::AddMainFile(const std::filesystem::path& path)
		{
			Watch(path);
			return AddFile(path);
		}

		bool Preprocessor::AddFile(const std::filesystem::path& path)
		{
			const size_t index = GetFileIndex(path);
			const std::optional<std::string> text = FileSystem::ReadText(path);
			if (!text)
				return false;

			m_OpenFiles.push_back(path);
			bool success = true;
			size_t number = 0;
			// Tells the compiler the file and the line, so its messages name the right place.
			const auto markLine = [&] { *m_Current += std::format("#line {} {}\n", number + 1, index); };
			markLine();
			for (const auto part : std::views::split(*text, '\n'))
			{
				number++;
				const std::string_view line(part.begin(), part.end());
				const std::string_view trimmed = Trim(line);
				if (trimmed.starts_with("#include"))
				{
					success &= AddInclude(trimmed, path, number);
					markLine();
				}
				else if (trimmed.starts_with("#type"))
				{
					success &= StartStage(trimmed, path, number);
					markLine();
				}
				else
					m_Current->append(line).append("\n");
			}
			m_OpenFiles.pop_back();
			return success;
		}

		bool Preprocessor::AddInclude(std::string_view line, const std::filesystem::path& path, size_t lineNumber)
		{
			const size_t open = line.find('"');
			const size_t close = line.rfind('"');
			if (open == close)
			{
				ENGINE_CORE_ERROR("{}:{}: Write #include \"file.glsl\".", path.string(), lineNumber);
				return false;
			}

			const std::filesystem::path name = line.substr(open + 1, close - open - 1);
			std::error_code error;
			std::filesystem::path included = (path.parent_path() / name).lexically_normal();
			Watch(included);
			if (!std::filesystem::exists(included, error))
			{
				included = FileSystem::GetAssetPath(name).lexically_normal();
				Watch(included);
			}
			if (std::ranges::find(m_OpenFiles, included) != m_OpenFiles.end())
				return true; // Two files that include each other

			// The compiler must decide what is used, because an include can be inside an #ifdef.
			const std::string guard = std::format("ENGINE_INCLUDED_{}", GetFileIndex(included));
			*m_Current += std::format("#ifndef {0}\n#define {0}\n", guard);
			const bool success = AddFile(included);
			*m_Current += "#endif\n";
			return success;
		}

		bool Preprocessor::StartStage(std::string_view line, const std::filesystem::path& path, size_t lineNumber)
		{
			if (m_OpenFiles.size() > 1)
			{
				ENGINE_CORE_ERROR("{}:{}: An included file cannot start a stage.", path.string(), lineNumber);
				return false;
			}

			const std::string_view type = Trim(line.substr(std::string_view("#type").size()));
			if (type == "vertex")
				m_Current = &Vertex;
			else if (type == "fragment")
				m_Current = &Fragment;
			else
			{
				ENGINE_CORE_ERROR(
					"{}:{}: '{}' is not a stage. Use vertex or fragment.", path.string(), lineNumber, type);
				return false;
			}
			return true;
		}

	}

	ShaderFile LoadShaderFile(
		const std::filesystem::path& path, std::string_view name, std::span<const std::string> defines)
	{
		ShaderFile result;
		result.Source.Name = name;

		Preprocessor preprocessor(result);
		result.IsComplete = preprocessor.AddMainFile(path.lexically_normal());
		if (result.IsComplete && preprocessor.Vertex.empty())
		{
			ENGINE_CORE_ERROR("{}: The line '#type vertex' is missing.", path.string());
			result.IsComplete = false;
		}
		if (!result.IsComplete)
			return result;

		std::string header;
		for (const std::string& define : defines)
			header += std::format("#define {}\n", define);
		header += preprocessor.Shared;

		result.Source.Vertex = header + preprocessor.Vertex;
		if (!preprocessor.Fragment.empty())
			result.Source.Fragment = header + preprocessor.Fragment;
		return result;
	}

	std::filesystem::file_time_type GetFileTime(const std::filesystem::path& path)
	{
		std::error_code error;
		const auto time = std::filesystem::last_write_time(path, error);
		return error ? std::filesystem::file_time_type::min() : time;
	}

}
