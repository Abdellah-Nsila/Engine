#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/Shader.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Engine
{

	// Loads shader files and keeps them up to date: save a shader in your text editor, and the
	// running program uses it. See docs/features/shaders.md for the format of the files.
	class ShaderLibrary
	{
		public:
			// The path starts in the assets folder: "engine/shaders/Copy.glsl". Every entry of
			// defines, such as "SHADOWS" or "LIGHTS 4", becomes a #define in the shader. Asking
			// again for the same shader returns the same object. If the file has an error, the
			// log says so, and the shader starts to work once the file is fixed.
			[[nodiscard]] Ref<Shader> Load(const std::string& path, const std::vector<std::string>& defines = {});

			// Compiles the shaders whose files have changed. Returns how many now work.
			int ReloadChanged();

		private:
			struct WatchedFile
			{
					std::filesystem::path Path;
					std::filesystem::file_time_type Time;
			};

			struct Entry
			{
					std::string Path;
					std::vector<std::string> Defines;
					Ref<Shader> Program;
					std::vector<WatchedFile> Files;
			};

			static void WatchFiles(Entry& entry, const std::vector<std::filesystem::path>& files);

			std::vector<Entry> m_Entries;
	};

}
