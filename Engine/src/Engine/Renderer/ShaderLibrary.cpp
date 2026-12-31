// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/ShaderLibrary.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"

namespace Engine
{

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

		ShaderFile file = LoadShaderFile(FileSystem::GetAssetPath(path), name, defines);
		Ref<Shader> shader = Device::Get().CreateShader(file.Source);
		m_Entries.push_back({ path, defines, shader, std::move(file.Inputs) });
		return shader;
	}

	int ShaderLibrary::ReloadChanged()
	{
		ENGINE_PROFILE_FUNCTION();
		int count = 0;
		for (Entry& entry : m_Entries)
		{
			const bool isChanged = std::ranges::any_of(
				entry.Inputs, [](const ShaderFile::Input& input) { return GetFileTime(input.Path) != input.Time; });
			if (!isChanged)
				continue;

			ShaderFile file =
				LoadShaderFile(FileSystem::GetAssetPath(entry.Path), entry.Program->GetName(), entry.Defines);
			entry.Inputs = std::move(file.Inputs);
			if (file.IsComplete && entry.Program->Compile(file.Source))
			{
				ENGINE_CORE_INFO("Reloaded the shader '{}'.", entry.Program->GetName());
				count++;
			}
		}
		return count;
	}

}
