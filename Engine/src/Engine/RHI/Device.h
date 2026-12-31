// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/BindGroup.h"
#include "Engine/RHI/Buffer.h"
#include "Engine/RHI/CommandList.h"
#include "Engine/RHI/Framebuffer.h"
#include "Engine/RHI/Pipeline.h"
#include "Engine/RHI/Shader.h"
#include "Engine/RHI/Texture.h"
#include "Engine/Renderer/Image.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace Engine
{

	class Window;

	struct DeviceInfo
	{
			std::string Name;
			std::string Driver;
			uint32_t MaxTextureSize = 0;
			float MaxAnisotropy = 1.0f;
	};

	// The time that the GPU needed for one render pass, or for several passes with the same name
	// that follow each other.
	struct PassTiming
	{
			std::string Name;
			float Milliseconds = 0.0f;
	};

	struct RenderStatistics
	{
			uint32_t DrawCalls = 0;
			uint32_t PipelineChanges = 0;
			uint32_t RenderPasses = 0;
			uint64_t Triangles = 0;
			uint64_t TransientBytes = 0;
	};

	// Memory that lives for one frame. Fill Data, then use Range in a bind group or as a
	// vertex buffer.
	struct TransientAllocation
	{
			BufferRange Range;
			std::span<std::byte> Data;
	};

	// The graphics card. Creates everything that lives on it. Only the main thread may use it.
	class Device
	{
		public:
			// Returns null if the window has no usable graphics driver.
			[[nodiscard]] static Scope<Device> Create(Window& window);
			[[nodiscard]] static Device& Get();

			virtual ~Device();

			Device(const Device&) = delete;
			Device& operator=(const Device&) = delete;

			// The data must fill the whole buffer. Without data the content is undefined.
			[[nodiscard]] virtual Ref<Buffer> CreateBuffer(
				const BufferDescription& description, std::span<const std::byte> data = {}) = 0;
			[[nodiscard]] virtual Ref<Texture> CreateTexture(const TextureDescription& description) = 0;
			// Prefer ShaderLibrary::Load, which reads a file and updates the shader when it changes.
			[[nodiscard]] virtual Ref<Shader> CreateShader(const ShaderSource& source) = 0;
			[[nodiscard]] virtual Ref<Pipeline> CreatePipeline(const PipelineDescription& description) = 0;
			// Returns null, with a message in the log, if the images do not fit together.
			[[nodiscard]] virtual Ref<Framebuffer> CreateFramebuffer(const FramebufferDescription& description) = 0;
			// Equal descriptions give the same sampler.
			[[nodiscard]] virtual const Sampler& GetSampler(const SamplerDescription& description) = 0;

			// Creates a buffer that contains an array.
			template <typename T>
			[[nodiscard]] Ref<Buffer> CreateBuffer(BufferUsage usage, std::span<const T> items, std::string name = {})
			{
				return CreateBuffer(
					{ .Size = items.size_bytes(), .Usage = usage, .Name = std::move(name) }, std::as_bytes(items));
			}
			// Creates a 2D texture from an image, with all its mip levels. Use sRGB for colors,
			// also for gray ones, and not for normal maps or other data.
			[[nodiscard]] Ref<Texture> CreateTexture(const Image& image, bool isSrgb, std::string name = {});

			// Fast memory for data that changes every frame. Use it between BeginFrame and
			// EndFrame, and do not keep it for the next frame. The GPU cannot use an empty
			// range, so a size of zero gives 16 zero bytes. Tell shaders how many items there are.
			[[nodiscard]] virtual TransientAllocation AllocateTransient(uint64_t size) = 0;
			template <typename T>
			[[nodiscard]] BufferRange UploadTransient(std::span<const T> items)
			{
				TransientAllocation allocation = AllocateTransient(items.size_bytes());
				std::ranges::copy(std::as_bytes(items), allocation.Data.begin());
				return allocation.Range;
			}

			// Waits if the GPU is more than one frame behind.
			virtual void BeginFrame() = 0;
			virtual void EndFrame() = 0;
			// Shows the finished frame in the window.
			virtual void Present() = 0;
			[[nodiscard]] virtual CommandList& GetCommandList() = 0;

			// In pixels
			[[nodiscard]] virtual glm::uvec2 GetWindowSize() const = 0;

			// The current content of the window. Waits for the GPU.
			[[nodiscard]] virtual Image ReadWindow() = 0;

			[[nodiscard]] const DeviceInfo& GetInfo() const { return m_Info; }
			// About the last finished frame.
			[[nodiscard]] const RenderStatistics& GetStatistics() const { return m_Statistics; }
			// A few frames old, because reading newer results would make the CPU wait.
			[[nodiscard]] const std::vector<PassTiming>& GetPassTimings() const { return m_PassTimings; }
			[[nodiscard]] float GetGpuMilliseconds() const { return m_GpuMilliseconds; }
			// The memory of all textures and buffers, in bytes.
			[[nodiscard]] uint64_t GetMemoryUsage() const { return m_MemoryUsage; }
			// The number of errors that the driver reported. Tests expect zero.
			[[nodiscard]] uint32_t GetErrorCount() const { return m_ErrorCount; }

		protected:
			Device();

			DeviceInfo m_Info;
			RenderStatistics m_Statistics;
			std::vector<PassTiming> m_PassTimings;
			float m_GpuMilliseconds = 0.0f;
			uint64_t m_MemoryUsage = 0;
			uint32_t m_ErrorCount = 0;

		private:
			static Device* s_Instance;
	};

}
