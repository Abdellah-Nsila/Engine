// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/Framebuffer.h"
#include "Engine/RHI/Texture.h"
#include "Engine/Renderer/ShaderLibrary.h"

namespace Engine
{

	class Font;

	// What all renderers share. The application starts and stops it.
	class Renderer
	{
		public:
			static void Init();
			static void Shutdown();

			[[nodiscard]] static ShaderLibrary& GetShaders();

			// One white pixel, for materials without an image.
			[[nodiscard]] static const Ref<Texture>& GetWhiteTexture();
			// A round white spot that fades out towards its edge, for glow and smoke.
			[[nodiscard]] static const Ref<Texture>& GetSoftDot();
			// Roboto Medium. The first call loads it. Never null.
			[[nodiscard]] static const Ref<Font>& GetDefaultFont();

			// True if a shader must convert its colors to sRGB on its own. Null is the window. Images
			// with an sRGB format do it in hardware, and HDR images need linear light.
			[[nodiscard]] static bool NeedsSrgbValues(const Framebuffer* target);

			// Draws an image over the whole window. This is the last step of a frame. RGBA8
			// images are copied as they are. All others contain linear light, which is converted
			// to the sRGB values that a monitor expects.
			static void DrawToWindow(const Ref<const Texture>& image);
	};

}
