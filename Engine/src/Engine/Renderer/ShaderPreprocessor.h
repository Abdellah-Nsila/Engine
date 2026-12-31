// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/RHI/Shader.h"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace Engine
{

	struct ShaderFile
	{
			struct Input
			{
					std::filesystem::path Path;
					std::filesystem::file_time_type Time; // Before it was read
			};

			ShaderSource Source;
			// The shader file and everything that it includes, also the places where a missing
			// include could be. When one of them changes, the shader is out of date.
			std::vector<Input> Inputs;
			bool IsComplete = false; // False if a file or a stage is missing. The log says which.
	};

	// Reads a shader file and splits it into its stages:
	//
	//   struct Shared { ... };             belongs to both stages
	//   #type vertex
	//   #include "engine/shaders/Frame.glsl"
	//   void main() { ... }
	//   #type fragment
	//   void main() { ... }
	//
	// An include is searched next to the file that asks for it, then in the assets folder. It
	// needs no include guard. Every entry of defines, such as "SHADOWS" or "LIGHTS 4",
	// becomes a #define.
	[[nodiscard]] ShaderFile LoadShaderFile(
		const std::filesystem::path& path, std::string_view name, std::span<const std::string> defines = {});

	// When a file was last changed. A missing file is older than every other one.
	[[nodiscard]] std::filesystem::file_time_type GetFileTime(const std::filesystem::path& path);

}
