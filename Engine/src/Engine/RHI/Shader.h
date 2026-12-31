// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <string>
#include <vector>

namespace Engine
{

	// The GLSL code of one shader, ready for the compiler. ShaderLibrary creates it from a file.
	struct ShaderSource
	{
			std::string Name = {};
			std::string Vertex = {};
			// Empty for a pass that only writes depth.
			std::string Fragment = {};

			// The files that the code came from. Error messages use them, because the
			// compiler only knows their numbers.
			std::vector<std::string> Files = {};
	};

	// A program that runs on the GPU.
	class Shader
	{
		public:
			virtual ~Shader() = default;

			Shader(const Shader&) = delete;
			Shader& operator=(const Shader&) = delete;

			// Replaces the program. If the code has an error, the log shows it and the old
			// program stays, so a typing mistake does not break a running game.
			virtual bool Compile(const ShaderSource& source) = 0;

			// False if no version of the code ever compiled. Drawing with it does nothing.
			[[nodiscard]] virtual bool IsValid() const = 0;

			[[nodiscard]] const std::string& GetName() const { return m_Name; }

		protected:
			explicit Shader(std::string name) : m_Name(std::move(name)) {}

			std::string m_Name;
	};

}
