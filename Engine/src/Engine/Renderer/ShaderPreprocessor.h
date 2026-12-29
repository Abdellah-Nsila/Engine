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
			ShaderSource Source;
			// The shader file and everything that it includes, also when loading failed. When one
			// of them changes, the shader is out of date.
			std::vector<std::filesystem::path> Files;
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
	// An include is searched next to the file that asks for it, then in the assets folder. A
	// file is added only once per stage, so it needs no include guard. Every entry of
	// defines, such as "SHADOWS" or "LIGHTS 4", becomes a #define.
	[[nodiscard]] ShaderFile LoadShaderFile(
		const std::filesystem::path& path, std::string_view name, std::span<const std::string> defines = {});

}
