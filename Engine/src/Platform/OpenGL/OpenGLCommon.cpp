// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Platform/OpenGL/OpenGLCommon.h"

// Part of every OpenGL driver, but still an extension by name because of old patents.
#define GL_COMPRESSED_RGB_S3TC_DXT1_EXT 0x83F0
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#define GL_COMPRESSED_SRGB_S3TC_DXT1_EXT 0x8C4C
#define GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT 0x8C4F

namespace Engine
{

	OpenGLTextureFormat ToOpenGL(TextureFormat format)
	{
		switch (format)
		{
			case TextureFormat::None: break;
			case TextureFormat::R8: return { GL_R8, GL_RED, GL_UNSIGNED_BYTE };
			case TextureFormat::RG8: return { GL_RG8, GL_RG, GL_UNSIGNED_BYTE };
			case TextureFormat::RGBA8: return { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE };
			case TextureFormat::SRGBA8: return { GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE };
			case TextureFormat::R16F: return { GL_R16F, GL_RED, GL_HALF_FLOAT };
			case TextureFormat::RG16F: return { GL_RG16F, GL_RG, GL_HALF_FLOAT };
			case TextureFormat::RGBA16F: return { GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT };
			case TextureFormat::R11G11B10F: return { GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV };
			case TextureFormat::R32F: return { GL_R32F, GL_RED, GL_FLOAT };
			case TextureFormat::RGBA32F: return { GL_RGBA32F, GL_RGBA, GL_FLOAT };
			case TextureFormat::R32UI: return { GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT };
			case TextureFormat::BC1: return { GL_COMPRESSED_RGB_S3TC_DXT1_EXT, 0, 0 };
			case TextureFormat::BC1SRGB: return { GL_COMPRESSED_SRGB_S3TC_DXT1_EXT, 0, 0 };
			case TextureFormat::BC3: return { GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 0, 0 };
			case TextureFormat::BC3SRGB: return { GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT, 0, 0 };
			case TextureFormat::BC4: return { GL_COMPRESSED_RED_RGTC1, 0, 0 };
			case TextureFormat::BC5: return { GL_COMPRESSED_RG_RGTC2, 0, 0 };
			case TextureFormat::BC7: return { GL_COMPRESSED_RGBA_BPTC_UNORM, 0, 0 };
			case TextureFormat::BC7SRGB: return { GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM, 0, 0 };
			case TextureFormat::Depth16: return { GL_DEPTH_COMPONENT16, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT };
			case TextureFormat::Depth32F: return { GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT };
		}
		return { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE };
	}

	OpenGLVertexFormat ToOpenGL(VertexFormat format)
	{
		switch (format)
		{
			case VertexFormat::Float: return { 1, GL_FLOAT, false, false };
			case VertexFormat::Float2: return { 2, GL_FLOAT, false, false };
			case VertexFormat::Float3: return { 3, GL_FLOAT, false, false };
			case VertexFormat::Float4: return { 4, GL_FLOAT, false, false };
			case VertexFormat::Half2: return { 2, GL_HALF_FLOAT, false, false };
			case VertexFormat::Half4: return { 4, GL_HALF_FLOAT, false, false };
			case VertexFormat::UByte4: return { 4, GL_UNSIGNED_BYTE, false, true };
			case VertexFormat::UByte4Normalized: return { 4, GL_UNSIGNED_BYTE, true, false };
			case VertexFormat::Byte4Normalized: return { 4, GL_BYTE, true, false };
			case VertexFormat::UShort2Normalized: return { 2, GL_UNSIGNED_SHORT, true, false };
			case VertexFormat::Short2Normalized: return { 2, GL_SHORT, true, false };
			case VertexFormat::Short4Normalized: return { 4, GL_SHORT, true, false };
			case VertexFormat::Int1010102Normalized: return { 4, GL_INT_2_10_10_10_REV, true, false };
			case VertexFormat::UInt: return { 1, GL_UNSIGNED_INT, false, true };
		}
		return { 1, GL_FLOAT, false, false };
	}

	GLenum ToOpenGL(Compare compare)
	{
		switch (compare)
		{
			case Compare::Never: return GL_NEVER;
			case Compare::Less: return GL_LESS;
			case Compare::Equal: return GL_EQUAL;
			case Compare::LessOrEqual: return GL_LEQUAL;
			case Compare::Greater: return GL_GREATER;
			case Compare::NotEqual: return GL_NOTEQUAL;
			case Compare::GreaterOrEqual: return GL_GEQUAL;
			case Compare::Always: return GL_ALWAYS;
		}
		return GL_ALWAYS;
	}

	GLenum ToOpenGL(Topology topology)
	{
		switch (topology)
		{
			case Topology::Triangles: return GL_TRIANGLES;
			case Topology::TriangleStrip: return GL_TRIANGLE_STRIP;
			case Topology::Lines: return GL_LINES;
			case Topology::LineStrip: return GL_LINE_STRIP;
			case Topology::Points: return GL_POINTS;
		}
		return GL_TRIANGLES;
	}

}
