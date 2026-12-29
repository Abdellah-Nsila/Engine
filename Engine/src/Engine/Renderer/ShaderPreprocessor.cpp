#include "enginepch.h"
#include "Engine/Renderer/ShaderPreprocessor.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"

namespace Engine
{

	namespace
	{

		struct Stage
		{
				std::string Code;
				std::vector<size_t> Included; // Indices into ShaderFile::Files
		};

		class Preprocessor
		{
			public:
				explicit Preprocessor(ShaderFile& result) : m_Result(result) {}

				// Adds a file to the shared part and the stages. Only the main file can change the stage.
				bool AddFile(const std::filesystem::path& path, Stage*& stage, bool isMainFile);

				Stage Shared;
				Stage Vertex;
				Stage Fragment;

			private:
				bool AddInclude(
					std::string_view line, const std::filesystem::path& path, size_t lineNumber, Stage*& stage);
				bool StartStage(
					std::string_view line, const std::filesystem::path& path, size_t lineNumber, Stage*& stage);
				size_t GetFileIndex(const std::filesystem::path& path);

				ShaderFile& m_Result;
		};

		std::string_view Trim(std::string_view text)
		{
			const size_t first = text.find_first_not_of(" \t\r");
			if (first == std::string_view::npos)
				return {};
			return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
		}

		size_t Preprocessor::GetFileIndex(const std::filesystem::path& path)
		{
			const auto found = std::ranges::find(m_Result.Files, path);
			if (found != m_Result.Files.end())
				return static_cast<size_t>(found - m_Result.Files.begin());
			m_Result.Files.push_back(path);
			m_Result.Source.Files.push_back(path.filename().string());
			return m_Result.Files.size() - 1;
		}

		bool Preprocessor::AddFile(const std::filesystem::path& path, Stage*& stage, bool isMainFile)
		{
			const size_t index = GetFileIndex(path);
			const auto hasFile = [index](const Stage& part)
			{ return std::ranges::find(part.Included, index) != part.Included.end(); };
			if (hasFile(*stage) || hasFile(Shared))
				return true;
			stage->Included.push_back(index);

			const std::optional<std::string> text = FileSystem::ReadText(path);
			if (!text)
				return false;

			bool success = true;
			size_t number = 0;
			// Tells the compiler the file and the line, so its messages name the right place.
			const auto markLine = [&] { stage->Code += std::format("#line {} {}\n", number + 1, index); };
			markLine();
			for (const auto part : std::views::split(*text, '\n'))
			{
				number++;
				const std::string_view line(part.begin(), part.end());
				const std::string_view trimmed = Trim(line);
				if (trimmed.starts_with("#include"))
				{
					success &= AddInclude(trimmed, path, number, stage);
					markLine();
				}
				else if (trimmed.starts_with("#type"))
				{
					if (!isMainFile)
					{
						ENGINE_CORE_ERROR("{}:{}: An included file cannot start a stage.", path.string(), number);
						return false;
					}
					success &= StartStage(trimmed, path, number, stage);
					markLine();
				}
				else
					stage->Code.append(line).append("\n");
			}
			return success;
		}

		bool Preprocessor::AddInclude(
			std::string_view line, const std::filesystem::path& path, size_t lineNumber, Stage*& stage)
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
			if (!std::filesystem::exists(included, error))
				included = FileSystem::GetAssetPath(name).lexically_normal();
			return AddFile(included, stage, false);
		}

		bool Preprocessor::StartStage(
			std::string_view line, const std::filesystem::path& path, size_t lineNumber, Stage*& stage)
		{
			const std::string_view type = Trim(line.substr(std::string_view("#type").size()));
			if (type == "vertex")
				stage = &Vertex;
			else if (type == "fragment")
				stage = &Fragment;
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
		Stage* stage = &preprocessor.Shared;
		result.IsComplete = preprocessor.AddFile(path.lexically_normal(), stage, true);
		if (result.IsComplete && preprocessor.Vertex.Code.empty())
		{
			ENGINE_CORE_ERROR("{}: The line '#type vertex' is missing.", path.string());
			result.IsComplete = false;
		}
		if (!result.IsComplete)
			return result;

		std::string header;
		for (const std::string& define : defines)
			header += std::format("#define {}\n", define);
		header += preprocessor.Shared.Code;

		result.Source.Vertex = header + preprocessor.Vertex.Code;
		if (!preprocessor.Fragment.Code.empty())
			result.Source.Fragment = header + preprocessor.Fragment.Code;
		return result;
	}

}
