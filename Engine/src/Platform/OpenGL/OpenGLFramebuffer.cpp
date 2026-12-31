// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Assert.h"
#include "Platform/OpenGL/OpenGLResources.h"

namespace Engine
{

	static void Attach(OpenGLId framebuffer, GLenum point, const Attachment& attachment)
	{
		const auto& texture = static_cast<const OpenGLTexture&>(*attachment.Target);
		const auto mip = static_cast<GLint>(attachment.Mip);
		if (texture.GetDescription().Type == TextureType::Texture2D)
			glNamedFramebufferTexture(framebuffer, point, texture.GetId(), mip);
		else
			glNamedFramebufferTextureLayer(
				framebuffer, point, texture.GetId(), mip, static_cast<GLint>(attachment.Layer));
	}

	Ref<OpenGLFramebuffer> OpenGLFramebuffer::Create(
		const FramebufferDescription& description, Ref<OpenGLTracker> tracker)
	{
		if (description.Colors.size() > MaxColors || (description.Colors.empty() && !description.Depth.Target))
		{
			ENGINE_CORE_ERROR("The framebuffer '{}' needs 1 to {} images.", description.Name, MaxColors);
			return nullptr;
		}

		// OpenGL would accept different sizes and silently draw only where the images overlap.
		const auto getSize = [](const Attachment& attachment)
		{
			return glm::uvec2(
				std::max(1u, attachment.Target->GetWidth() >> attachment.Mip),
				std::max(1u, attachment.Target->GetHeight() >> attachment.Mip));
		};
		const glm::uvec2 size = getSize(description.Colors.empty() ? description.Depth : description.Colors.front());
		const bool isSameSize =
			std::ranges::all_of(description.Colors, [&](const Attachment& color) { return getSize(color) == size; }) &&
			(!description.Depth.Target || getSize(description.Depth) == size);
		if (!isSameSize)
		{
			ENGINE_CORE_ERROR("The images of the framebuffer '{}' have different sizes.", description.Name);
			return nullptr;
		}

		Ref<OpenGLFramebuffer> framebuffer(new OpenGLFramebuffer(description, std::move(tracker)));
		const GLenum status = glCheckNamedFramebufferStatus(framebuffer->m_Id, GL_FRAMEBUFFER);
		if (status != GL_FRAMEBUFFER_COMPLETE)
		{
			ENGINE_CORE_ERROR(
				"The images of the framebuffer '{}' do not fit together (0x{:x}). They need the same number of "
				"samples.",
				description.Name, status);
			return nullptr;
		}
		return framebuffer;
	}

	OpenGLFramebuffer::OpenGLFramebuffer(const FramebufferDescription& description, Ref<OpenGLTracker> tracker)
		: Framebuffer(description), m_Tracker(std::move(tracker))
	{
		glCreateFramebuffers(1, &m_Id);

		std::array<GLenum, MaxColors> drawBuffers = {};
		GLsizei count = 0;
		for (const Attachment& color : m_Description.Colors)
		{
			const GLenum point = GL_COLOR_ATTACHMENT0 + static_cast<GLenum>(count);
			Attach(m_Id, point, color);
			drawBuffers[static_cast<size_t>(count++)] = point;
			m_HasSrgbColor |= IsSrgbFormat(color.Target->GetFormat());
		}
		if (count > 0)
			glNamedFramebufferDrawBuffers(m_Id, count, drawBuffers.data());
		else
			glNamedFramebufferDrawBuffer(m_Id, GL_NONE);

		if (m_Description.Depth.Target)
			Attach(m_Id, GL_DEPTH_ATTACHMENT, m_Description.Depth);

		SetDebugName(GL_FRAMEBUFFER, m_Id, m_Description.Name);
		m_Tracker->Add();
	}

	OpenGLFramebuffer::~OpenGLFramebuffer()
	{
		if (m_Tracker->Remove())
			glDeleteFramebuffers(1, &m_Id);
	}

}
