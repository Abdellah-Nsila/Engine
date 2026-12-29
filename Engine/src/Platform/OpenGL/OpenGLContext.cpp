#include "enginepch.h"
#include "Platform/OpenGL/OpenGLContext.h"
#include "Engine/Core/Log.h"

#include <GLFW/glfw3.h>
#include <glad/glad.h>

namespace Engine
{

	static void APIENTRY OnMessage(
		GLenum /*source*/, GLenum type, GLuint /*id*/, GLenum severity, GLsizei length, const GLchar* message,
		const void* /*userData*/)
	{
		const std::string_view text(message, static_cast<size_t>(length));
		if (severity == GL_DEBUG_SEVERITY_HIGH || type == GL_DEBUG_TYPE_ERROR)
			ENGINE_CORE_ERROR("OpenGL: {}", text);
		else if (severity == GL_DEBUG_SEVERITY_MEDIUM)
			ENGINE_CORE_WARN("OpenGL: {}", text);
	}

	bool OpenGLContext::Init()
	{
		if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)) || !GLAD_GL_VERSION_4_6)
		{
			ENGINE_CORE_ERROR("OpenGL 4.6 is not available.");
			return false;
		}

		[[maybe_unused]] const auto text = [](GLenum name) { return reinterpret_cast<const char*>(glGetString(name)); };
		ENGINE_CORE_INFO("OpenGL {} on {}", text(GL_VERSION), text(GL_RENDERER));

		GLint flags = 0;
		glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
		if (flags & GL_CONTEXT_FLAG_DEBUG_BIT)
		{
			glEnable(GL_DEBUG_OUTPUT);
			// Report errors inside the call that caused them, so a debugger shows it.
			glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
			glDebugMessageCallback(OnMessage, nullptr);
		}
		return true;
	}

	void OpenGLContext::BeginFrame(uint32_t width, uint32_t height)
	{
		glViewport(0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	Image OpenGLContext::ReadBackBuffer(uint32_t width, uint32_t height)
	{
		Image image(width, height, 3);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadnPixels(
			0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height), GL_RGB, GL_UNSIGNED_BYTE,
			static_cast<GLsizei>(image.GetPixels().size()), image.GetPixels().data());
		// OpenGL stores the bottom row first.
		image.FlipVertically();
		return image;
	}

}
