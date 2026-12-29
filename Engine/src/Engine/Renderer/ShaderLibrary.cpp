#include "enginepch.h"
#include "Engine/Renderer/ShaderLibrary.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/ShaderPreprocessor.h"

namespace Engine
{

	static std::filesystem::file_time_type GetTime(const std::filesystem::path& path)
	{
		// A missing file has the lowest time, so it counts as changed when it appears.
		std::error_code error;
		const auto time = std::filesystem::last_write_time(path, error);
		return error ? std::filesystem::file_time_type::min() : time;
	}

	void ShaderLibrary::WatchFiles(Entry& entry, const std::vector<std::filesystem::path>& files)
	{
		entry.Files.clear();
		for (const std::filesystem::path& file : files)
			entry.Files.push_back({ file, GetTime(file) });
	}

	Ref<Shader> ShaderLibrary::Load(const std::string& path, const std::vector<std::string>& defines)
	{
		for (const Entry& entry : m_Entries)
		{
			if (entry.Path == path && entry.Defines == defines)
				return entry.Program;
		}

		ENGINE_PROFILE_FUNCTION();
		std::string name = path;
		for (const std::string& define : defines)
			name += std::format(" [{}]", define);

		const ShaderFile file = LoadShaderFile(FileSystem::GetAssetPath(path), name, defines);
		Entry entry = { path, defines, Device::Get().CreateShader(file.Source), {} };
		WatchFiles(entry, file.Files);
		return m_Entries.emplace_back(std::move(entry)).Program;
	}

	int ShaderLibrary::ReloadChanged()
	{
		ENGINE_PROFILE_FUNCTION();
		int count = 0;
		for (Entry& entry : m_Entries)
		{
			const bool isChanged = std::ranges::any_of(
				entry.Files, [](const WatchedFile& file) { return GetTime(file.Path) != file.Time; });
			if (!isChanged)
				continue;

			const ShaderFile file =
				LoadShaderFile(FileSystem::GetAssetPath(entry.Path), entry.Program->GetName(), entry.Defines);
			WatchFiles(entry, file.Files);
			if (file.IsComplete && entry.Program->Compile(file.Source))
			{
				ENGINE_CORE_INFO("Reloaded the shader '{}'.", entry.Program->GetName());
				count++;
			}
		}
		return count;
	}

}
