// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Assert.h"
#include "Platform/OpenGL/OpenGLResources.h"

namespace Engine
{

	static GLenum GetTarget(const TextureDescription& description)
	{
		switch (description.Type)
		{
			case TextureType::Texture2D: return description.Samples > 1 ? GL_TEXTURE_2D_MULTISAMPLE : GL_TEXTURE_2D;
			case TextureType::Texture2DArray: return GL_TEXTURE_2D_ARRAY;
			case TextureType::TextureCube: return GL_TEXTURE_CUBE_MAP;
		}
		return GL_TEXTURE_2D;
	}

	OpenGLTexture::OpenGLTexture(TextureDescription description, Ref<OpenGLTracker> tracker)
		: Texture(std::move(description)), m_Tracker(std::move(tracker))
	{
		const GLenum target = GetTarget(m_Description);
		const GLenum format = ToOpenGL(m_Description.Format).Internal;
		const auto width = static_cast<GLsizei>(m_Description.Width);
		const auto height = static_cast<GLsizei>(m_Description.Height);
		const auto levels = static_cast<GLsizei>(m_Description.MipLevels);

		glCreateTextures(target, 1, &m_Id);
		if (target == GL_TEXTURE_2D_MULTISAMPLE)
			glTextureStorage2DMultisample(
				m_Id, static_cast<GLsizei>(m_Description.Samples), format, width, height, GL_TRUE);
		else if (target == GL_TEXTURE_2D_ARRAY)
			glTextureStorage3D(m_Id, levels, format, width, height, static_cast<GLsizei>(m_Description.Layers));
		else
			glTextureStorage2D(m_Id, levels, format, width, height);

		SetDebugName(GL_TEXTURE, m_Id, m_Description.Name);
		m_Tracker->Add(GetMemorySize());
	}

	OpenGLTexture::~OpenGLTexture()
	{
		if (!m_Tracker->Remove(GetMemorySize()))
			return;
		glDeleteTextures(1, &m_EncodedView);
		glDeleteTextures(1, &m_Id);
	}

	void OpenGLTexture::Write(std::span<const std::byte> pixels, uint32_t mip, uint32_t layer)
	{
		const auto width = static_cast<GLsizei>(std::max(1u, m_Description.Width >> mip));
		const auto height = static_cast<GLsizei>(std::max(1u, m_Description.Height >> mip));
		const uint64_t size =
			GetImageSize(m_Description.Format, static_cast<uint32_t>(width), static_cast<uint32_t>(height));
		ENGINE_CORE_ASSERT(mip < m_Description.MipLevels && layer < GetLayerCount());
		ENGINE_CORE_ASSERT(
			pixels.size() == size, "'{}' needs {} bytes, not {}.", m_Description.Name, size, pixels.size());
		if (pixels.size() < size)
			return;

		const auto level = static_cast<GLint>(mip);
		const OpenGLTextureFormat format = ToOpenGL(m_Description.Format);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

		if (m_Description.Type == TextureType::Texture2D)
		{
			if (IsCompressedFormat(m_Description.Format))
				glCompressedTextureSubImage2D(
					m_Id, level, 0, 0, width, height, format.Internal, static_cast<GLsizei>(size), pixels.data());
			else
				glTextureSubImage2D(m_Id, level, 0, 0, width, height, format.Layout, format.Type, pixels.data());
			return;
		}

		// Arrays and cubes both count their images as depth.
		const auto z = static_cast<GLint>(layer);
		if (IsCompressedFormat(m_Description.Format))
			glCompressedTextureSubImage3D(
				m_Id, level, 0, 0, z, width, height, 1, format.Internal, static_cast<GLsizei>(size), pixels.data());
		else
			glTextureSubImage3D(m_Id, level, 0, 0, z, width, height, 1, format.Layout, format.Type, pixels.data());
	}

	uint64_t OpenGLTexture::GetNativeHandle() const
	{
		if (!IsSrgbFormat(m_Description.Format) || m_Description.Type != TextureType::Texture2D)
			return m_Id;

		// ImGui works with sRGB values, so it needs the pixels without the conversion to linear.
		if (m_EncodedView == 0)
		{
			TextureFormat format = TextureFormat::RGBA8;
			if (m_Description.Format == TextureFormat::BC1SRGB)
				format = TextureFormat::BC1;
			else if (m_Description.Format == TextureFormat::BC3SRGB)
				format = TextureFormat::BC3;
			else if (m_Description.Format == TextureFormat::BC7SRGB)
				format = TextureFormat::BC7;
			glGenTextures(1, &m_EncodedView);
			glTextureView(
				m_EncodedView, GL_TEXTURE_2D, m_Id, ToOpenGL(format).Internal, 0, m_Description.MipLevels, 0, 1);
		}
		return m_EncodedView;
	}

	void OpenGLTexture::GenerateMipmaps()
	{
		if (m_Description.MipLevels > 1)
			glGenerateTextureMipmap(m_Id);
	}

	std::vector<std::byte> OpenGLTexture::Read(uint32_t mip, uint32_t layer) const
	{
		ENGINE_CORE_ASSERT(!IsCompressedFormat(m_Description.Format) && m_Description.Samples == 1);
		const uint32_t width = std::max(1u, m_Description.Width >> mip);
		const uint32_t height = std::max(1u, m_Description.Height >> mip);
		std::vector<std::byte> pixels(GetImageSize(m_Description.Format, width, height));

		const OpenGLTextureFormat format = ToOpenGL(m_Description.Format);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glGetTextureSubImage(
			m_Id, static_cast<GLint>(mip), 0, 0, static_cast<GLint>(layer), static_cast<GLsizei>(width),
			static_cast<GLsizei>(height), 1, format.Layout, format.Type, static_cast<GLsizei>(pixels.size()),
			pixels.data());
		return pixels;
	}

	static GLint ToOpenGL(Wrap wrap)
	{
		switch (wrap)
		{
			case Wrap::Repeat: return GL_REPEAT;
			case Wrap::MirroredRepeat: return GL_MIRRORED_REPEAT;
			case Wrap::ClampToEdge: return GL_CLAMP_TO_EDGE;
			case Wrap::ClampToBorder: return GL_CLAMP_TO_BORDER;
		}
		return GL_REPEAT;
	}

	OpenGLSampler::OpenGLSampler(const SamplerDescription& description)
	{
		const bool isLinear = description.Minify == Filter::Linear;
		GLint minify = isLinear ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR;
		if (description.Mipmap == Filter::Nearest)
			minify = isLinear ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST;

		glCreateSamplers(1, &m_Id);
		glSamplerParameteri(m_Id, GL_TEXTURE_MIN_FILTER, minify);
		glSamplerParameteri(
			m_Id, GL_TEXTURE_MAG_FILTER, description.Magnify == Filter::Linear ? GL_LINEAR : GL_NEAREST);
		glSamplerParameteri(m_Id, GL_TEXTURE_WRAP_S, ToOpenGL(description.WrapU));
		glSamplerParameteri(m_Id, GL_TEXTURE_WRAP_T, ToOpenGL(description.WrapV));
		glSamplerParameteri(m_Id, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
		glSamplerParameterf(m_Id, GL_TEXTURE_MAX_ANISOTROPY, description.Anisotropy);
		if (description.IsShadow)
		{
			// Depth is reversed, so a point is lit when its depth is greater than the stored one.
			glSamplerParameteri(m_Id, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
			glSamplerParameteri(m_Id, GL_TEXTURE_COMPARE_FUNC, GL_GEQUAL);
		}
	}

	OpenGLSampler::~OpenGLSampler()
	{
		glDeleteSamplers(1, &m_Id);
	}

}
