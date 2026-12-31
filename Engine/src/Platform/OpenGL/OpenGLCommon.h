// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

// Included by the .cpp files of the OpenGL backend only.

#include "Engine/RHI/Format.h"
#include "Engine/RHI/Pipeline.h"

#include <glad/glad.h>

#include <string>

namespace Engine
{

	// The number that OpenGL uses for an object.
	using OpenGLId = GLuint;

	struct OpenGLTextureFormat
	{
			GLenum Internal; // How the GPU stores it
			GLenum Layout; // The channels in our memory
			GLenum Type; // The type of one channel in our memory
	};

	[[nodiscard]] OpenGLTextureFormat ToOpenGL(TextureFormat format);

	struct OpenGLVertexFormat
	{
			GLint Count;
			GLenum Type;
			bool IsNormalized;
			bool IsInteger;
	};

	[[nodiscard]] OpenGLVertexFormat ToOpenGL(VertexFormat format);
	[[nodiscard]] GLenum ToOpenGL(Compare compare);
	[[nodiscard]] GLenum ToOpenGL(Topology topology);

	// Shows the name in graphics debuggers and in driver messages.
	inline void SetDebugName(GLenum type, OpenGLId id, const std::string& name)
	{
		if (!name.empty())
			glObjectLabel(type, id, static_cast<GLsizei>(std::min<size_t>(name.size(), 200)), name.c_str());
	}

}
