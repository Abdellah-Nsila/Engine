// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Assert.h"
#include "Platform/OpenGL/OpenGLResources.h"

namespace Engine
{

	OpenGLBuffer::OpenGLBuffer(
		BufferDescription description, std::span<const std::byte> data, bool isMapped, Ref<OpenGLTracker> tracker)
		: Buffer(std::move(description)), m_Tracker(std::move(tracker))
	{
		ENGINE_CORE_ASSERT(GetSize() > 0, "The buffer '{}' is empty.", m_Description.Name);
		ENGINE_CORE_ASSERT(
			data.empty() || data.size() == GetSize(), "The data must fill the whole buffer '{}'.", m_Description.Name);

		glCreateBuffers(1, &m_Id);
		const auto size = static_cast<GLsizeiptr>(GetSize());
		if (isMapped)
		{
			constexpr GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
			glNamedBufferStorage(m_Id, size, nullptr, flags);
			m_Mapped = { static_cast<std::byte*>(glMapNamedBufferRange(m_Id, 0, size, flags)), GetSize() };
		}
		else
		{
			const GLbitfield flags = m_Description.IsDynamic ? GL_DYNAMIC_STORAGE_BIT : 0;
			glNamedBufferStorage(m_Id, size, data.empty() ? nullptr : data.data(), flags);
		}
		SetDebugName(GL_BUFFER, m_Id, m_Description.Name);
		m_Tracker->Add(GetSize());
	}

	OpenGLBuffer::~OpenGLBuffer()
	{
		if (m_Tracker->Remove(GetSize()))
			glDeleteBuffers(1, &m_Id);
	}

	void OpenGLBuffer::Write(std::span<const std::byte> data, uint64_t offset)
	{
		ENGINE_CORE_ASSERT(m_Description.IsDynamic, "Set IsDynamic to change the buffer '{}'.", m_Description.Name);
		ENGINE_CORE_ASSERT(offset + data.size() <= GetSize(), "The data is too large for '{}'.", m_Description.Name);
		if (!data.empty())
			glNamedBufferSubData(
				m_Id, static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(data.size()), data.data());
	}

	void OpenGLBuffer::Read(std::span<std::byte> data, uint64_t offset) const
	{
		ENGINE_CORE_ASSERT(offset + data.size() <= GetSize());
		glGetNamedBufferSubData(m_Id, static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(data.size()), data.data());
	}

}
