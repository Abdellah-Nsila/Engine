// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Platform/OpenGL/OpenGLDevice.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/Window.h"
#include "Engine/Debug/Profile.h"

namespace Engine
{

	Scope<OpenGLDevice> OpenGLDevice::Create(Window& window)
	{
		if (!gladLoadGLLoader(window.GetGraphicsFunctionLoader()) || !GLAD_GL_VERSION_4_6)
		{
			ENGINE_CORE_ERROR("OpenGL 4.6 is not available.");
			return nullptr;
		}
		return Scope<OpenGLDevice>(new OpenGLDevice(window));
	}

	OpenGLDevice::OpenGLDevice(Window& window) : m_Window(window), m_CommandList(*this)
	{
		const auto readText = [](GLenum name) { return reinterpret_cast<const char*>(glGetString(name)); };
		const auto readNumber = [](GLenum name)
		{
			GLint value = 0;
			glGetIntegerv(name, &value);
			return value;
		};

		GLfloat anisotropy = 1.0f;
		glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &anisotropy);
		m_Info.Name = readText(GL_RENDERER);
		m_Info.Driver = readText(GL_VERSION);
		m_Info.MaxTextureSize = static_cast<uint32_t>(readNumber(GL_MAX_TEXTURE_SIZE));
		m_Info.MaxAnisotropy = anisotropy;
		ENGINE_CORE_INFO("OpenGL {} on {}", m_Info.Driver, m_Info.Name);

		m_TransientAlignment = static_cast<uint64_t>(std::max(
			{ 16, readNumber(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT),
			  readNumber(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT) }));

		if (readNumber(GL_CONTEXT_FLAGS) & GL_CONTEXT_FLAG_DEBUG_BIT)
		{
			glEnable(GL_DEBUG_OUTPUT);
			// Report errors inside the call that caused them, so a debugger shows it.
			glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
			glDebugMessageCallback(OnMessage, this);
			glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
		}

		glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
		glEnable(GL_PROGRAM_POINT_SIZE);
		glDisable(GL_DITHER);
	}

	OpenGLDevice::~OpenGLDevice()
	{
		for (Frame& frame : m_Frames)
		{
			glDeleteSync(frame.Fence);
			for (const Pass& pass : frame.Passes)
				glDeleteQueries(2, pass.Queries.data());
			frame.Chunks.clear();
		}
		m_Samplers.clear();

		if (m_Tracker->Objects > 0)
			ENGINE_CORE_ERROR(
				"{} graphics objects still exist after the end of the graphics device. Layers must release them.",
				m_Tracker->Objects);
		m_Tracker->IsDeviceAlive = false;
		glDebugMessageCallback(nullptr, nullptr);
	}

	void APIENTRY OpenGLDevice::OnMessage(
		GLenum source, GLenum type, GLuint /*id*/, GLenum severity, GLsizei length, const GLchar* message,
		const void* device)
	{
		// OpenGLShader prints these with the names of the files.
		if (source == GL_DEBUG_SOURCE_SHADER_COMPILER)
			return;

		const std::string_view text(message, static_cast<size_t>(length));
		if (severity == GL_DEBUG_SEVERITY_HIGH || type == GL_DEBUG_TYPE_ERROR)
		{
			// The driver only passes the pointer through, and the device is never const.
			static_cast<OpenGLDevice*>(const_cast<void*>(device))->m_ErrorCount++;
			ENGINE_CORE_ERROR("OpenGL: {}", text);
		}
		else if (severity == GL_DEBUG_SEVERITY_MEDIUM)
			ENGINE_CORE_WARN("OpenGL: {}", text);
	}

	Ref<Buffer> OpenGLDevice::CreateBuffer(const BufferDescription& description, std::span<const std::byte> data)
	{
		return CreateRef<OpenGLBuffer>(description, data, false, m_Tracker);
	}

	Ref<Texture> OpenGLDevice::CreateTexture(const TextureDescription& description)
	{
		return CreateRef<OpenGLTexture>(description, m_Tracker);
	}

	Ref<Shader> OpenGLDevice::CreateShader(const ShaderSource& source)
	{
		return CreateRef<OpenGLShader>(source, m_Tracker);
	}

	Ref<Pipeline> OpenGLDevice::CreatePipeline(const PipelineDescription& description)
	{
		return CreateRef<OpenGLPipeline>(description, m_Tracker);
	}

	Ref<Framebuffer> OpenGLDevice::CreateFramebuffer(const FramebufferDescription& description)
	{
		return OpenGLFramebuffer::Create(description, m_Tracker);
	}

	const Sampler& OpenGLDevice::GetSampler(const SamplerDescription& description)
	{
		for (const auto& [existing, sampler] : m_Samplers)
		{
			if (existing == description)
				return *sampler;
		}
		return *m_Samplers.emplace_back(description, CreateScope<OpenGLSampler>(description)).second;
	}

	TransientAllocation OpenGLDevice::AllocateTransient(uint64_t size)
	{
		ENGINE_CORE_ASSERT(m_IsInFrame, "Transient memory exists only between BeginFrame and EndFrame.");
		if (size == 0)
		{
			const TransientAllocation empty = AllocateTransient(16);
			std::ranges::fill(empty.Data, std::byte(0));
			return empty;
		}

		Frame& frame = m_Frames[m_FrameIndex];
		while (frame.CurrentChunk < frame.Chunks.size() &&
			   frame.ChunkOffset + size > frame.Chunks[frame.CurrentChunk]->GetSize())
		{
			frame.CurrentChunk++;
			frame.ChunkOffset = 0;
		}
		if (frame.CurrentChunk == frame.Chunks.size())
		{
			BufferDescription description;
			description.Size = std::max(size, TransientChunkSize);
			description.Name = "Transient";
			frame.Chunks.push_back(CreateRef<OpenGLBuffer>(description, std::span<const std::byte>(), true, m_Tracker));
		}

		const Ref<OpenGLBuffer>& chunk = frame.Chunks[frame.CurrentChunk];
		TransientAllocation allocation;
		allocation.Range = { chunk, frame.ChunkOffset, size };
		allocation.Data = chunk->GetMappedMemory().subspan(frame.ChunkOffset, size);
		// The next allocation starts at a multiple of the alignment.
		frame.ChunkOffset += (size + m_TransientAlignment - 1) / m_TransientAlignment * m_TransientAlignment;
		return allocation;
	}

	void OpenGLDevice::BeginFrame()
	{
		ENGINE_PROFILE_FUNCTION();
		ENGINE_CORE_ASSERT(!m_IsInFrame, "EndFrame is missing.");
		m_IsInFrame = true;
		m_FrameIndex = (m_FrameIndex + 1) % FramesInFlight;

		Frame& frame = m_Frames[m_FrameIndex];
		if (frame.Fence)
		{
			constexpr GLuint64 oneSecond = 1'000'000'000;
			while (glClientWaitSync(frame.Fence, GL_SYNC_FLUSH_COMMANDS_BIT, oneSecond) == GL_TIMEOUT_EXPIRED)
				ENGINE_CORE_WARN("The GPU needs more than a second for one frame.");
			glDeleteSync(frame.Fence);
			frame.Fence = nullptr;
			ReadTimings(frame);
		}
		frame.PassCount = 0;
		frame.CurrentChunk = 0;
		frame.ChunkOffset = 0;
	}

	void OpenGLDevice::EndFrame()
	{
		ENGINE_CORE_ASSERT(m_IsInFrame, "BeginFrame is missing.");
		ENGINE_CORE_ASSERT(!m_CommandList.IsInPass(), "EndRenderPass is missing.");
		m_IsInFrame = false;

		Frame& frame = m_Frames[m_FrameIndex];
		frame.Fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);

		m_Statistics = m_CommandList.TakeStatistics();
		for (size_t i = 0; i < frame.CurrentChunk; i++)
			m_Statistics.TransientBytes += frame.Chunks[i]->GetSize();
		m_Statistics.TransientBytes += frame.ChunkOffset;
		m_MemoryUsage = static_cast<uint64_t>(m_Tracker->Bytes);
	}

	void OpenGLDevice::Present()
	{
		ENGINE_PROFILE_FUNCTION();
		// A headless window does not send the work to the GPU when it swaps. The GPU would then
		// get two frames at once, and every second frame would wait for both.
		glFlush();
		m_Window.SwapBuffers();
	}

	void OpenGLDevice::BeginPassTiming(std::string_view name)
	{
		ENGINE_CORE_ASSERT(m_IsInFrame, "Render passes work only between BeginFrame and EndFrame.");
		Frame& frame = m_Frames[m_FrameIndex];
		if (frame.PassCount == frame.Passes.size())
			glCreateQueries(GL_TIMESTAMP, 2, frame.Passes.emplace_back().Queries.data());
		Pass& pass = frame.Passes[frame.PassCount];
		pass.Name = name;
		glQueryCounter(pass.Queries[0], GL_TIMESTAMP);
	}

	void OpenGLDevice::EndPassTiming()
	{
		Frame& frame = m_Frames[m_FrameIndex];
		glQueryCounter(frame.Passes[frame.PassCount].Queries[1], GL_TIMESTAMP);
		frame.PassCount++;
	}

	void OpenGLDevice::ReadTimings(const Frame& frame)
	{
		size_t count = 0;
		m_GpuMilliseconds = 0.0f;
		for (size_t i = 0; i < frame.PassCount; i++)
		{
			std::array<GLuint64, 2> times = {};
			glGetQueryObjectui64v(frame.Passes[i].Queries[0], GL_QUERY_RESULT, &times[0]);
			glGetQueryObjectui64v(frame.Passes[i].Queries[1], GL_QUERY_RESULT, &times[1]);
			const auto milliseconds = static_cast<float>(static_cast<double>(times[1] - times[0]) / 1.0e6);
			m_GpuMilliseconds += milliseconds;

			const std::string& name = frame.Passes[i].Name;
			if (count > 0 && m_PassTimings[count - 1].Name == name)
			{
				m_PassTimings[count - 1].Milliseconds += milliseconds;
				continue;
			}
			// Reuses the memory of the names from the last frame.
			if (count == m_PassTimings.size())
				m_PassTimings.emplace_back();
			m_PassTimings[count].Name = name;
			m_PassTimings[count].Milliseconds = milliseconds;
			count++;
		}
		m_PassTimings.resize(count);
	}

	glm::uvec2 OpenGLDevice::GetWindowSize() const
	{
		return { m_Window.GetFramebufferWidth(), m_Window.GetFramebufferHeight() };
	}

	Image OpenGLDevice::ReadWindow()
	{
		const uint32_t width = GetWindowSize().x;
		const uint32_t height = GetWindowSize().y;
		Image image(width, height, 3);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadnPixels(
			0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height), GL_RGB, GL_UNSIGNED_BYTE,
			static_cast<GLsizei>(image.GetPixels().size()), image.GetPixels().data());
		// OpenGL stores the bottom row of the window first.
		image.FlipVertically();
		return image;
	}

}
