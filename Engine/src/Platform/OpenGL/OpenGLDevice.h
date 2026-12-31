// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/RHI/Device.h"

#include "Platform/OpenGL/OpenGLCommandList.h"
#include "Platform/OpenGL/OpenGLResources.h"

namespace Engine
{

	class OpenGLDevice final : public Device
	{
		public:
			// Returns null below OpenGL 4.6.
			[[nodiscard]] static Scope<OpenGLDevice> Create(Window& window);
			~OpenGLDevice() override;

			Ref<Buffer> CreateBuffer(const BufferDescription& description, std::span<const std::byte> data) override;
			Ref<Texture> CreateTexture(const TextureDescription& description) override;
			Ref<Shader> CreateShader(const ShaderSource& source) override;
			Ref<Pipeline> CreatePipeline(const PipelineDescription& description) override;
			Ref<Framebuffer> CreateFramebuffer(const FramebufferDescription& description) override;
			const Sampler& GetSampler(const SamplerDescription& description) override;

			TransientAllocation AllocateTransient(uint64_t size) override;

			void BeginFrame() override;
			void EndFrame() override;
			void Present() override;
			CommandList& GetCommandList() override { return m_CommandList; }
			glm::uvec2 GetWindowSize() const override;
			Image ReadWindow() override;

			// For the command list
			void BeginPassTiming(std::string_view name);
			void EndPassTiming();
			[[nodiscard]] const OpenGLTracker& GetTracker() const { return *m_Tracker; }

		private:
			// The processor prepares one frame while the GPU draws the one before. More
			// frames would add a delay between the input and the picture.
			static constexpr size_t FramesInFlight = 2;
			static constexpr uint64_t TransientChunkSize = 4 * 1024 * 1024;

			struct Pass
			{
					std::string Name;
					std::array<OpenGLId, 2> Queries = {}; // The time at the start and at the end
			};

			struct Frame
			{
					GLsync Fence = nullptr; // Signaled when the GPU has finished the frame.
					std::vector<Pass> Passes;
					size_t PassCount = 0;
					std::vector<Ref<OpenGLBuffer>> Chunks; // Memory for transient data
					size_t CurrentChunk = 0;
					uint64_t ChunkOffset = 0;
			};

			explicit OpenGLDevice(Window& window);

			static void APIENTRY OnMessage(
				GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message,
				const void* device);

			void ReadTimings(const Frame& frame);

			Window& m_Window;
			Ref<OpenGLTracker> m_Tracker = CreateRef<OpenGLTracker>();
			std::vector<std::pair<SamplerDescription, Scope<OpenGLSampler>>> m_Samplers;
			std::array<Frame, FramesInFlight> m_Frames;
			size_t m_FrameIndex = 0;
			bool m_IsInFrame = false;
			uint64_t m_TransientAlignment = 256;
			OpenGLCommandList m_CommandList;
	};

}
