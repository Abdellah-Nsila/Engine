#pragma once

#include "Engine/Renderer/Image.h"

namespace Engine
{

	// The OpenGL calls that the application loop needs until the graphics interface of
	// milestone 2 replaces them.
	class OpenGLContext
	{
		public:
			// Loads the functions of the current context. Returns false below version 4.6.
			[[nodiscard]] static bool Init();
			static void BeginFrame(uint32_t width, uint32_t height);
			[[nodiscard]] static Image ReadBackBuffer(uint32_t width, uint32_t height);
	};

}
