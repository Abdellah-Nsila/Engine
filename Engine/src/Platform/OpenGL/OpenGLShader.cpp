// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Log.h"
#include "Platform/OpenGL/OpenGLResources.h"

#include <charconv>

namespace Engine
{

	// Drivers write "2:15(7): error" or "2(15) : error", where 2 is the number of the file.
	// This puts the name of the file there: "lighting.glsl:15".
	static std::string AddFileNames(std::string_view log, const std::vector<std::string>& files)
	{
		std::string result;
		for (const auto part : std::views::split(log, '\n'))
		{
			const std::string_view line(part.begin(), part.end());
			if (line.empty())
				continue;

			const char* end = line.data() + line.size();
			size_t file = 0;
			int number = 0;
			const auto first = std::from_chars(line.data(), end, file);
			const bool hasFile =
				first.ec == std::errc() && first.ptr != end && (*first.ptr == ':' || *first.ptr == '(');
			if (hasFile && file < files.size())
			{
				const auto second = std::from_chars(first.ptr + 1, end, number);
				if (second.ec == std::errc())
				{
					result += std::format("\n  {}:{}{}", files[file], number, std::string_view(second.ptr, end));
					continue;
				}
			}
			result += std::format("\n  {}", line);
		}
		return result;
	}

	static OpenGLId CompileStage(GLenum type, const std::string& code, const ShaderSource& source)
	{
		const OpenGLId id = glCreateShader(type);
		// The code of our shader files has no version, so another backend can add its own.
		const std::array<const char*, 2> text = {
			"#version 460 core\n"
			"#define INSTANCE_INDEX (gl_BaseInstance + gl_InstanceID)\n"
			"#line 1 0\n",
			code.c_str(),
		};
		glShaderSource(id, static_cast<GLsizei>(text.size()), text.data(), nullptr);
		glCompileShader(id);

		GLint success = GL_FALSE;
		glGetShaderiv(id, GL_COMPILE_STATUS, &success);
		if (success)
			return id;

		GLint length = 0;
		glGetShaderiv(id, GL_INFO_LOG_LENGTH, &length);
		std::string log(static_cast<size_t>(length), '\0');
		glGetShaderInfoLog(id, length, nullptr, log.data());
		ENGINE_CORE_ERROR("The shader '{}' has errors:{}", source.Name, AddFileNames(log.c_str(), source.Files));
		glDeleteShader(id);
		return 0;
	}

	OpenGLShader::OpenGLShader(const ShaderSource& source, Ref<OpenGLTracker> tracker)
		: Shader(source.Name), m_Tracker(std::move(tracker))
	{
		m_Tracker->Add();
		Compile(source);
	}

	OpenGLShader::~OpenGLShader()
	{
		if (m_Tracker->Remove())
			glDeleteProgram(m_Program);
	}

	bool OpenGLShader::Compile(const ShaderSource& source)
	{
		// The file could not be read. The log already says why.
		if (source.Vertex.empty())
			return false;

		const std::array<std::pair<GLenum, const std::string*>, 2> stages = { {
			{ GL_VERTEX_SHADER, &source.Vertex },
			{ GL_FRAGMENT_SHADER, &source.Fragment },
		} };

		const OpenGLId program = glCreateProgram();
		bool success = true;
		for (const auto& [type, code] : stages)
		{
			// A pass that only writes depth has no fragment stage.
			if (code->empty())
				continue;
			if (const OpenGLId stage = CompileStage(type, *code, source))
			{
				glAttachShader(program, stage);
				glDeleteShader(stage); // The program keeps it alive.
			}
			else
				success = false;
		}

		if (success)
		{
			glLinkProgram(program);
			GLint linked = GL_FALSE;
			glGetProgramiv(program, GL_LINK_STATUS, &linked);
			if (!linked)
			{
				GLint length = 0;
				glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
				std::string log(static_cast<size_t>(length), '\0');
				glGetProgramInfoLog(program, length, nullptr, log.data());
				ENGINE_CORE_ERROR("The stages of the shader '{}' do not fit together:\n  {}", source.Name, log.c_str());
				success = false;
			}
		}

		if (!success)
		{
			glDeleteProgram(program);
			return false;
		}

		glDeleteProgram(m_Program);
		m_Program = program;
		SetDebugName(GL_PROGRAM, m_Program, m_Name);
		return true;
	}

}
